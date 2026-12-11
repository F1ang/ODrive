
#include "open_loop_controller.hpp"
#include <board.h>

// 开环拖动(相位、目标Ud,Id值、电角速度)
// 主动旋转定子磁场来拖动转子，而不是根据真实转子位置控制转矩
void OpenLoopController::update(uint32_t timestamp) {
    auto [prev_Id, prev_Iq] = Idq_setpoint_.previous().value_or(float2D{0.0f, 0.0f}); // last value
    auto [prev_Vd, prev_Vq] = Vdq_setpoint_.previous().value_or(float2D{0.0f, 0.0f});
    float phase = phase_.previous().value_or(initial_phase_); // 相位
    float phase_vel = phase_vel_.previous().value_or(0.0f); // 估算或给定的电角速度

    (void)prev_Iq;
    (void)prev_Vq;

    float dt = (float)(timestamp - timestamp_) / (float)TIM_1_8_CLOCK_HZ; // 时间步长
    
    Idq_setpoint_ = { // Id 斜坡变化
        std::clamp(target_current_, prev_Id - max_current_ramp_ * dt, prev_Id + max_current_ramp_ * dt),
        0.0f
    };
    Vdq_setpoint_ = { // Ud 斜坡变化
        std::clamp(target_voltage_, prev_Vd - max_voltage_ramp_ * dt, prev_Vd + max_voltage_ramp_ * dt),
        0.0f
    };
    
    // 电角速度斜坡
    phase_vel = std::clamp(target_vel_, phase_vel - max_phase_vel_ramp_ * dt, phase_vel + max_phase_vel_ramp_ * dt);
    phase_vel_ = phase_vel;
    phase_ = wrap_pm_pi(phase + phase_vel * dt);
    total_distance_ = total_distance_.previous().value_or(0.0f) + phase_vel * dt; // 累计电角度
    timestamp_ = timestamp;
}
