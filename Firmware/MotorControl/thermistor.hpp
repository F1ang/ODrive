#ifndef __THERMISTOR_HPP
#define __THERMISTOR_HPP

class Motor; // declared in motor.hpp

#include "current_limiter.hpp"
#include <autogen/interfaces.hpp>

class ThermistorCurrentLimiter : public CurrentLimiter, public ODriveIntf::ThermistorCurrentLimiterIntf
{
public:
    virtual ~ThermistorCurrentLimiter() = default; // 释放热敏电阻电流限制器实例持有的资源

    // 初始化热敏电阻电流限制器实例，adc_channel 为ADC通道
    ThermistorCurrentLimiter(uint16_t adc_channel,
                             // 系数
                             const float *const coefficients,
                             // 编号系数
                             size_t num_coeffs,
                             // 温度限值下限
                             const float &temp_limit_lower,
                             // 温度限值上限
                             const float &temp_limit_upper,
                             // 已启用
                             const bool &enabled);

    void update(); // 将温度输入换算成当前温度估计
    bool do_checks(); // 检查运行条件并记录故障
    float get_current_limit(float base_current_lim) const override; // 返回当前允许的电流上限，base_current_lim 表示基准电流限值

    uint16_t adc_channel_; // ADC通道
    const float *const coefficients_; // 系数
    const size_t num_coeffs_; // 编号系数
    float temperature_ = NAN; // 温度 [°C] NaN while the ODrive is initializing.
    const float &temp_limit_lower_; // 温度限值下限
    const float &temp_limit_upper_; // 温度限值上限
    const bool &enabled_; // 已启用
    Motor *motor_ = nullptr; // 电机 | set by Motor::apply_config()
    std::array<float, 2> lpf_vals_ = {0.0f}; // 低通滤波器值列表
};

class OnboardThermistorCurrentLimiter : public ThermistorCurrentLimiter, public ODriveIntf::OnboardThermistorCurrentLimiterIntf
{
public:
    struct Config_t {
        float temp_limit_lower = 100; // 温度限值下限
        float temp_limit_upper = 120; // 温度限值上限
        bool enabled = true; // 已启用
    };

    virtual ~OnboardThermistorCurrentLimiter() = default; // 释放板载热敏电阻电流限制器实例持有的资源
    // 初始化板载热敏电阻电流限制器实例，adc_channel 为ADC通道，coefficients 表示系数
    // num_coeffs 表示编号系数
    OnboardThermistorCurrentLimiter(uint16_t adc_channel, const float *const coefficients, size_t num_coeffs);

    Config_t config_; // 配置
};

class OffboardThermistorCurrentLimiter : public ThermistorCurrentLimiter, public ODriveIntf::OffboardThermistorCurrentLimiterIntf
{
public:
    static const size_t num_coeffs_ = 4; // 编号系数

    struct Config_t {
        float thermistor_poly_coeffs[num_coeffs_]; // 热敏电阻多项式系数

#if HW_VERSION_MAJOR == 3
        uint16_t gpio_pin = 4; // GPIO引脚
#elif HW_VERSION_MAJOR == 4
        uint16_t gpio_pin = 2; // GPIO引脚
#endif
        float temp_limit_lower = 100; // 温度限值下限
        float temp_limit_upper = 120; // 温度限值上限
        bool enabled = false; // 已启用

        // custom setters
        OffboardThermistorCurrentLimiter *parent; // 父对象
        // 设置GPIO引脚，value 表示新值
        void set_gpio_pin(uint16_t value)
        {
            gpio_pin = value;
            parent->decode_pin();
        }
    };

    virtual ~OffboardThermistorCurrentLimiter() = default; // 释放板外热敏电阻电流限制器实例持有的资源
    OffboardThermistorCurrentLimiter(); // 初始化板外热敏电阻电流限制器实例

    Config_t config_; // 配置

    bool apply_config(); // 应用当前模块的配置

private:
    void decode_pin(); // 解码引脚
};

#endif // __THERMISTOR_HPP
