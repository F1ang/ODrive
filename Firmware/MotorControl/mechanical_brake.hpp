#ifndef __MECHANICAL_BRAKE_HPP
#define __MECHANICAL_BRAKE_HPP

#include <autogen/interfaces.hpp>

class MechanicalBrake : public ODriveIntf::MechanicalBrakeIntf
{
public:
    struct Config_t {
        uint16_t gpio_num = 0; // GPIO编号
        bool is_active_low = true; // 是否生效低

        // custom setters
        MechanicalBrake *parent = nullptr; // 父对象
        // 设置GPIO编号，value 表示新值
        void set_gpio_num(uint16_t value)
        {
            gpio_num = value;
        }
    };

    // 初始化机械制动实例
    MechanicalBrake() {}

    MechanicalBrake::Config_t config_; // 配置
    Axis *axis_ = nullptr; // 轴

    void release(); // 释放
    void engage(); // 启用
};
#endif // __MECHANICAL_BRAKE_HPP