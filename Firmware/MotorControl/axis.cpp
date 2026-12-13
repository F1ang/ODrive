
#include <stdlib.h>
#include <functional>
#include "gpio.h"

#include "odrive_main.h"
#include "utils.hpp"
#include "communication/interface_can.hpp"

// 轴，axis_num 表示目标轴编号
Axis::Axis(int axis_num,
           // 默认步进GPIO引脚
           uint16_t default_step_gpio_pin,
           // 默认方向GPIO引脚
           uint16_t default_dir_gpio_pin,
           // 线程优先级
           osPriority thread_priority,
           // 编码器
           Encoder& encoder,
           // 无传感器估算器
           SensorlessEstimator& sensorless_estimator,
           // 控制器
           Controller& controller,
           // 电机
           Motor& motor,
           // 梯形轨迹
           TrapezoidalTrajectory& trap,
           // 最小限位开关
           Endstop& min_endstop,
           // 最大限位开关
           Endstop& max_endstop,
           // 机械制动
           MechanicalBrake& mechanical_brake)
    : axis_num_(axis_num),
      default_step_gpio_pin_(default_step_gpio_pin),
      default_dir_gpio_pin_(default_dir_gpio_pin),
      thread_priority_(thread_priority),
      encoder_(encoder),
      sensorless_estimator_(sensorless_estimator),
      controller_(controller),
      motor_(motor),
      trap_traj_(trap),
      min_endstop_(min_endstop),
      max_endstop_(max_endstop),
      mechanical_brake_(mechanical_brake)
{
    encoder_.axis_ = this;
    sensorless_estimator_.axis_ = this;
    controller_.axis_ = this;
    motor_.axis_ = this;
    trap_traj_.axis_ = this;
    min_endstop_.axis_ = this;
    max_endstop_.axis_ = this;
    mechanical_brake_.axis_ = this;
}

// 默认配置
Axis::LockinConfig_t Axis::default_calibration() {
    Axis::LockinConfig_t config; // 配置
    config.current = 10.0f;           // [A]
    config.ramp_time = 0.4f;          // [s]
    config.ramp_distance = 1 * M_PI;  // [rad]
    config.accel = 20.0f;     // [rad/s^2]
    config.vel = 40.0f; // [rad/s]
    config.finish_distance = 100.0f * 2.0f * M_PI;  // [rad]
    config.finish_on_vel = false;
    config.finish_on_distance = true;
    config.finish_on_enc_idx = true;
    return config;
}

// 默认无感参数
Axis::LockinConfig_t Axis::default_sensorless() {
    Axis::LockinConfig_t config; // 配置
    config.current = 10.0f;           // [A]
    config.ramp_time = 0.4f;          // [s]
    config.ramp_distance = 1 * M_PI;  // [rad]
    config.accel = 200.0f;     // [rad/s^2]
    config.vel = 400.0f; // [rad/s]
    config.finish_distance = 100.0f;  // [rad]
    config.finish_on_vel = true;
    config.finish_on_distance = false;
    config.finish_on_enc_idx = false;
    return config;
}

// 步进回调，ctx 表示调用方传递的上下文
static void step_cb_wrapper(void* ctx) {
    reinterpret_cast<Axis*>(ctx)->step_cb();
}

// 应用当前模块的配置
bool Axis::apply_config() {
    config_.parent = this;
    decode_step_dir_pins(); // 指定运动方向
    watchdog_feed();// 喂狗
    return true;
}

// 清除配置
void Axis::clear_config() {
    config_ = {};
    config_.step_gpio_pin = default_step_gpio_pin_;
    config_.dir_gpio_pin = default_dir_gpio_pin_;
    config_.can.node_id = axis_num_;
}

// 运行状态状态机循环包装器，ctx 表示调用方传递的上下文
static void run_state_machine_loop_wrapper(void* ctx) {
    reinterpret_cast<Axis*>(ctx)->run_state_machine_loop();
    reinterpret_cast<Axis*>(ctx)->thread_id_valid_ = false;
}

// @brief Starts run_state_machine_loop in a new thread
void Axis::start_thread() { // 状态机
    osThreadDef(thread_def, run_state_machine_loop_wrapper, thread_priority_, 0, stack_size_ / sizeof(StackType_t));
    thread_id_ = osThreadCreate(osThread(thread_def), this);
    thread_id_valid_ = true;
}

