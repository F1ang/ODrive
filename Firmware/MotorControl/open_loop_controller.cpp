
#include "open_loop_controller.hpp"
#include <board.h>

// 根据输入模式和反馈计算输出转矩
// 主动旋转定子磁场来拖动转子，而不是根据真实转子位置控制转矩
void OpenLoopController::update(uint32_t timestamp) {
    auto [prev_Id, prev_Iq] = Idq_setpoint_.previous().value_or(float2D{0.0f, 0.0f}); // prev_Id 表示上次标识符，prev_Iq 表示上次q轴电流
    auto [prev_Vd, prev_Vq] = Vdq_setpoint_.previous().value_or(float2D{0.0f, 0.0f}); // prev_Vd 表示上次d轴电压，prev_Vq 表示上次q轴电压
    float phase = phase_.previous().value_or(initial_phase_); // 相位
    float phase_vel = phase_vel_.previous().value_or(0.0f); // 估算或给定的电角速度

    (void)prev_Iq; // unused
    (void)prev_Vq; // unused

    float dt = (float)(timestamp - timestamp_) / (float)TIM_1_8_CLOCK_HZ; // 时间步长
    
    Idq_setpoint_ = {
        std::clamp(target_current_, prev_Id - max_current_ramp_ * dt, prev_Id + max_current_ramp_ * dt),
        0.0f
    };
    Vdq_setpoint_ = {
        std::clamp(target_voltage_, prev_Vd - max_voltage_ramp_ * dt, prev_Vd + max_voltage_ramp_ * dt),
        0.0f
    };
    
    // 电角速度斜坡
    phase_vel = std::clamp(target_vel_, phase_vel - max_phase_vel_ramp_ * dt, phase_vel + max_phase_vel_ramp_ * dt);
    phase_vel_ = phase_vel;
    phase_ = wrap_pm_pi(phase + phase_vel * dt);
    total_distance_ = total_distance_.previous().value_or(0.0f) + phase_vel * dt; // 累计旋转距离
    timestamp_ = timestamp;
}
