
#include "odrive_main.h"
#include <algorithm>
#include <numeric>

// 应用当前模块的配置
bool Controller::apply_config() {
    config_.parent = this;
    update_filter_gains();
    return true;
}

// 清零控制器的设定值和积分状态
void Controller::reset() {
    // pos_setpoint is initialized in start_closed_loop_control
    vel_setpoint_ = 0.0f;
    vel_integrator_torque_ = 0.0f;
    torque_setpoint_ = 0.0f;
    mechanical_power_ = 0.0f;
    electrical_power_ = 0.0f;
}

// 记录故障状态，error 表示错误
void Controller::set_error(Error error) {
    error_ |= error;
    last_error_time_ = odrv.n_evt_control_loop_ * current_meas_period;
}

//--------------------------------
// Command Handling
//--------------------------------


// 规划到指定位置的运动，goal_point 表示目标点
void Controller::move_to_pos(float goal_point) {
    axis_->trap_traj_.planTrapezoidal(goal_point, pos_setpoint_, vel_setpoint_,
                                 axis_->trap_traj_.config_.vel_limit,
                                 axis_->trap_traj_.config_.accel_limit,
                                 axis_->trap_traj_.config_.decel_limit);
    axis_->trap_traj_.t_ = 0.0f;
    trajectory_done_ = false;
}

// 根据相对位移更新轨迹目标，displacement 表示位移，from_input_pos 表示从输入位置
void Controller::move_incremental(float displacement, bool from_input_pos = true){
    if(from_input_pos){
        input_pos_ += displacement;
    } else{
        input_pos_ = pos_setpoint_ + displacement;
    }

    input_pos_updated();
}

// 启动齿槽转矩补偿校准
void Controller::start_anticogging_calibration() {
    // Ensure the cogging map was correctly allocated earlier and that the motor is capable of calibrating
    if (axis_->error_ == Axis::ERROR_NONE) {
        config_.anticogging.calib_anticogging = true;
    }
}

// 移除齿槽转矩补偿偏置
float Controller::remove_anticogging_bias()
{
    auto& cogmap = config_.anticogging.cogging_map; // 齿槽转矩补偿表
    
    auto sum = std::accumulate(std::begin(cogmap), std::end(cogmap), 0.0f); // 总和
    auto average = sum / std::size(cogmap); // 平均值

    // 数值
    for(auto& val : cogmap) {
        val -= average;
    }

    return average;
}


/*
 * This anti-cogging implementation iterates through each encoder position,
 * waits for zero velocity & position error,
 * then samples the current required to maintain that position.
 * 
 * This holding current is added as a feedforward term in the control loop.
 */
bool Controller::anticogging_calibration(float pos_estimate, float vel_estimate) { // 齿槽转矩补偿校准
    // Ja=Te+T_cog-Bw-T_l
    // 位置误差和速度误差接近零，维持电机静止的转矩主要由速度环积分项提供=>T_int = -T_cog
    float pos_err = input_pos_ - pos_estimate; // 目标位置与估算位置之差
    
    // 电机必须非常接近目标位置，并且基本处于静止状态，才允许记录补偿转矩
    if (std::abs(pos_err) <= config_.anticogging.calib_pos_threshold / (float)axis_->encoder_.config_.cpr &&
        std::abs(vel_estimate) < config_.anticogging.calib_vel_threshold / (float)axis_->encoder_.config_.cpr) {
        // 记录积分转矩(维持静止所需的转矩)
        config_.anticogging.cogging_map[std::clamp<uint32_t>(config_.anticogging.index++, 0, 3600)] = vel_integrator_torque_;
    }
    if (config_.anticogging.index < 3600) { // 更新下一个标定位置
        config_.control_mode = CONTROL_MODE_POSITION_CONTROL;
        input_pos_ = config_.anticogging.index * axis_->encoder_.getCoggingRatio();
        input_vel_ = 0.0f;
        input_torque_ = 0.0f;
        input_pos_updated();
        return false;
    } else {
        config_.anticogging.index = 0;
        config_.control_mode = CONTROL_MODE_POSITION_CONTROL;
        input_pos_ = 0.0f;  // Send the motor home
        input_vel_ = 0.0f;
        input_torque_ = 0.0f;
        input_pos_updated();
        anticogging_valid_ = true; // 标记补偿表有效
        config_.anticogging.calib_anticogging = false;
        return true;
    }
}