/**
 * @brief Blocks until at least one complete control loop has been executed.
 */
bool Axis::wait_for_control_iteration() { // 等待控制周期执行完成
    osSignalWait(0x0001, osWaitForever); // this might return instantly
    osSignalWait(0x0001, osWaitForever); // this might be triggered at the
                                         // end of a control loop iteration
                                         // which was started before we entered
                                         // this function
    osSignalWait(0x0001, osWaitForever);
    return true;
}

// step/direction interface
void Axis::step_cb() {
    if (step_dir_active_) { // 步进
        dir_gpio_.read() ? ++steps_ : --steps_;
        controller_.input_pos_updated();
    }
}

// 指定运动方向
void Axis::decode_step_dir_pins() {
    step_gpio_ = get_gpio(config_.step_gpio_pin);
    dir_gpio_ = get_gpio(config_.dir_gpio_pin);
}

// @brief (de)activates step/dir input
// 通过 GPIO 边沿中断接收脉冲，并结合 DIR 引脚判断电机运动方向
void Axis::set_step_dir_active(bool active) {
    if (active) {
        // Subscribe to rising edges of the step GPIO (订阅上升沿，	不订阅下降沿，回调，this)
        if (!step_gpio_.subscribe(true, false, step_cb_wrapper, this)) {
            odrv.misconfigured_ = true;
        }

        step_dir_active_ = true;
    } else {
        step_dir_active_ = false;

        // Unsubscribe from step GPIO
        // TODO: if we change the GPIO while the subscription is active and then
        // unsubscribe then the unsubscribe is for the wrong pin.
        step_gpio_.unsubscribe();
    }
}

// @brief Do axis level checks and call subcomponent do_checks
// Returns true if everything is ok.
// 过温降额、MOS/PCB温度
bool Axis::do_checks(uint32_t timestamp) {
    // Sub-components should use set_error which will propegate to this error_
    motor_.effective_current_lim(); // 温度降额电流(区分普通PMSM模式、云台电机模式)
    motor_.do_checks(timestamp); // 检查栅极驱动、MOS/PCB温度

    // Check for endstop presses
    if (min_endstop_.config_.enabled && min_endstop_.rose() && !(current_state_ == AXIS_STATE_HOMING)) {
        error_ |= ERROR_MIN_ENDSTOP_PRESSED;
    } else if (max_endstop_.config_.enabled && max_endstop_.rose() && !(current_state_ == AXIS_STATE_HOMING)) {
        error_ |= ERROR_MAX_ENDSTOP_PRESSED;
    }

    return check_for_errors();
}

// @brief Feed the watchdog to prevent watchdog timeouts.
void Axis::watchdog_feed() { // 计算喂狗时需要重装的计数
    watchdog_current_value_ = get_watchdog_reset();
}

// @brief Check the watchdog timer for expiration. Also sets the watchdog error bit if expired.
// 检查看门狗是否超时(超时后不会直接复位 MCU)
bool Axis::watchdog_check() {
    if (!config_.enable_watchdog) return true;

    // explicit check here to ensure that we don't underflow back to UINT32_MAX
    if (watchdog_current_value_ > 0) {
        watchdog_current_value_--;
        return true;
    } else {
        error_ |= ERROR_WATCHDOG_TIMER_EXPIRED;
        return false;
    }
}

