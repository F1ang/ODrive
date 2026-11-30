#ifndef __OPEN_LOOP_CONTROLLER_HPP
#define __OPEN_LOOP_CONTROLLER_HPP

#include "component.hpp"
#include <cmath>
#include <autogen/interfaces.hpp>

class OpenLoopController : public ComponentBase {
public:
    void update(uint32_t timestamp) final; // 根据输入模式和反馈计算输出转矩

    // Config
    float max_current_ramp_ = INFINITY; // 最大电流斜坡 [A/s]
    float max_voltage_ramp_ = INFINITY; // 最大电压斜坡 [V/s]
    float max_phase_vel_ramp_ = INFINITY; // 最大相位速度斜坡 [rad/s^2]

    // Inputs
    float target_vel_ = 0.0f; // 目标速度
    float target_current_ = 0.0f; // 目标电流
    float target_voltage_ = 0.0f; // 目标电压
    float initial_phase_ = 0.0f; // 初始相位

    // State/Outputs
    uint32_t timestamp_ = 0; // 时间戳
    OutputPort<float2D> Idq_setpoint_ = {{0.0f, 0.0f}}; // d、q轴电流设定值
    OutputPort<float2D> Vdq_setpoint_ = {{0.0f, 0.0f}}; // d、q轴电压设定值
    OutputPort<float> phase_ = 0.0f; // 相位
    OutputPort<float> phase_vel_ = 0.0f; // 估算或给定的电角速度
    OutputPort<float> total_distance_ = 0.0f; // 总量距离
};

#endif // __OPEN_LOOP_CONTROLLER_HPP