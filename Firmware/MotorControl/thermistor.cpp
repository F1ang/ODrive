#include "odrive_main.h"

#include "low_level.h"

// 热敏电阻电流限制器，adc_channel 为ADC通道
ThermistorCurrentLimiter::ThermistorCurrentLimiter(uint16_t adc_channel,
                                                   // 系数
                                                   const float* const coefficients,
                                                   // 编号系数
                                                   size_t num_coeffs,
                                                   // 温度限值下限
                                                   const float& temp_limit_lower,
                                                   // 温度限值上限
                                                   const float& temp_limit_upper,
                                                   // 已启用
                                                   const bool& enabled) :
    adc_channel_(adc_channel),
    coefficients_(coefficients),
    num_coeffs_(num_coeffs),
    temperature_(NAN),
    temp_limit_lower_(temp_limit_lower),
    temp_limit_upper_(temp_limit_upper),
    enabled_(enabled)
{
}

// 将温度输入换算成当前温度估计
void ThermistorCurrentLimiter::update() {
    const float normalized_voltage = get_adc_relative_voltage_ch(adc_channel_); // 归一化电压
    float raw_temperature_ = horner_poly_eval(normalized_voltage, coefficients_, num_coeffs_); // 原始温度

    constexpr float tau = 0.1f; // 温度滤波器的时间常数 [sec]
    float k = current_meas_period / tau; // 离散低通滤波系数
    float val = raw_temperature_; // 当前滤波级的输入温度

    // 低通滤波器数值
    for (float& lpf_val : lpf_vals_) {
        lpf_val += k * (val - lpf_val);
        val = lpf_val;
    }
    
    if (is_nan(val)) {
        lpf_vals_.fill(0.0f);
    }
    temperature_ = lpf_vals_.back();
}

// 检查运行条件并记录故障
bool ThermistorCurrentLimiter::do_checks() {
    if (enabled_ && temperature_ >= temp_limit_upper_ + 5) {
        return false;
    }
    return true;
}

// 返回当前允许的电流上限，base_current_lim 表示基准电流限值
float ThermistorCurrentLimiter::get_current_limit(float base_current_lim) const {
    if (!enabled_) {
        return base_current_lim;
    }

    const float temp_margin = temp_limit_upper_ - temperature_; // 温度裕量
    const float derating_range = temp_limit_upper_ - temp_limit_lower_; // 降额范围
    float thermal_current_lim = base_current_lim * (temp_margin / derating_range); // 热电流限值
    if (thermal_current_lim < 0.0f || is_nan(thermal_current_lim)) {
        thermal_current_lim = 0.0f;
    }

    return std::min(thermal_current_lim, base_current_lim);
}

// 板载热敏电阻电流限制器，adc_channel 为ADC通道，coefficients 表示系数，num_coeffs 表示编号系数
OnboardThermistorCurrentLimiter::OnboardThermistorCurrentLimiter(uint16_t adc_channel, const float* const coefficients, size_t num_coeffs) :
    ThermistorCurrentLimiter(adc_channel,
                             coefficients,
                             num_coeffs,
                             config_.temp_limit_lower,
                             config_.temp_limit_upper,
                             config_.enabled)
{
}

// 板外热敏电阻电流限制器
OffboardThermistorCurrentLimiter::OffboardThermistorCurrentLimiter() :
    ThermistorCurrentLimiter(UINT16_MAX,
                             &config_.thermistor_poly_coeffs[0],
                             num_coeffs_,
                             config_.temp_limit_lower,
                             config_.temp_limit_upper,
                             config_.enabled)
{
    decode_pin();
}

// 应用当前模块的配置
bool OffboardThermistorCurrentLimiter::apply_config() {
    config_.parent = this;
    decode_pin();
    return true;
}

// 解码引脚
void OffboardThermistorCurrentLimiter::decode_pin() {
    adc_channel_ = channel_from_gpio(get_gpio(config_.gpio_pin));
}