// 配置开环参数run_lockin_spin() -> motor_.arm() ->OpenLoopController::update()
// 参数:配置，成功结束后是否保持电机使能，开环运行期间执行的回调函数
bool Axis::run_lockin_spin(const LockinConfig_t &lockin_config, bool remain_armed,
        std::function<bool(bool)> loop_cb) {
    CRITICAL_SECTION() { // 清零开环控制器的运行状态
        // Reset state variables
        open_loop_controller_.Idq_setpoint_ = {0.0f, 0.0f};
        open_loop_controller_.Vdq_setpoint_ = {0.0f, 0.0f};
        open_loop_controller_.phase_ = 0.0f;
        open_loop_controller_.phase_vel_ = 0.0f;

        open_loop_controller_.max_current_ramp_ = lockin_config.current / lockin_config.ramp_time;
        open_loop_controller_.max_voltage_ramp_ = lockin_config.current / lockin_config.ramp_time;
        open_loop_controller_.max_phase_vel_ramp_ = lockin_config.accel;
        open_loop_controller_.target_current_ = motor_.config_.motor_type != Motor::MOTOR_TYPE_GIMBAL ? lockin_config.current : 0.0f;
        open_loop_controller_.target_voltage_ = motor_.config_.motor_type != Motor::MOTOR_TYPE_GIMBAL ? 0.0f : lockin_config.current;
        open_loop_controller_.target_vel_ = lockin_config.vel;
        open_loop_controller_.total_distance_ = 0.0f;

        motor_.current_control_.enable_current_control_src_ = motor_.config_.motor_type != Motor::MOTOR_TYPE_GIMBAL;
        motor_.current_control_.Idq_setpoint_src_.connect_to(&open_loop_controller_.Idq_setpoint_);
        motor_.current_control_.Vdq_setpoint_src_.connect_to(&open_loop_controller_.Vdq_setpoint_);

        motor_.current_control_.phase_src_.connect_to(&open_loop_controller_.phase_);
        acim_estimator_.rotor_phase_src_.connect_to(&open_loop_controller_.phase_);
        
        motor_.phase_vel_src_.connect_to(&open_loop_controller_.phase_vel_);
        motor_.current_control_.phase_vel_src_.connect_to(&open_loop_controller_.phase_vel_);
        acim_estimator_.rotor_phase_vel_src_.connect_to(&open_loop_controller_.phase_vel_);
    }
    wait_for_control_iteration(); // 等待同步

    motor_.arm(&motor_.current_control_); // 使能电机

    bool subscribed_to_idx_once = false; // 已订阅到索引单次
    bool success = false; // 操作是否成功
    float dir = lockin_config.vel >= 0.0f ? 1.0f : -1.0f; // 方向

    while ((requested_state_ == AXIS_STATE_UNDEFINED) && motor_.is_armed_) {
        bool reached_target_vel = std::abs(open_loop_controller_.phase_vel_.any().value_or(0.0f) - lockin_config.vel) <= std::numeric_limits<float>::epsilon(); // 判断是否到达目标速度
        bool reached_target_dist = open_loop_controller_.total_distance_.any().value_or(0.0f) * dir >= lockin_config.finish_distance * dir; // 判断是否达到目标距离

        // Check if terminal condition is reached
        // 终止条件
        bool terminal_condition = (reached_target_vel && lockin_config.finish_on_vel)
                               || (reached_target_dist && lockin_config.finish_on_distance)
                               || (encoder_.index_found_ && lockin_config.finish_on_enc_idx);
        if (terminal_condition) {
            success = true;
            break;
        }

        // Activate index pin as soon as target velocity was reached. This is
        // to avoid hitting the index from the wrong direction.
        if (reached_target_vel && !encoder_.index_found_ && !subscribed_to_idx_once) {
            encoder_.set_idx_subscribe(true);
            subscribed_to_idx_once = true;
        }

        if (loop_cb) // 是否采用外部提供的函数
            if (!loop_cb(reached_target_vel)) 
                break;

        // TODO: use new sync function instead
        asm volatile ("" ::: "memory");
        osDelay(1);
    }

    if (!success || !remain_armed) {
        motor_.disarm();
    }

    return success;
}

