#ifndef __ACIM_ESTIMATOR_HPP
#define __ACIM_ESTIMATOR_HPP

#include <component.hpp>
#include <cmath>
#include <autogen/interfaces.hpp>

class AcimEstimator : public ComponentBase {
public:
    struct Config_t {
        float slip_velocity = 14.706f; // 转差速度 [rad/s electrical] = 1/rotor_tau
    };

    void update(uint32_t timestamp) final; // 根据转子相位和dq轴电流估算定子相位及转差

    // Config
    Config_t config_; // 配置

    // Inputs
    InputPort<float> rotor_phase_src_; // 转子相位的信号来源
    InputPort<float> rotor_phase_vel_src_; // 转子相位速度的信号来源
    InputPort<float2D> idq_src_; // dq轴电流的信号来源

    // State variables
    bool active_ = false; // 生效
    uint32_t last_timestamp_ = 0; // 上次时间戳
    float rotor_flux_ = 0.0f; // 转子磁链 [A]
    float phase_offset_ = 0.0f; // 定子与转子电角度的偏移 [A]

    // Outputs
    OutputPort<float> slip_vel_ = 0.0f; // 转差速度 [rad/s electrical]
    OutputPort<float> stator_phase_vel_ = 0.0f; // 定子相位速度 [rad/s] rotor flux angular velocity estimate
    OutputPort<float> stator_phase_ = 0.0f; // 定子相位 [rad] rotor flux phase angle estimate
};

#endif // __ACIM_ESTIMATOR_HPP