// 斜坡step
void Controller::set_input_pos_and_steps(float const pos) {
    input_pos_ = pos;
    if (config_.circular_setpoints) { // 循环(0~1  R=2.0 turn,S=3600=>最终step在0~3600间)
        float const range = config_.circular_setpoint_range;
        axis_->steps_ = (int64_t)(fmodf_pos(pos, range) / range * config_.steps_per_circular_range);
    } else { // 线性
        axis_->steps_ = (int64_t)(pos * config_.steps_per_circular_range);
    }
}

// 模式变化->更新位置信息pos_setpoint_
bool Controller::control_mode_updated() {
    if (config_.control_mode >= CONTROL_MODE_POSITION_CONTROL) {
        std::optional<float> estimate = (config_.circular_setpoints ?
                                pos_estimate_circular_src_ :
                                pos_estimate_linear_src_).any();
        if (!estimate.has_value()) {
            return false;
        }

        pos_setpoint_ = *estimate;
        set_input_pos_and_steps(*estimate);
    }
    return true;
}


// 更新滤波增益
void Controller::update_filter_gains() {
    // Ki=2*Wn,Kp=Wn^2
    float bandwidth = std::min(config_.input_filter_bandwidth, 0.25f * current_meas_hz); // 带宽
    input_filter_ki_ = 2.0f * bandwidth;  // basic conversion to discrete time
    input_filter_kp_ = 0.25f * (input_filter_ki_ * input_filter_ki_); // Critically damped
}

// 根据速度反馈和估算速度上限约束转矩
static float limitVel(const float vel_limit, const float vel_estimate, const float vel_gain, const float torque) {
    float Tmax = (vel_limit - vel_estimate) * vel_gain;
    float Tmin = (-vel_limit - vel_estimate) * vel_gain;
    return std::clamp(torque, Tmin, Tmax);
}