// 建立闭环数据通道，使能电机(强拖->无感运行切换处理)
bool Axis::start_closed_loop_control() {
    bool sensorless_mode = config_.enable_sensorless_mode; // 无感模式

    if (sensorless_mode) {
        // TODO: restart if desired
        // 强拖成功后保持电机使能，以便直接切换到无感闭环控制
        if (!run_lockin_spin(config_.sensorless_ramp, true)) { // 开环拖动，建立转速
            return false;
        }
    }

    // Hook up the data paths between the components 编码器模式
    CRITICAL_SECTION() {
        if (sensorless_mode) { // 无感模式
            controller_.pos_estimate_linear_src_.disconnect(); // 断开编码器位置反馈
            controller_.pos_estimate_circular_src_.disconnect(); // 断开循环位置反馈
            controller_.pos_wrap_src_.disconnect();
            controller_.vel_estimate_src_.connect_to(&sensorless_estimator_.vel_estimate_); // 将速度反馈连接到无感估算器
        } else if (controller_.config_.load_encoder_axis < AXIS_COUNT) { // 编码器模式
            Axis* ax = &axes[controller_.config_.load_encoder_axis]; // 允许其他轴的编码器作为负载侧位置、速度反馈
            controller_.pos_estimate_circular_src_.connect_to(&ax->encoder_.pos_circular_); // 编码器位置
            controller_.pos_wrap_src_.connect_to(&controller_.config_.circular_setpoint_range);
            controller_.pos_estimate_linear_src_.connect_to(&ax->encoder_.pos_estimate_);
            controller_.vel_estimate_src_.connect_to(&ax->encoder_.vel_estimate_);
        } else {
            controller_.pos_estimate_circular_src_.disconnect();
            controller_.pos_estimate_linear_src_.disconnect();
            controller_.pos_wrap_src_.disconnect();
            controller_.vel_estimate_src_.disconnect();
            controller_.set_error(Controller::ERROR_INVALID_LOAD_ENCODER);
            return false;
        }

        // To avoid any transient on startup, we intialize the setpoint to be the current position
        controller_.control_mode_updated(); // 模式变化->更新位置信息pos_setpoint_
        controller_.input_pos_updated();

        // Avoid integrator windup issues
        controller_.vel_integrator_torque_ = 0.0f;

        motor_.torque_setpoint_src_.connect_to(&controller_.torque_output_); // 力矩->Motor
        motor_.direction_ = sensorless_mode ? 1.0f : encoder_.config_.direction;

        // 目标Idq
        motor_.current_control_.enable_current_control_src_ = motor_.config_.motor_type != Motor::MOTOR_TYPE_GIMBAL;
        motor_.current_control_.Idq_setpoint_src_.connect_to(&motor_.Idq_setpoint_);
        motor_.current_control_.Vdq_setpoint_src_.connect_to(&motor_.Vdq_setpoint_);

        bool is_acim = motor_.config_.motor_type == Motor::MOTOR_TYPE_ACIM; // 是否感应电机

        // phase
        OutputPort<float>* phase_src = sensorless_mode ? &sensorless_estimator_.phase_ : &encoder_.phase_; // 相位的信号来源
        acim_estimator_.rotor_phase_src_.connect_to(phase_src); // ACIM 转子角度估算
        OutputPort<float>* stator_phase_src = is_acim ? &acim_estimator_.stator_phase_ : phase_src; // 定子相位的信号来源
        motor_.current_control_.phase_src_.connect_to(stator_phase_src);

        // phase vel
        // PMSM：直接使用编码器或无感估算器的电角度，ACIM：使用 ACIM 估算器提供的定子磁场角度
        OutputPort<float>* phase_vel_src = sensorless_mode ? &sensorless_estimator_.phase_vel_ : &encoder_.phase_vel_; // 估算或给定的电角速度的信号来源
        acim_estimator_.rotor_phase_vel_src_.connect_to(phase_vel_src);
        OutputPort<float>* stator_phase_vel_src = is_acim ? &acim_estimator_.stator_phase_vel_ : phase_vel_src; // 定子相位速度的信号来源
        
        // 电角速度来源
        motor_.phase_vel_src_.connect_to(stator_phase_vel_src);
        motor_.current_control_.phase_vel_src_.connect_to(stator_phase_vel_src);
        
        // 无感模式平滑切换(减少切换瞬间的速度突变)
        if (sensorless_mode) {
            // Make the final velocity of the loĉk-in spin the setpoint of the
            // closed loop controller to allow for smooth transition.
            float vel = config_.sensorless_ramp.vel / (2.0f * M_PI * motor_.config_.pole_pairs); // 速度
            controller_.input_vel_ = vel;
            controller_.vel_setpoint_ = vel;
        }
    }

    // In sensorless mode the motor is already armed.
    if (!motor_.is_armed_) { // 使能电机
        wait_for_control_iteration();
        motor_.arm(&motor_.current_control_);
    }

    return true;
}

