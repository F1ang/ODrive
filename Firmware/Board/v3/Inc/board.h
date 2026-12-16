/*
 * @brief Contains board specific configuration for ODrive v3.x
 */

#ifndef __BOARD_CONFIG_H
#define __BOARD_CONFIG_H

#include <stdbool.h>

// STM specific includes
#include <stm32f4xx_hal.h>
#include <gpio.h>
#include <spi.h>
#include <tim.h>
#include <can.h>
#include <i2c.h>
#include <usb_device.h>
#include <main.h>
#include "cmsis_os.h"

#include <arm_math.h>

#include <Drivers/STM32/stm32_system.h>

#if HW_VERSION_MINOR <= 3
#define SHUNT_RESISTANCE (675e-6f) // 分流电阻电阻
#else
#define SHUNT_RESISTANCE (500e-6f) // 分流电阻电阻
#endif

#define AXIS_COUNT (2) // 轴计数

// Total count of GPIOs, including encoder pins, CAN pins and a dummy GPIO0.
// ODrive v3.4 and earlier don't have GPIOs 6, 7 and 8 but to keep the numbering
// consistent we just leave a gap in the counting scheme.
#define GPIO_COUNT (17) // GPIO计数

#define CAN_FREQ (2000000UL) // CAN频率

#if HW_VERSION_MINOR >= 5 && HW_VERSION_VOLTAGE >= 48
#define DEFAULT_BRAKE_RESISTANCE (2.0f) // [ohm]  // 默认制动电阻
#else
#define DEFAULT_BRAKE_RESISTANCE (0.47f) // [ohm]  // 默认制动电阻
#endif

#define DEFAULT_ERROR_PIN 0 // 默认错误引脚
#define DEFAULT_MIN_DC_VOLTAGE 8.0f // 默认最小直流电压

// 默认GPIO模式
#define DEFAULT_GPIO_MODES                                                                                                              \
    ODriveIntf::GPIO_MODE_DIGITAL, ODriveIntf::GPIO_MODE_UART_A, ODriveIntf::GPIO_MODE_UART_A, ODriveIntf::GPIO_MODE_ANALOG_IN,         \
        ODriveIntf::GPIO_MODE_ANALOG_IN, ODriveIntf::GPIO_MODE_ANALOG_IN, ODriveIntf::GPIO_MODE_DIGITAL, ODriveIntf::GPIO_MODE_DIGITAL, \
        ODriveIntf::GPIO_MODE_DIGITAL, ODriveIntf::GPIO_MODE_ENC0, ODriveIntf::GPIO_MODE_ENC0, ODriveIntf::GPIO_MODE_DIGITAL_PULL_DOWN, \
        ODriveIntf::GPIO_MODE_ENC1, ODriveIntf::GPIO_MODE_ENC1, ODriveIntf::GPIO_MODE_DIGITAL_PULL_DOWN, ODriveIntf::GPIO_MODE_CAN_A,   \
        ODriveIntf::GPIO_MODE_CAN_A,

#define TIM_TIME_BASE TIM14 // 定时器时间基准

// Run control loop at the same frequency as the current measurements.
#define CONTROL_TIMER_PERIOD_TICKS (2 * TIM_1_8_PERIOD_CLOCKS * (TIM_1_8_RCR + 1)) // 控制定时器周期节拍数

#define TIM1_INIT_COUNT (TIM_1_8_PERIOD_CLOCKS / 2 - 1 * 128) // TODO: explain why this offset  // 定时器1初始化计数

// The delta from the control loop timestamp to the current sense timestamp is
// exactly 0 for M0 and TIM1_INIT_COUNT for M1.
#define MAX_CONTROL_LOOP_UPDATE_TO_CURRENT_UPDATE_DELTA (TIM_1_8_PERIOD_CLOCKS / 2 + 1 * 128) // 最大控制循环更新到电流更新增量

#ifdef __cplusplus
#include <Drivers/DRV8301/drv8301.hpp>
#include <Drivers/STM32/stm32_gpio.hpp>
#include <Drivers/STM32/stm32_spi_arbiter.hpp>
#include <MotorControl/pwm_input.hpp>
#include <MotorControl/thermistor.hpp>

using TGateDriver = Drv8301;
using TOpAmp = Drv8301;

#include <MotorControl/motor.hpp>
#include <MotorControl/encoder.hpp>

extern std::array<Axis, AXIS_COUNT> axes; // 各轴
extern Motor motors[AXIS_COUNT]; // 电机
extern OnboardThermistorCurrentLimiter fet_thermistors[AXIS_COUNT]; // MOS管热敏电阻
extern Encoder encoders[AXIS_COUNT]; // 编码器
extern Stm32Gpio gpios[GPIO_COUNT]; // GPIO列表

struct GpioFunction {
    int mode = 0;
    uint8_t alternate_function = 0xff;
}; // mode 表示模式，alternate_function 表示复用函数
extern std::array<GpioFunction, 3> alternate_functions[GPIO_COUNT]; // 复用函数列表

extern USBD_HandleTypeDef &usb_dev_handle; // USB设备句柄

extern Stm32SpiArbiter &ext_spi_arbiter; // 外部SPI仲裁器

extern UART_HandleTypeDef *uart_a; // 映射到逻辑串口A的外设句柄
extern UART_HandleTypeDef *uart_b; // 映射到逻辑串口B的外设句柄
extern UART_HandleTypeDef *uart_c; // 映射到逻辑串口C的外设句柄

extern PwmInput pwm0_input; // PWM0输入
#endif

// Period in [s]
#define CURRENT_MEAS_PERIOD ((float)2 * TIM_1_8_PERIOD_CLOCKS * (TIM_1_8_RCR + 1) / (float)TIM_1_8_CLOCK_HZ) // 电流测量周期
static const float current_meas_period = CURRENT_MEAS_PERIOD; // 相邻两次电流采样的时间间隔

// Frequency in [Hz]
#define CURRENT_MEAS_HZ ((float)(TIM_1_8_CLOCK_HZ) / (float)(2 * TIM_1_8_PERIOD_CLOCKS * (TIM_1_8_RCR + 1))) // 电流测量Hz
static const int current_meas_hz = CURRENT_MEAS_HZ; // 电流采样频率

#if HW_VERSION_VOLTAGE >= 48
#define VBUS_S_DIVIDER_RATIO 19.0f // 母线S分频系数比例
#elif HW_VERSION_VOLTAGE == 24
#define VBUS_S_DIVIDER_RATIO 11.0f // 母线S分频系数比例
#else
#error "unknown board voltage"
#endif

// Linear range of the DRV8301 opamp output: 0.3V...5.7V. We set the upper limit
// to 3.0V so that it's symmetric around the center point of 1.65V.
#define CURRENT_SENSE_MIN_VOLT 0.3f // 电流检测最小电压
#define CURRENT_SENSE_MAX_VOLT 3.0f // 电流检测最大电压

// This board has no board-specific user configurations
// 电路板读取配置
static inline bool board_read_config()
{
    return true;
}
// 电路板写入配置
static inline bool board_write_config()
{
    return true;
}
// 电路板清除配置
static inline void board_clear_config() {}
// 电路板应用配置
static inline bool board_apply_config()
{
    return true;
}

void system_init(); // 系统初始化
bool board_init(); // 电路板初始化
void start_timers(); // 启动定时器

#endif // __BOARD_CONFIG_H