// 转矩计算(位置、速度、转矩前馈T=J*a、转矩补偿T_cog)
bool Controller::update() {
    // 获取反馈数据
    std::optional<float> pos_estimate_linear = pos_estimate_linear_src_.present(); // 连续多圈位置
    std::optional<float> pos_estimate_circular = pos_estimate_circular_src_.present(); // 周期位置
    std::optional<float> pos_wrap = pos_wrap_src_.present(); // 位置折返周期
    std::optional<float> vel_estimate = vel_estimate_src_.present(); // 机械速度估计值

    std::optional<float> anticogging_pos_estimate = axis_->encoder_.pos_estimate_.present(); // 齿槽补偿使用的编码器位置
    std::optional<float> anticogging_vel_estimate = axis_->encoder_.vel_estimate_.present(); // 齿槽标定使用的编码器速度

    // 外部 STEP/DIR 脉冲数量转换为目标位置
    if (axis_->step_dir_active_) {
        if (config_.circular_setpoints) {
            if (!pos_wrap.has_value()) {
                set_error(ERROR_INVALID_CIRCULAR_RANGE);
                return false;
            }

            // 周期位置模式 (N_step%N_range)N_step/N_range
            input_pos_ = (float)(axis_->steps_ % config_.steps_per_circular_range) * (*pos_wrap / (float)(config_.steps_per_circular_range));
        } else { // 多圈位置模式 Pos=N_step/N_range,单位turns
            input_pos_ = (float)(axis_->steps_) / (float)(config_.steps_per_circular_range);
        }
    }

    // 齿槽转矩标定：永磁体与定子齿槽相互作用产生的周期性转矩波动
    // 在低速运行时，容易表现为电机抖动、速度波动、位置保持不稳定和转矩不均匀
    // 齿槽转矩补偿的一般原理是建立一张与机械位置相关的补偿表
    if (config_.anticogging.calib_anticogging) {
        if (!anticogging_pos_estimate.has_value() || !anticogging_vel_estimate.has_value()) {
            set_error(ERROR_INVALID_ESTIMATE);
            return false;
        }
        // non-blocking
        anticogging_calibration(*anticogging_pos_estimate, *anticogging_vel_estimate);
    }

    // TODO also enable circular deltas for 2nd order filter, etc.
    if (config_.circular_setpoints) {
        if (!pos_wrap.has_value()) {
            set_error(ERROR_INVALID_CIRCULAR_RANGE);
            return false;
        }
        input_pos_ = fmodf_pos(input_pos_, *pos_wrap);
    }

    // Update inputs
    switch (config_.input_mode) {
        case INPUT_MODE_INACTIVE: { // 不更新内部的目标位置、速度和转矩
            // do nothing
        } break;
        case INPUT_MODE_PASSTHROUGH: { // 直接赋值
            pos_setpoint_ = input_pos_;
            vel_setpoint_ = input_vel_;
            torque_setpoint_ = input_torque_; 
        } break;
        case INPUT_MODE_VEL_RAMP: { // 速度斜坡
            float max_step_size = std::abs(current_meas_period * config_.vel_ramp_rate); // 最大速度变化量
            float full_step = input_vel_ - vel_setpoint_; // 速度设定值误差
            float step = std::clamp(full_step, -max_step_size, max_step_size); // 限制本周期的速度变化
            vel_setpoint_ += step; // 更新速度设定值
            torque_setpoint_ = (step / current_meas_period) * config_.inertia; // 加速度转矩前馈 T=Ja
        } break;
        case INPUT_MODE_TORQUE_RAMP: { // 转矩斜坡
            float max_step_size = std::abs(current_meas_period * config_.torque_ramp_rate); 
            float full_step = input_torque_ - torque_setpoint_;
            float step = std::clamp(full_step, -max_step_size, max_step_size);
            torque_setpoint_ += step;
        } break;
        case INPUT_MODE_POS_FILTER: { // TODO:二阶位置跟踪滤波器
            // 2nd order pos tracking filter
            float delta_pos = input_pos_ - pos_setpoint_; // 位置误差
            if (config_.circular_setpoints) {
                if (!pos_wrap.has_value()) {
                    set_error(ERROR_INVALID_CIRCULAR_RANGE);
                    return false;
                }
                delta_pos = wrap_pm(delta_pos, *pos_wrap);
            }
            float delta_vel = input_vel_ - vel_setpoint_; // 速度误差
            float accel = input_filter_kp_*delta_pos + input_filter_ki_*delta_vel; // 目标加速度
            torque_setpoint_ = accel * config_.inertia; // T=Accel*J
            vel_setpoint_ += current_meas_period * accel; // delta vel
            pos_setpoint_ += current_meas_period * vel_setpoint_; // Delta pos
        } break;
        case INPUT_MODE_MIRROR: { // 双轴跟随
            // 将另外一个电机轴的实际位置、实际速度及输出转矩，作为当前电机轴的控制指令
            if (config_.axis_to_mirror < AXIS_COUNT) {
                std::optional<float> other_pos = axes[config_.axis_to_mirror].encoder_.pos_estimate_.present(); // 另一个对象位置
                std::optional<float> other_vel = axes[config_.axis_to_mirror].encoder_.vel_estimate_.present(); // 另一个对象速度
                std::optional<float> other_torque = axes[config_.axis_to_mirror].controller_.torque_output_.present(); // 另一个对象转矩

                if (!other_pos.has_value() || !other_vel.has_value() || !other_torque.has_value()) {
                    set_error(ERROR_INVALID_ESTIMATE);
                    return false;
                }

                pos_setpoint_ = *other_pos * config_.mirror_ratio;
                vel_setpoint_ = *other_vel * config_.mirror_ratio;
                torque_setpoint_ = *other_torque * config_.torque_mirror_ratio;
            } else {
                set_error(ERROR_INVALID_MIRROR_AXIS);
                return false;
            }
        } break;
        // case INPUT_MODE_MIX_CHANNELS: {
        //     // NOT YET IMPLEMENTED
        // } break;
        case INPUT_MODE_TRAP_TRAJ: { // 梯形速度轨迹规划(位置-速度-加速度)
            if(input_pos_updated_){
                move_to_pos(input_pos_);
                input_pos_updated_ = false;
            }
            // Avoid updating uninitialized trajectory
            if (trajectory_done_)
                break;
            
                // 每个控制周期从轨迹规划器获取位置、速度、加速度
            if (axis_->trap_traj_.t_ > axis_->trap_traj_.Tf_) { // 规划完成
                // Drop into position control mode when done to avoid problems on loop counter delta overflow
                config_.control_mode = CONTROL_MODE_POSITION_CONTROL;
                pos_setpoint_ = axis_->trap_traj_.Xf_;
                vel_setpoint_ = 0.0f;
                torque_setpoint_ = 0.0f;
                trajectory_done_ = true;
            } else { // 基本P1=P0+1/2*a*t^2，V=V0+a*t，T=J*a
                TrapezoidalTrajectory::Step_t traj_step = axis_->trap_traj_.eval(axis_->trap_traj_.t_); // 轨迹步进
                pos_setpoint_ = traj_step.Y;
                vel_setpoint_ = traj_step.Yd;
                torque_setpoint_ = traj_step.Ydd * config_.inertia;
                axis_->trap_traj_.t_ += current_meas_period;
            }
            anticogging_pos_estimate = pos_setpoint_; // FF the position setpoint instead of the pos_estimate
        } break;
        case INPUT_MODE_TUNING: { // 正弦信号注入(注入周期性测试指令=>控制器频率响应测试、带宽测量、增益整定和系统辨识)
            autotuning_phase_ = wrap_pm_pi(autotuning_phase_ + (2.0f * M_PI * autotuning_.frequency * current_meas_period));
            float c = our_arm_cos_f32(autotuning_phase_);
            float s = our_arm_sin_f32(autotuning_phase_);
            // 相位累加
            pos_setpoint_ = input_pos_ + autotuning_.pos_amplitude * s; // + pos_amp_c * c
            vel_setpoint_ = input_vel_ + autotuning_.vel_amplitude * c;
            torque_setpoint_ = input_torque_ + autotuning_.torque_amplitude * -s;
        } break;
        default: {
            set_error(ERROR_INVALID_INPUT_MODE);
            return false;
        }
        
    }

    // Never command a setpoint beyond its limit
    // 目标速度与转矩限幅
    if(config_.enable_vel_limit) {
        vel_setpoint_ = std::clamp(vel_setpoint_, -config_.vel_limit, config_.vel_limit);
    }

    const float Tlim = axis_->motor_.max_available_torque(); // 取自 axis_->motor_.max_available_torque()
    torque_setpoint_ = std::clamp(torque_setpoint_, -Tlim, Tlim);

    // Position control only Kp+速度前馈
    // TODO Decide if we want to use encoder or pll position here
    float gain_scheduling_multiplier = 1.0f; // 增益调度倍率
    float vel_des = vel_setpoint_; // 速度des
    if (config_.control_mode >= CONTROL_MODE_POSITION_CONTROL) {
        float pos_err; // 目标位置与估算位置之差

        if (config_.circular_setpoints) { // 周期位置误差
            if (!pos_estimate_circular.has_value() || !pos_wrap.has_value()) {
                set_error(ERROR_INVALID_ESTIMATE);
                return false;
            }
            // Keep pos setpoint from drifting
            pos_setpoint_ = fmodf_pos(pos_setpoint_, *pos_wrap);
            // Circular delta
            pos_err = pos_setpoint_ - *pos_estimate_circular;
            pos_err = wrap_pm(pos_err, *pos_wrap);
        } else {
            if (!pos_estimate_linear.has_value()) {
                set_error(ERROR_INVALID_ESTIMATE);
                return false;
            }
            pos_err = pos_setpoint_ - *pos_estimate_linear;
        }

        vel_des += config_.pos_gain * pos_err; // 位置环P控制

        // V-shaped gain shedule based on position error
        // V 形增益调度(位置误差小->增益小)
        float abs_pos_err = std::abs(pos_err);
        if (config_.enable_gain_scheduling && abs_pos_err <= config_.gain_scheduling_width) {
            // 位置误差接近零时，逐渐降低速度环 P 和 I 增益，减少位置保持时的抖动
            gain_scheduling_multiplier = abs_pos_err / config_.gain_scheduling_width;
        }
    }

    // Velocity limiting
    // 速度限制
    float vel_lim = config_.vel_limit;
    if (config_.enable_vel_limit) {
        vel_des = std::clamp(vel_des, -vel_lim, vel_lim);
    }

    // Check for overspeed fault (done in this module (controller) for cohesion with vel_lim)
    // 超速保护
    if (config_.enable_overspeed_error) {  // 0.0f to disable
        if (!vel_estimate.has_value()) {
            set_error(ERROR_INVALID_ESTIMATE);
            return false;
        }
        if (std::abs(*vel_estimate) > config_.vel_limit_tolerance * vel_lim) {
            set_error(ERROR_OVERSPEED);
            return false;
        }
    }

    // TODO: Change to controller working in torque units
    // Torque per amp gain scheduling (ACIM)
    // ACIM 感应电机增益调度
    float vel_gain = config_.vel_gain; // 速度环比例增益
    float vel_integrator_gain = config_.vel_integrator_gain; // 速度环积分增益

    // 感应电机的转矩产生能力与转子磁链有关，因此根据磁链大小动态调整速度环增益
    if (axis_->motor_.config_.motor_type == Motor::MOTOR_TYPE_ACIM) { 
        float effective_flux = axis_->acim_estimator_.rotor_flux_; // 有效磁链
        float minflux = axis_->motor_.config_.acim_gain_min_flux; // 最小磁链
        if (std::abs(effective_flux) < minflux)
            effective_flux = std::copysignf(minflux, effective_flux);
        vel_gain /= effective_flux;
        vel_integrator_gain /= effective_flux;
        // TODO: also scale the integral value which is also changing units.
        // (or again just do control in torque units)
    }

    // Velocity control
    float torque = torque_setpoint_; // 初始转矩

    // Anti-cogging is enabled after calibration
    // We get the current position and apply a current feed-forward
    // ensuring that we handle negative encoder positions properly (-1 == motor->encoder.encoder_cpr - 1)
    // 齿槽转矩前馈补偿(改善电机的低速平稳性)
    if (anticogging_valid_ && config_.anticogging.anticogging_enabled) {
        if (!anticogging_pos_estimate.has_value()) {
            set_error(ERROR_INVALID_ESTIMATE);
            return false;
        }
        float anticogging_pos = *anticogging_pos_estimate / axis_->encoder_.getCoggingRatio(); // 齿槽转矩补偿位置
        torque += config_.anticogging.cogging_map[std::clamp(mod((int)anticogging_pos, 3600), 0, 3600)]; // T=T_ff+T_cog
    }

    // 速度环
    float v_err = 0.0f;
    if (config_.control_mode >= CONTROL_MODE_VELOCITY_CONTROL) {
        if (!vel_estimate.has_value()) {
            set_error(ERROR_INVALID_ESTIMATE);
            return false;
        }

        // T_ff+T_cog+Tp(速度)+Ti(速度)
        v_err = vel_des - *vel_estimate;
        torque += (vel_gain * gain_scheduling_multiplier) * v_err;

        // Velocity integral action before limiting
        torque += vel_integrator_torque_;
    }

    // Velocity limiting in current mode
    // 转矩模式下的速度限制
    if (config_.control_mode < CONTROL_MODE_VELOCITY_CONTROL && config_.enable_torque_mode_vel_limit) {
        if (!vel_estimate.has_value()) {
            set_error(ERROR_INVALID_ESTIMATE);
            return false;
        }
        torque = limitVel(config_.vel_limit, *vel_estimate, vel_gain, torque);
    }

    // Torque limiting
    bool limited = false; // 限幅后
    if (torque > Tlim) {
        limited = true;
        torque = Tlim;
    }
    if (torque < -Tlim) {
        limited = true;
        torque = -Tlim;
    }

    // Velocity integrator (behaviour dependent on limiting)
    if (config_.control_mode < CONTROL_MODE_VELOCITY_CONTROL) { // 非速度闭环模式
        // reset integral if not in use
        vel_integrator_torque_ = 0.0f;
    } else { 
        if (limited) { // 积分抗饱和=>积分值乘以 0.99 衰减
            // TODO make decayfactor configurable
            vel_integrator_torque_ *= 0.99f;
        } else {
            vel_integrator_torque_ += ((vel_integrator_gain * gain_scheduling_multiplier) * current_meas_period) * v_err;
        }
        // integrator limiting to prevent windup 
        vel_integrator_torque_ = std::clamp(vel_integrator_torque_, -config_.vel_integrator_limit, config_.vel_integrator_limit);
    }

    // 电气功率计算 P_e
    float ideal_electrical_power = 0.0f;
    if (axis_->motor_.config_.motor_type != Motor::MOTOR_TYPE_GIMBAL) { // 电气功率扣除铜损
        // P_e = P_in-P_cu=3/2*Rs*(Id^2+Iq^2)
        ideal_electrical_power = axis_->motor_.current_control_.power_ - \
            SQ(axis_->motor_.current_control_.Iq_measured_) * 1.5f * axis_->motor_.config_.phase_resistance - \
            SQ(axis_->motor_.current_control_.Id_measured_) * 1.5f * axis_->motor_.config_.phase_resistance;
    }
    else {
        ideal_electrical_power = axis_->motor_.current_control_.power_;
    }

    // 机械功率计算 P_m = T*W=2*pi*T*v
    mechanical_power_ += config_.mechanical_power_bandwidth * current_meas_period * (torque * *vel_estimate * M_PI * 2.0f - mechanical_power_);
    electrical_power_ += config_.electrical_power_bandwidth * current_meas_period * (ideal_electrical_power - electrical_power_);

    // Spinout check
    // If mechanical power is negative (braking) and measured power is positive, something is wrong
    // This indicates that the controller is trying to stop, but torque is being produced.
    // Usually caused by an incorrect encoder offset
    // TODO:Spinout 防飞车保护(如果控制器正在尝试制动电机，但电气功率仍然表现为向电机输入能量，说明控制可能出现异常)
    if (mechanical_power_ < config_.spinout_mechanical_power_threshold && electrical_power_ > config_.spinout_electrical_power_threshold) {
        set_error(ERROR_SPINOUT_DETECTED);
        return false;
    }

    torque_output_ = torque; // 最终力矩

    // TODO: this is inconsistent with the other errors which are sticky.
    // However if we make ERROR_INVALID_ESTIMATE sticky then it will be
    // confusing that a normal sequence of motor calibration + encoder
    // calibration would leave the controller in an error state.
    error_ &= ~ERROR_INVALID_ESTIMATE;
    return true;
}