// 停止闭环控制并解除输出
bool Axis::stop_closed_loop_control() {
    motor_.disarm(); 
    return check_for_errors();
}

// 闭环->检查退出条件
bool Axis::run_closed_loop_control_loop() {
    // 连接 Controller 的位置、速度反馈。
    // 连接 Encoder 或 Sensorless 的相位、速度反馈。
    // 将 Controller 的力矩输出连接到 Motor。
    // 将电流、电压、相位等数据源连接到 FOC。
    // 如果电机尚未使能，调用 motor_.arm()
    start_closed_loop_control();
    set_step_dir_active(config_.enable_step_dir); // 运行的目标方向确定

    while ((requested_state_ == AXIS_STATE_UNDEFINED) && motor_.is_armed_) {
        osDelay(1);
    }

    set_step_dir_active(config_.enable_step_dir && config_.step_dir_always_on); // 退出闭环后仍然保持 STEP/DIR GPIO 订阅
    stop_closed_loop_control();

    return check_for_errors();
}

// Slowly drive in the negative direction at homing_speed until the min endstop is pressed
// When pressed, set the linear count to the offset (default 0), and then go to position 0
// -> 执行Controller::update()
// 速度控制搜索限位->梯形轨迹退出限位->建立机械零点
bool Axis::run_homing() {
    // TODO: theoretically this check should be inside the update loop,
    // otherwise someone could disable the endstop while homing is in progress.
    if (!min_endstop_.config_.enabled) {
        return error_ |= ERROR_HOMING_WITHOUT_ENDSTOP, false;
    }

    // 速度控制搜索限位
    controller_.config_.control_mode = Controller::CONTROL_MODE_VELOCITY_CONTROL;
    controller_.config_.input_mode = Controller::INPUT_MODE_VEL_RAMP;

    controller_.input_pos_ = 0.0f;
    controller_.input_pos_updated();
    controller_.input_vel_ = -controller_.config_.homing_speed; // turns/s
    controller_.input_torque_ = 0.0f;

    homing_.is_homed = false;

    error_ &= ~ERROR_MIN_ENDSTOP_PRESSED;

    bool done = false;

    // 启动闭环控制
    start_closed_loop_control();

    // 等待限位开关触发
    while ((requested_state_ == AXIS_STATE_UNDEFINED) && motor_.is_armed_ && !(done = min_endstop_.get_state())) {
        osDelay(1);
    }

    // 停止闭环控制
    stop_closed_loop_control();
    
    controller_.input_vel_ = 0.0f;

    if (!done) {
        return false;
    }

    // 梯形轨迹退出限位
    error_ &= ~ERROR_MIN_ENDSTOP_PRESSED; // clear this error since we deliberately drove into the endstop

    std::optional<float> pos_estimate_local = encoder_.pos_estimate_.any(); // 获取触发限位后的当前位置
    if (pos_estimate_local == std::nullopt || !pos_estimate_local.has_value()){
        return error_ |= ERROR_UNKNOWN_POSITION, false;
    }
    
    // 梯形速度轨迹规划
    controller_.config_.control_mode = Controller::CONTROL_MODE_POSITION_CONTROL;
    controller_.config_.input_mode = Controller::INPUT_MODE_TRAP_TRAJ;

    // Initialize closed loop control, and then set the desired location.
    start_closed_loop_control();
    
    // 偏移后的目标位置(触发限位后读取的位置+配置的限位偏移距离)
    controller_.input_pos_ = pos_estimate_local.value() + min_endstop_.config_.offset; 
    controller_.pos_setpoint_ = pos_estimate_local.value();
    controller_.vel_setpoint_ = 0.0f;
    controller_.input_pos_updated();

    // Synchronization issue.  Ensure trajectory_done is false prior to the while loop, so that
    // the controller has time to run move_to_pos() on the next update()
    controller_.trajectory_done_ = false; 
    
    while ((requested_state_ == AXIS_STATE_UNDEFINED) && motor_.is_armed_ && !(done = controller_.trajectory_done_)) {
        osDelay(1);
    }

    stop_closed_loop_control();

    if (!done) {
        return false;
    }

    // Set the current position to 0, the target to zero, and make sure we're path planning from 0 to 0
    encoder_.set_linear_count(0); // 设置机械零位

    // 双编码器机械零点同步清零
    const auto load_encoder_axis = controller_.config_.load_encoder_axis;
    if(load_encoder_axis != axis_num_ && load_encoder_axis < AXIS_COUNT) {
        axes[load_encoder_axis].encoder_.set_linear_count(0);
    }
    controller_.input_pos_ = 0.0f;
    controller_.pos_setpoint_ = 0.0f;
    controller_.vel_setpoint_ = 0.0f;
    controller_.input_pos_updated();

    // Force encoder estimate to update
    osDelay(1);

    homing_.is_homed = true;

    return check_for_errors();
}

