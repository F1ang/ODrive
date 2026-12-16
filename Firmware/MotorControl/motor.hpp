#ifndef __MOTOR_HPP
#define __MOTOR_HPP

class Axis; // declared in axis.hpp
class Motor;

#include <board.h>
#include <autogen/interfaces.hpp>
#include "foc.hpp"

class Motor : public ODriveIntf::MotorIntf
{
public:
    // NOTE: for gimbal motors, all units of Nm are instead V.
    // example: vel_gain is [V/(turn/s)] instead of [Nm/(turn/s)]
    // example: current_lim and calibration_current will instead determine the maximum voltage applied to the motor.
    struct Config_t {
        bool pre_calibrated = false; // 预先已校准 | can be set to true to indicate that all values here are valid
        int32_t pole_pairs = 7; // 电机极对数
        float calibration_current = 10.0f; // 校准电流 [A]
        float resistance_calib_max_voltage = 2.0f; // 电阻校准最大电压 [V] - You may need to increase this if this voltage isn't sufficient to drive
                                                   // calibration_current through the motor.
        float phase_inductance = 0.0f; // 电机相电感 | to be set by measure_phase_inductance
        float phase_resistance = 0.0f; // 电机相电阻 | to be set by measure_phase_resistance
        float torque_constant = 0.04f; // 电机转矩常数 [Nm/A] for PM motors, [Nm/A^2] for induction motors. Equal to 8.27/Kv of the motor
        MotorType motor_type = MOTOR_TYPE_HIGH_CURRENT; // 电机类型
        // Read out max_allowed_current to see max supported value for current_lim.
        // float current_lim = 70.0f; //[A]
        float current_lim = 10.0f; // 电流限值 [A]
        float current_lim_margin = 8.0f; // 电流限值裕量 | Maximum violation of current_lim
        float torque_lim = std::numeric_limits<float>::infinity(); // 转矩限值 [Nm].
        // Value used to compute shunt amplifier gains
        float requested_current_range = 60.0f; // 请求的电流范围 [A]
        float current_control_bandwidth = 1000.0f; // 电流控制带宽 [rad/s]
        float inverter_temp_limit_lower = 100; // 逆变器温度限值下限
        float inverter_temp_limit_upper = 120; // 逆变器温度限值上限

        float acim_gain_min_flux = 10; // 感应电机增益最小磁链 [A]
        float acim_autoflux_min_Id = 10; // 感应电机自动磁链最小标识符 [A]
        bool acim_autoflux_enable = false; // 感应电机自动磁链启用
        float acim_autoflux_attack_gain = 10.0f; // 感应电机自动磁链attack增益
        float acim_autoflux_decay_gain = 1.0f; // 感应电机自动磁链衰减增益

        bool R_wL_FF_enable = false; // RwL前馈启用 | Enable feedforwards for R*I and w*L*I terms
        bool bEMF_FF_enable = false; // b电动势前馈启用 | Enable feedforward for bEMF

        float I_bus_hard_min = -INFINITY; // I总线硬件最小
        float I_bus_hard_max = INFINITY; // I总线硬件最大
        float I_leak_max = 0.1f; // I泄漏最大

        float dc_calib_tau = 0.2f; // 直流校准时间常数

        // custom property setters
        Motor *parent = nullptr; // 父对象
        // 设置预先已校准，value 表示新值
        void set_pre_calibrated(bool value)
        {
            pre_calibrated = value;
            parent->is_calibrated_ = parent->is_calibrated_ || parent->config_.pre_calibrated;
        }
        // 设置电机相电感，value 表示新值
        void set_phase_inductance(float value)
        {
            phase_inductance = value;
            parent->update_current_controller_gains();
        }
        // 设置电机相电阻，value 表示新值
        void set_phase_resistance(float value)
        {
            phase_resistance = value;
            parent->update_current_controller_gains();
        }
        // 设置电流控制带宽，value 表示新值
        void set_current_control_bandwidth(float value)
        {
            current_control_bandwidth = value;
            parent->update_current_controller_gains();
        }
    };

    // 初始化电机实例，timer 表示定时器
    Motor(TIM_HandleTypeDef *timer,
          // 电流传感器掩码
          uint8_t current_sensor_mask,
          // 分流电阻电导
          float shunt_conductance,
          // 栅极驱动
          TGateDriver &gate_driver,
          // 运放
          TOpAmp &opamp,
          // MOS管热敏电阻
          OnboardThermistorCurrentLimiter &fet_thermistor,
          // 电机热敏电阻
          OffboardThermistorCurrentLimiter &motor_thermistor);

