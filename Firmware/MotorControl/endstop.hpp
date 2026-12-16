#ifndef __ENDSTOP_HPP
#define __ENDSTOP_HPP

#include "timer.hpp"
class Endstop
{
public:
    struct Config_t {
        float offset = 0; // 偏移
        uint32_t debounce_ms = 50; // 消抖毫秒
        uint16_t gpio_num = 0; // GPIO编号
        bool enabled = false; // 已启用
        bool is_active_high = false; // 是否生效高

        // custom setters
        Endstop *parent = nullptr; // 父对象
        // 设置GPIO编号，value 表示新值
        void set_gpio_num(uint16_t value)
        {
            gpio_num = value;
            parent->apply_config();
        }
        // 设置已启用，value 表示新值
        void set_enabled(uint32_t value)
        {
            enabled = value;
            parent->apply_config();
        }
        // 设置消抖毫秒，value 表示新值
        void set_debounce_ms(uint32_t value)
        {
            debounce_ms = value;
            parent->apply_config();
        }
    };

    Endstop::Config_t config_; // 配置
    Axis *axis_ = nullptr; // 轴

    bool apply_config(); // 应用当前模块的配置

    void update(); // 采样并消抖限位输入，更新触发状态

    // 获取状态
    constexpr bool get_state()
    {
        return endstop_state_;
    }

    // 限位上升沿
    constexpr bool rose()
    {
        return (endstop_state_ != last_state_) && endstop_state_;
    }

    // 限位下降沿
    constexpr bool fell()
    {
        return (endstop_state_ != last_state_) && !endstop_state_;
    }

    bool endstop_state_ = false; // 限位开关状态

private:
    bool last_state_ = false; // 上次状态
    bool pin_state_ = false; // 引脚状态
    float pos_when_pressed_ = 0.0f; // 位置when已触发
    Timer<float> debounceTimer_; // 消抖定时器
};
#endif