// IDLE任务
bool Axis::run_idle_loop() {
    last_drv_fault_ = motor_.gate_driver_.get_error();
    mechanical_brake_.engage(); // 机械抱闸状态
    set_step_dir_active(config_.enable_step_dir && config_.step_dir_always_on); // 电机运动方向
    while (requested_state_ == AXIS_STATE_UNDEFINED) { // 等待 requested_state_ 改变
        motor_.setup();
        osDelay(1);
    }
    return check_for_errors();
}

// Infinite loop that does calibration and enters main control loop as appropriate
void Axis::run_state_machine_loop() {
    for (;;) {
        // Load the task chain if a specific request is pending
        if (requested_state_ != AXIS_STATE_UNDEFINED) { // 任务队列推进机制
            size_t pos = 0; // 位置
            if (requested_state_ == AXIS_STATE_STARTUP_SEQUENCE) { // 上电启动序列
                if (config_.startup_motor_calibration) // 电机参数校准
                    task_chain_[pos++] = AXIS_STATE_MOTOR_CALIBRATION;
                if (config_.startup_encoder_index_search && encoder_.config_.use_index) // 编码器 Z 相搜索
                    task_chain_[pos++] = AXIS_STATE_ENCODER_INDEX_SEARCH;
                if (config_.startup_encoder_offset_calibration) // 编码器偏移校准
                    task_chain_[pos++] = AXIS_STATE_ENCODER_OFFSET_CALIBRATION;
                if (config_.startup_homing) // 机械回零
                    task_chain_[pos++] = AXIS_STATE_HOMING;
                if (config_.startup_closed_loop_control) // 闭环控制
                    task_chain_[pos++] = AXIS_STATE_CLOSED_LOOP_CONTROL;
                task_chain_[pos++] = AXIS_STATE_IDLE; // 空闲状态
            } else if (requested_state_ == AXIS_STATE_FULL_CALIBRATION_SEQUENCE) { // 完整校准序列
                task_chain_[pos++] = AXIS_STATE_MOTOR_CALIBRATION; // 电机参数校准
                if (encoder_.config_.mode == ODriveIntf::EncoderIntf::MODE_HALL) // 仅 HALL 编码器执行
                    task_chain_[pos++] = AXIS_STATE_ENCODER_HALL_POLARITY_CALIBRATION;
                if (encoder_.config_.use_index) // 仅开启 Z 相索引时执行
                    task_chain_[pos++] = AXIS_STATE_ENCODER_INDEX_SEARCH;
                task_chain_[pos++] = AXIS_STATE_ENCODER_OFFSET_CALIBRATION; // 编码器电角度偏移校准
                task_chain_[pos++] = AXIS_STATE_IDLE;
            } else if (requested_state_ != AXIS_STATE_UNDEFINED) { // 单独执行指定任务
                task_chain_[pos++] = requested_state_;
                task_chain_[pos++] = AXIS_STATE_IDLE;
            }
            task_chain_[pos++] = AXIS_STATE_UNDEFINED;  // TODO: bounds checking
            requested_state_ = AXIS_STATE_UNDEFINED;
            // Auto-clear any invalid state error
            error_ &= ~ERROR_INVALID_STATE;
        }

        // Note that current_state is a reference to task_chain_[0]
        // Run the specified state
        // Handlers should exit if requested_state != AXIS_STATE_UNDEFINED
        bool status; // 状态
        switch (current_state_) { // task_chain_[0]的引用
            case AXIS_STATE_MOTOR_CALIBRATION: { // 电机参数校准
                // These error checks are a hacky way to force legacy behavior
                // when an error is raised. TODO: remove this when we overhaul
                // the error architecture
                // (https://github.com/madcowswe/ODrive/issues/526).
                //if (odrv.any_error())
                //    goto invalid_state_label;
                status = motor_.run_calibration();
            } break;

            case AXIS_STATE_ENCODER_INDEX_SEARCH: { // 编码器 Z 相搜索
                //if (odrv.any_error())
                //    goto invalid_state_label;
                if (!motor_.is_calibrated_)
                    goto invalid_state_label;

                status = encoder_.run_index_search();
            } break;

            case AXIS_STATE_ENCODER_DIR_FIND: { // 编码器方向检测
                //if (odrv.any_error())
                //    goto invalid_state_label;
                if (!motor_.is_calibrated_)
                    goto invalid_state_label;

                status = encoder_.run_direction_find();
                // Help facilitate encoder.is_ready without reboot
                if (status)
                    encoder_.apply_config(motor_.config_.motor_type);
            } break;

            case AXIS_STATE_ENCODER_HALL_POLARITY_CALIBRATION: { // 校准霍尔信号的极性配置
                if (!motor_.is_calibrated_)
                    goto invalid_state_label;

                status = encoder_.run_hall_polarity_calibration();
            } break;

            case AXIS_STATE_ENCODER_HALL_PHASE_CALIBRATION: { // 校准六个霍尔边沿的实际电角度位置
                if (!motor_.is_calibrated_)
                    goto invalid_state_label;

                if (!encoder_.config_.hall_polarity_calibrated) {
                    encoder_.set_error(ODriveIntf::EncoderIntf::ERROR_HALL_NOT_CALIBRATED_YET);
                    goto invalid_state_label;
                }

                status = encoder_.run_hall_phase_calibration();
            } break;

            case AXIS_STATE_HOMING: { // 机械回零
                Controller::ControlMode stored_control_mode = controller_.config_.control_mode; // 已保存控制模式
                Controller::InputMode stored_input_mode = controller_.config_.input_mode; // 已保存输入模式
                
                status = run_homing();

                controller_.config_.control_mode = stored_control_mode;
                controller_.config_.input_mode = stored_input_mode;
            } break;

            case AXIS_STATE_ENCODER_OFFSET_CALIBRATION: { // 编码器电角度偏移校准
                //if (odrv.any_error())
                //    goto invalid_state_label;
                if (!motor_.is_calibrated_)
                    goto invalid_state_label;
                status = encoder_.run_offset_calibration();
            } break;

            case AXIS_STATE_LOCKIN_SPIN: { // 开环控制
                //if (odrv.any_error())
                //    goto invalid_state_label;
                if (!motor_.is_calibrated_ || encoder_.config_.direction==0)
                    goto invalid_state_label;
                status = run_lockin_spin(config_.general_lockin, false);
            } break;

            case AXIS_STATE_CLOSED_LOOP_CONTROL: { // 闭环控制
                //if (odrv.any_error())
                //    goto invalid_state_label;
                if (!motor_.is_calibrated_ || (encoder_.config_.direction==0 && !config_.enable_sensorless_mode))
                    goto invalid_state_label;
                watchdog_feed();
                status = run_closed_loop_control_loop();
            } break;

            case AXIS_STATE_IDLE: {
                run_idle_loop();
                status = true;
            } break;

            default:
            invalid_state_label:
                error_ |= ERROR_INVALID_STATE;
                status = false;  // this will set the state to idle
                break;
        }

        // If the state failed, go to idle, else advance task chain
        if (!status) { // 任务失败->清空整个任务队列
            std::fill(task_chain_.begin(), task_chain_.end(), AXIS_STATE_UNDEFINED);
            current_state_ = AXIS_STATE_IDLE;
        } else { // 任务队列推进(循环) 复杂度为 O(N)
            std::rotate(task_chain_.begin(), task_chain_.begin() + 1, task_chain_.end()); // 队列左移,current_state_执行下一个任务
            task_chain_.back() = AXIS_STATE_UNDEFINED;
        }
    }
}
