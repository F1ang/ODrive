#include <odrive_main.h>

// 吸合机械抱闸
void MechanicalBrake::engage()
{
    if (odrv.config_.gpio_modes[config_.gpio_num] == ODriveIntf::GPIO_MODE_MECH_BRAKE) {
        get_gpio(config_.gpio_num).write(config_.is_active_low ? 0 : 1);
    }
}

// 释放机械抱闸
void MechanicalBrake::release()
{
    if (odrv.config_.gpio_modes[config_.gpio_num] == ODriveIntf::GPIO_MODE_MECH_BRAKE) {
        get_gpio(config_.gpio_num).write(config_.is_active_low ? 1 : 0);
    }
}