    bool arm(PhaseControlLaw<3> *control_law); // 使能，control_law 表示控制律
    void apply_pwm_timings(uint16_t timings[3], bool tentative); // 将三相PWM定时值应用到定时器，timings 表示定时值，tentative 表示暂定
    bool disarm(bool *was_armed = nullptr); // 禁用输出，was_armed 为was已使能
    bool apply_config(); // 应用当前模块的配置
    bool setup(); // 初始化电机

    void update_current_controller_gains(); // 更新电流控制器增益
    void disarm_with_error(Error error); // 记录故障并关闭功率输出，error 表示错误
    bool do_checks(uint32_t timestamp); // 检查运行条件并记录故障，
    float effective_current_lim(); // 计算考虑硬件和温度约束后的电流限值
    float max_available_torque(); // 最大可用转矩
    std::optional<float> phase_current_from_adcval(uint32_t ADCValue); // 相位电流从ADC读数，ADCValue 为ADC值
    bool measure_phase_resistance(float test_current, float max_voltage); // 测量相位电阻，test_current 表示测试电流，max_voltage 表示最大电压
    bool measure_phase_inductance(float test_voltage); // 测量相位电感，test_voltage 表示测试电压
    bool run_calibration(); // 运行校准
    void update(uint32_t timestamp); // 更新电机状态，

    // These functions are called as appropriate from the board.cpp file.
    void current_meas_cb(uint32_t timestamp, std::optional<Iph_ABC_t> current); // 电流测量回调
    void dc_calib_cb(uint32_t timestamp, std::optional<Iph_ABC_t> current); // 直流校准回调
    void pwm_update_cb(uint32_t output_timestamp); // PWM更新回调，output_timestamp 表示预期输出生效时的定时器计数

    // hardware config
    TIM_HandleTypeDef *const timer_; // 定时器
    const uint8_t current_sensor_mask_; // 电流传感器掩码
    const float shunt_conductance_; // 分流电阻电导
    TGateDriver &gate_driver_; // 栅极驱动
    TOpAmp &opamp_; // 运放
    OnboardThermistorCurrentLimiter &fet_thermistor_; // MOS管热敏电阻
    OffboardThermistorCurrentLimiter &motor_thermistor_; // 电机热敏电阻

    Config_t config_; // 配置
    Axis *axis_ = nullptr; // 轴 | set by Axis constructor

    // private:

    uint32_t n_evt_current_measurement_ = 0; // n事件电流测量值
    uint32_t n_evt_pwm_update_ = 0; // n事件PWM更新

    // variables exposed on protocol
    Error error_ = ERROR_NONE; // 错误
    float last_error_time_ = 0.0f; // 上次错误时间
    // Do not write to this variable directly!
    // It is for exclusive use by the safety_critical_... functions.
    bool is_armed_ = false; // 功率输出是否已使能
    uint8_t armed_state_ = 0; // 已使能状态
    bool is_calibrated_ = false; // 是否已校准 | Set in apply_config()
    std::optional<Iph_ABC_t> current_meas_; // 电流测量
    Iph_ABC_t DC_calib_ = {0.0f, 0.0f, 0.0f}; // 直流校准
    float dc_calib_running_since_ = 0.0f; // 直流校准运行中自 | current sensor calibration needs some time to settle
    float I_bus_ = 0.0f; // I总线 | this motors contribution to the bus current
    float phase_current_rev_gain_ = 0.0f; // 相位电流反向增益 | Reverse gain for ADC to Amps (to be set by DRV8301_setup)
    FieldOrientedController current_control_; // 电流环
    float effective_current_lim_ = 10.0f; // 计算考虑硬件和温度约束后的电流限值 [A]
    float max_allowed_current_ = 0.0f; // 硬件限流
    float max_dc_calib_ = 0.0f; // 最大直流校准 [A] set in setup()

    InputPort<float> torque_setpoint_src_; // 转矩设定值的信号来源 | Usually points to the Controller object's output
    InputPort<float> phase_vel_src_; // 估算或给定的电角速度的信号来源 | Usually points to the Encoder object's output

    float direction_ = 0.0f; // 方向 | if -1 then positive torque is converted to negative Iq
    OutputPort<float2D> Vdq_setpoint_ = {{0.0f, 0.0f}}; // d、q轴电压设定值 | fed to the FOC
    OutputPort<float2D> Idq_setpoint_ = {{0.0f, 0.0f}}; // d、q轴电流设定值 | fed to the FOC

    PhaseControlLaw<3> *control_law_; // 控制律
};

#endif // __MOTOR_HPP
