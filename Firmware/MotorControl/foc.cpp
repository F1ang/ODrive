
#include "foc.hpp"
#include <board.h>

// 接收本次电流与母线电压采样
Motor::Error AlphaBetaFrameController::on_measurement(
            // 直流母线电压
            std::optional<float> vbus_voltage,
            // 各相电流
            std::optional<std::array<float, 3>> currents,
            // 输入采样对应的定时器计数
            uint32_t input_timestamp) {

    std::optional<float2D> Ialpha_beta; // 静止坐标系中的α、β轴电流
    
    if (currents.has_value()) {
        // Clarke transform
        Ialpha_beta = {
            (*currents)[0],
            one_by_sqrt3 * ((*currents)[1] - (*currents)[2])
        };
    }
    
    return on_measurement(vbus_voltage, Ialpha_beta, input_timestamp);
}

// SVPWM调制
Motor::Error AlphaBetaFrameController::get_output(
            // output_timestamp 表示预期输出生效时的定时器计数，pwm_timings 表示三相PWM边沿的归一化时刻
            uint32_t output_timestamp, float (&pwm_timings)[3],
            // 母线电流
            std::optional<float>* ibus) {
    std::optional<float2D> mod_alpha_beta; // 静止坐标系中的α、β轴调制量
    Motor::Error status = get_alpha_beta_output(output_timestamp, &mod_alpha_beta, ibus); // 状态
    
    // 调制量有效性检查
    if (status != Motor::ERROR_NONE) {
        return status;
    } else if (!mod_alpha_beta.has_value() || is_nan(mod_alpha_beta->first) || is_nan(mod_alpha_beta->second)) {
        return Motor::ERROR_MODULATION_IS_NAN;
    }

    // SVPWM
    auto [tA, tB, tC, success] = SVM(mod_alpha_beta->first, mod_alpha_beta->second); // tA 为A相PWM边沿时刻，tB 为B相PWM边沿时刻，tC 为C相PWM边沿时刻，success 表示操作是否成功
    if (!success) {
        return Motor::ERROR_MODULATION_MAGNITUDE;
    }

    pwm_timings[0] = tA;
    pwm_timings[1] = tB;
    pwm_timings[2] = tC;

    return Motor::ERROR_NONE;
}

// 清零电流环积分状态和历史测量
void FieldOrientedController::reset() {
    v_current_control_integral_d_ = 0.0f;
    v_current_control_integral_q_ = 0.0f;
    vbus_voltage_measured_ = std::nullopt;
    Ialpha_beta_measured_ = std::nullopt;
    power_ = 0.0f;
}

// 接收本次电流与母线电压采样
Motor::Error FieldOrientedController::on_measurement(
        // vbus_voltage 表示直流母线电压，Ialpha_beta 表示静止坐标系中的α、β轴电流
        std::optional<float> vbus_voltage, std::optional<float2D> Ialpha_beta,
        // 输入采样对应的定时器计数
        uint32_t input_timestamp) {
    // Store the measurements for later processing.
    i_timestamp_ = input_timestamp;
    vbus_voltage_measured_ = vbus_voltage;
    Ialpha_beta_measured_ = Ialpha_beta;

    return Motor::ERROR_NONE;
}

