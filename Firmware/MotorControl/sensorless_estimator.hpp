#ifndef __SENSORLESS_ESTIMATOR_HPP
#define __SENSORLESS_ESTIMATOR_HPP

#include "component.hpp"

class SensorlessEstimator : public ODriveIntf::SensorlessEstimatorIntf {
public:
    struct Config_t {
        float observer_gain = 1000.0f; // 观测器增益 [rad/s]
        float pll_bandwidth = 1000.0f; // 锁相环带宽 [rad/s]
        float pm_flux_linkage = 1.58e-3f; // 模数范围磁链磁链 [V / (rad/s)]  { 5.51328895422 / (<pole pairs> * <rpm/v>) }
    };

    void reset(); // 清零磁链观测器和锁相环状态
    bool update(); // 由电压、电流及电机参数估计转子相位和速度

    Axis* axis_ = nullptr; // 轴 | set by Axis constructor
    Config_t config_; // 配置

    // TODO: expose on protocol
    Error error_ = ERROR_NONE; // 错误
    float pll_pos_ = 0.0f; // 锁相环位置 [rad]
    float flux_state_[2] = {0.0f, 0.0f}; // 磁链状态 [Vs]
    float V_alpha_beta_memory_[2] = {0.0f, 0.0f}; // Vαβ内存 [V]

    OutputPort<float> phase_ = 0.0f; // 相位 [rad]
    OutputPort<float> phase_vel_ = 0.0f; // 估算或给定的电角速度 [rad/s]
    OutputPort<float> vel_estimate_ = 0.0f; // 估算速度 [turns/s]
};

#endif /* __SENSORLESS_ESTIMATOR_HPP */