// 调制量计算
ODriveIntf::MotorIntf::Error FieldOrientedController::get_alpha_beta_output(
        // output_timestamp 表示预期输出生效时的定时器计数，mod_alpha_beta 表示静止坐标系中的α、β轴调制量
        uint32_t output_timestamp, std::optional<float2D>* mod_alpha_beta,
        // 母线电流
        std::optional<float>* ibus) {

    if (!vbus_voltage_measured_.has_value() || !Ialpha_beta_measured_.has_value()) {
        // FOC didn't receive a current measurement yet.
        return Motor::ERROR_CONTROLLER_INITIALIZING;
    } else if (abs((int32_t)(i_timestamp_ - ctrl_timestamp_)) > MAX_CONTROL_LOOP_UPDATE_TO_CURRENT_UPDATE_DELTA) {
        // Data from control loop and current measurement are too far apart.
        return Motor::ERROR_BAD_TIMING;
    }

    // TODO: improve efficiency in case PWM updates are requested at a higher
    // rate than current sensor updates. In this case we can reuse mod_d and
    // mod_q from a previous iteration.

    if (!Vdq_setpoint_.has_value()) {
        return Motor::ERROR_UNKNOWN_VOLTAGE_COMMAND;
    } else if (!phase_.has_value() || !phase_vel_.has_value()) {
        return Motor::ERROR_UNKNOWN_PHASE_ESTIMATE;
    } else if (!vbus_voltage_measured_.has_value()) {
        return Motor::ERROR_UNKNOWN_VBUS_VOLTAGE;
    }

    auto [Vd, Vq] = *Vdq_setpoint_; // Vd 为d轴电压，Vq 为q轴电压
    float phase = *phase_; // 相位
    float phase_vel = *phase_vel_; // 估算或给定的电角速度
    float vbus_voltage = *vbus_voltage_measured_; // 直流母线电压

    std::optional<float2D> Idq; // 旋转坐标系中的d、q轴电流

    // Park transform
    if (Ialpha_beta_measured_.has_value()) {
        auto [Ialpha, Ibeta] = *Ialpha_beta_measured_; // Ialpha 表示α轴电流，Ibeta 表示β轴电流
        float I_phase = phase + phase_vel * ((float)(int32_t)(i_timestamp_ - ctrl_timestamp_) / (float)TIM_1_8_CLOCK_HZ); // 电流采样时刻的电角度
        float c_I = our_arm_cos_f32(I_phase); // 采样时刻电角度的余弦
        float s_I = our_arm_sin_f32(I_phase); // 采样时刻电角度的正弦
        Idq = {
            c_I * Ialpha + s_I * Ibeta,
            c_I * Ibeta - s_I * Ialpha
        };
        Id_measured_ += I_measured_report_filter_k_ * (Idq->first - Id_measured_); // 电流测量值低通滤波
        Iq_measured_ += I_measured_report_filter_k_ * (Idq->second - Iq_measured_);
    } else {
        Id_measured_ = 0.0f;
        Iq_measured_ = 0.0f;
    }


    float mod_to_V = (2.0f / 3.0f) * vbus_voltage; // 从归一化调制量换算到电压的系数
    float V_to_mod = 1.0f / mod_to_V; // 从电压换算到归一化调制量的系数
    float mod_d; // d轴归一化调制量
    float mod_q; // q轴归一化调制量

    if (enable_current_control_) {
        // Current control mode

        if (!pi_gains_.has_value()) {
            return Motor::ERROR_UNKNOWN_GAINS;
        } else if (!Idq.has_value()) {
            return Motor::ERROR_UNKNOWN_CURRENT_MEASUREMENT;
        } else if (!Idq_setpoint_.has_value()) {
            return Motor::ERROR_UNKNOWN_CURRENT_COMMAND;
        }

        auto [p_gain, i_gain] = *pi_gains_; // p_gain 表示比例增益，i_gain 表示积分增益
        auto [Id, Iq] = *Idq; // Id 为d轴电流，Iq 为q轴电流
        auto [Id_setpoint, Iq_setpoint] = *Idq_setpoint_; // Id_setpoint 表示标识符设定值，Iq_setpoint 为q轴电流设定值

        float Ierr_d = Id_setpoint - Id; // 电流误差d
        float Ierr_q = Iq_setpoint - Iq; // 电流误差q

        // Apply PI control (V{d,q}_setpoint act as feed-forward terms in this mode)
        mod_d = V_to_mod * (Vd + v_current_control_integral_d_ + Ierr_d * p_gain); // Vd = Motor::update() 生成的前馈电压
        mod_q = V_to_mod * (Vq + v_current_control_integral_q_ + Ierr_q * p_gain);

        // Vector modulation saturation, lock integrator if saturated
        // TODO make maximum modulation configurable 调制矢量限幅 scale = Mmax/M
        float mod_scalefactor = 0.80f * sqrt3_by_2 * 1.0f / std::sqrt(mod_d * mod_d + mod_q * mod_q); // 将调制矢量限制在允许幅值内的缩放系数
        if (mod_scalefactor < 1.0f) { // 过调制
            mod_d *= mod_scalefactor; // 按相同比例缩小 d、q 轴调制量
            mod_q *= mod_scalefactor;

            // 电压饱和时，即使增加积分电压，逆变器也无法输出更高的电压，所以继续积分会导致积分累积过大
            // 主动释放原有积分量，减少退出饱和后的电流过冲
            // TODO make decayfactor configurable
            v_current_control_integral_d_ *= 0.99f; // PI 积分抗饱和
            v_current_control_integral_q_ *= 0.99f;
        } else {
            v_current_control_integral_d_ += Ierr_d * (i_gain * current_meas_period);
            v_current_control_integral_q_ += Ierr_q * (i_gain * current_meas_period);
        }

    } else {
        // Voltage control mode
        mod_d = V_to_mod * Vd;
        mod_q = V_to_mod * Vq;
    }

    // Inverse park transform
    float pwm_phase = phase + phase_vel * ((float)(int32_t)(output_timestamp - ctrl_timestamp_) / (float)TIM_1_8_CLOCK_HZ); // 预测 PWM 生效时刻的电角度
    float c_p = our_arm_cos_f32(pwm_phase); // PWM输出时刻电角度的余弦
    float s_p = our_arm_sin_f32(pwm_phase); // PWM输出时刻电角度的正弦
    float mod_alpha = c_p * mod_d - s_p * mod_q; // 调制量α
    float mod_beta = c_p * mod_q + s_p * mod_d; // 调制量β

    // Report final applied voltage in stationary frame (for sensorless estimator)
    final_v_alpha_ = mod_to_V * mod_alpha;
    final_v_beta_ = mod_to_V * mod_beta;

    *mod_alpha_beta = {mod_alpha, mod_beta};

    if (Idq.has_value()) {
        auto [Id, Iq] = *Idq; // Id 为d轴电流，Iq 为q轴电流
        *ibus = mod_d * Id + mod_q * Iq; // 直流母线电流估算
        power_ = vbus_voltage * (*ibus).value();
    }
    
    return Motor::ERROR_NONE;
}

// Motor::update()->FieldOrientedController::update()
void FieldOrientedController::update(uint32_t timestamp) {
    CRITICAL_SECTION() { // 根据数据来源锁存数据
        ctrl_timestamp_ = timestamp;
        enable_current_control_ = enable_current_control_src_;
        Idq_setpoint_ = Idq_setpoint_src_.present();
        Vdq_setpoint_ = Vdq_setpoint_src_.present();
        phase_ = phase_src_.present();
        phase_vel_ = phase_vel_src_.present();
    }
}
