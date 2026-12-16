#ifndef __ODRIVE_MAIN_H
#define __ODRIVE_MAIN_H

// Hardware configuration
#include <board.h>

#ifdef __cplusplus
#include <communication/interface_usb.h>
#include <communication/interface_i2c.h>
#include <communication/interface_uart.h>
#include <task_timer.hpp>
extern "C" {
#endif

// OS includes
#include <cmsis_os.h>

// extern const float elec_rad_per_enc;
extern uint32_t _reboot_cookie; // 重启标识

extern uint64_t serial_number; // 设备序列号
extern char serial_number_str[13]; // 串口编号字符串

#ifdef __cplusplus
}

typedef struct {
    bool fully_booted; // 完全已启动
    uint32_t uptime; // 设备启动以来的运行时间 [ms]
    uint32_t min_heap_space; // 最小堆空间 | FreeRTOS heap [Bytes]
    uint32_t max_stack_usage_axis; // 最大栈用量轴 | minimum remaining space since startup [Bytes]
    uint32_t max_stack_usage_usb; // 最大栈用量USB
    uint32_t max_stack_usage_uart; // 最大栈用量UART
    uint32_t max_stack_usage_startup; // 最大栈用量启动
    uint32_t max_stack_usage_can; // 最大栈用量CAN
    uint32_t max_stack_usage_analog; // 最大栈用量模拟量

    uint32_t stack_size_axis; // 栈大小轴
    uint32_t stack_size_usb; // 栈大小USB
    uint32_t stack_size_uart; // 栈大小UART
    uint32_t stack_size_startup; // 栈大小启动
    uint32_t stack_size_can; // 栈大小CAN
    uint32_t stack_size_analog; // 栈大小模拟量

    int32_t prio_axis; // 优先级轴
    int32_t prio_usb; // 优先级USB
    int32_t prio_uart; // 优先级UART
    int32_t prio_startup; // 优先级启动
    int32_t prio_can; // 优先级CAN
    int32_t prio_analog; // 优先级模拟量

    USBStats_t &usb = usb_stats_; // USB接口状态
    // I²C
    I2CStats_t &i2c = i2c_stats_;
} SystemStats_t;

struct PWMMapping_t {
    endpoint_ref_t endpoint = {0, 0}; // 端点
    float min = 0; // 最小
    float max = 0; // 最大
};

// @brief general user configurable board configuration
struct BoardConfig_t {
    // GPIO模式
    ODriveIntf::GpioMode gpio_modes[GPIO_COUNT] = {DEFAULT_GPIO_MODES};

    bool enable_uart_a = true; // 启用UARTa
    bool enable_uart_b = false; // 启用UARTb
    bool enable_uart_c = false; // 启用UARTc
    uint32_t uart_a_baudrate = 115200; // UARTa波特率
    uint32_t uart_b_baudrate = 115200; // UARTb波特率
    uint32_t uart_c_baudrate = 115200; // UARTc波特率
    bool enable_can_a = true; // 启用CANa
    bool enable_i2c_a = false; // 启用i2ca
    ODriveIntf::StreamProtocolType uart0_protocol = ODriveIntf::STREAM_PROTOCOL_TYPE_ASCII_AND_STDOUT; // UART0协议
    ODriveIntf::StreamProtocolType uart1_protocol = ODriveIntf::STREAM_PROTOCOL_TYPE_ASCII_AND_STDOUT; // UART1协议
    ODriveIntf::StreamProtocolType uart2_protocol = ODriveIntf::STREAM_PROTOCOL_TYPE_ASCII_AND_STDOUT; // UART2协议
    ODriveIntf::StreamProtocolType usb_cdc_protocol = ODriveIntf::STREAM_PROTOCOL_TYPE_ASCII_AND_STDOUT; // USBCDC协议
    float max_regen_current = 0.0f; // 最大回馈电流
    float brake_resistance = DEFAULT_BRAKE_RESISTANCE; // 制动电阻
    bool enable_brake_resistor = false; // 启用制动电阻器
    // 直流总线欠压跳闸电平
    float dc_bus_undervoltage_trip_level = DEFAULT_MIN_DC_VOLTAGE; //<! [V] minimum voltage below which the motor stops operating
    // 直流总线过压跳闸电平
    float dc_bus_overvoltage_trip_level =
        1.07f * HW_VERSION_VOLTAGE; //<! [V] maximum voltage above which the motor stops operating.
                                    //<! This protects against cases in which the power supply fails to dissipate
                                    //<! the brake power if the brake resistor is disabled.
                                    //<! The default is 26V for the 24V board version and 52V for the 48V board version.

    /**
     * If enabled, if the measured DC voltage exceeds `dc_bus_overvoltage_ramp_start`,
     * the ODrive will sink more power than usual into the the brake resistor
     * in an attempt to bring the voltage down again.
     *
     * The brake duty cycle is increased by the following amount:
     *  vbus_voltage == dc_bus_overvoltage_ramp_start  =>  brake_duty_cycle += 0%
     *  vbus_voltage == dc_bus_overvoltage_ramp_end  =>  brake_duty_cycle += 100%
     *
     * Remarks:
     *  - This feature is active even when all motors are disarmed.
     *  - This feature is disabled if `brake_resistance` is non-positive.
     */
    bool enable_dc_bus_overvoltage_ramp = false; // 启用直流总线过压斜坡
    // 直流总线过压斜坡启动
    float dc_bus_overvoltage_ramp_start = 1.07f * HW_VERSION_VOLTAGE; //!< See `enable_dc_bus_overvoltage_ramp`.
                                                                      //!< Do not set this lower than your usual vbus_voltage,
                                                                      //!< unless you like fried brake resistors.
    // 直流总线过压斜坡结束
    float dc_bus_overvoltage_ramp_end = 1.07f * HW_VERSION_VOLTAGE; //!< See `enable_dc_bus_overvoltage_ramp`.
                                                                    //!< Must be larger than `dc_bus_overvoltage_ramp_start`,
                                                                    //!< otherwise the ramp feature is disabled.

    float dc_max_positive_current = INFINITY; // 直流最大正向电流 | Max current [A] the power supply can source
    float dc_max_negative_current = -0.01f; // 直流最大负向电流 | Max current [A] the power supply can sink. You most likely want a non-positive value
                                            // here. Set to -INFINITY to disable.
    uint32_t error_gpio_pin = DEFAULT_ERROR_PIN; // 错误GPIO引脚
    PWMMapping_t pwm_mappings[4]; // PWM映射表
    PWMMapping_t analog_mappings[GPIO_COUNT]; // 模拟量映射表
};

struct TaskTimes {
    TaskTimer sampling; // 是否正在采样
    TaskTimer control_loop_misc; // 控制循环杂项
    TaskTimer control_loop_checks; // 控制循环检查项
    TaskTimer dc_calib_wait; // 直流校准等待
};

// Forward Declarations
class Axis;
class Motor;

// TODO: move
// this is technically not thread-safe but practically it might be
// 定义枚举标志运算符
#define DEFINE_ENUM_FLAG_OPERATORS(ENUMTYPE)                                                                                               \
    inline ENUMTYPE operator|(ENUMTYPE a, ENUMTYPE b)                                                                                      \
    {                                                                                                                                      \
        return static_cast<ENUMTYPE>(static_cast<std::underlying_type_t<ENUMTYPE>>(a) | static_cast<std::underlying_type_t<ENUMTYPE>>(b)); \
    }                                                                                                                                      \
    inline ENUMTYPE operator&(ENUMTYPE a, ENUMTYPE b)                                                                                      \
    {                                                                                                                                      \
        return static_cast<ENUMTYPE>(static_cast<std::underlying_type_t<ENUMTYPE>>(a) & static_cast<std::underlying_type_t<ENUMTYPE>>(b)); \
    }                                                                                                                                      \
    inline ENUMTYPE operator^(ENUMTYPE a, ENUMTYPE b)                                                                                      \
    {                                                                                                                                      \
        return static_cast<ENUMTYPE>(static_cast<std::underlying_type_t<ENUMTYPE>>(a) ^ static_cast<std::underlying_type_t<ENUMTYPE>>(b)); \
    }                                                                                                                                      \
    inline ENUMTYPE &operator|=(ENUMTYPE &a, ENUMTYPE b)                                                                                   \
    {                                                                                                                                      \
        return reinterpret_cast<ENUMTYPE &>(reinterpret_cast<std::underlying_type_t<ENUMTYPE> &>(a) |=                                     \
                                            static_cast<std::underlying_type_t<ENUMTYPE>>(b));                                             \
    }                                                                                                                                      \
    inline ENUMTYPE &operator&=(ENUMTYPE &a, ENUMTYPE b)                                                                                   \
    {                                                                                                                                      \
        return reinterpret_cast<ENUMTYPE &>(reinterpret_cast<std::underlying_type_t<ENUMTYPE> &>(a) &=                                     \
                                            static_cast<std::underlying_type_t<ENUMTYPE>>(b));                                             \
    }                                                                                                                                      \
    inline ENUMTYPE &operator^=(ENUMTYPE &a, ENUMTYPE b)                                                                                   \
    {                                                                                                                                      \
        return reinterpret_cast<ENUMTYPE &>(reinterpret_cast<std::underlying_type_t<ENUMTYPE> &>(a) ^=                                     \
                                            static_cast<std::underlying_type_t<ENUMTYPE>>(b));                                             \
    }                                                                                                                                      \
    inline ENUMTYPE operator~(ENUMTYPE a)                                                                                                  \
    {                                                                                                                                      \
        return static_cast<ENUMTYPE>(~static_cast<std::underlying_type_t<ENUMTYPE>>(a));                                                   \
    }

#include "autogen/interfaces.hpp"

// ODrive specific includes
#include <utils.hpp>
#include <low_level.h>
#include <encoder.hpp>
#include <sensorless_estimator.hpp>
#include <controller.hpp>
#include <current_limiter.hpp>
#include <thermistor.hpp>
#include <trapTraj.hpp>
#include <endstop.hpp>
#include <mechanical_brake.hpp>
#include <axis.hpp>
#include <oscilloscope.hpp>
#include <communication/communication.h>
#include <communication/can/odrive_can.hpp>

// Defined in autogen/version.c based on git-derived version numbers
extern "C" {
extern const unsigned char fw_version_major_; // 固件版本主版本
extern const unsigned char fw_version_minor_; // 固件版本次版本
extern const unsigned char fw_version_revision_; // 固件版本修订号
extern const unsigned char fw_version_unreleased_; // 固件版本未发布
}

// 获取本次操作使用的GPIO引脚，gpio_num 为GPIO编号
static Stm32Gpio get_gpio(size_t gpio_num)
{
    return (gpio_num < GPIO_COUNT) ? gpios[gpio_num] : GPIO_COUNT ? gpios[0] : Stm32Gpio::none;
}

// general system functions defined in main.cpp
class ODrive : public ODriveIntf
{
public:
    bool save_configuration() override; // 将当前配置写入非易失存储
    void erase_configuration() override; // 擦除已保存的配置
    void reboot() override
    {
        NVIC_SystemReset();
    } // 重启
    void enter_dfu_mode() override; // 进入DFU模式
    bool any_error(); // 任一错误
    void clear_errors() override; // 清除已记录的故障

    // 将ADC采样值换算为引脚电压，gpio 表示本次操作使用的GPIO引脚
    float get_adc_voltage(uint32_t gpio) override
    {
        return ::get_adc_voltage(get_gpio(gpio));
    }

    // 测试函数，delta 表示增量
    int32_t test_function(int32_t delta) override
    {
        static int cnt = 0; // 计数
        return cnt += delta;
    }

    void do_fast_checks(); // 母线电压等快速安全检查
    void sampling_cb(); // 采样回调
    void control_loop_cb(uint32_t timestamp); // 控制循环回调

    // 获取轴，num 表示编号
    Axis &get_axis(int num)
    {
        return axes[num];
    }

    uint32_t get_interrupt_status(int32_t irqn); // 获取中断状态，irqn 表示中断号
    uint32_t get_dma_status(uint8_t stream_num); // 获取DMA状态，stream_num 表示数据流编号
    uint32_t get_gpio_states(); // 获取GPIO各状态
    uint64_t get_drv_fault(); // 获取驱动故障
    void disarm_with_error(Error error); // 记录故障并关闭功率输出，error 表示错误

    Error error_ = ERROR_NONE; // 错误
    // 直流母线电压
    float &vbus_voltage_ = ::vbus_voltage; // TODO: make this the actual variable
    // 母线电流
    float &ibus_ = ::ibus_; // TODO: make this the actual variable
    float ibus_report_filter_k_ = 1.0f; // 母线电流报告滤波k

    const uint64_t &serial_number_ = ::serial_number; // 设备序列号

    // Hardware version is compared with OTP on startup to ensure that we're
    // running on the right board version.
    const uint8_t hw_version_major_ = HW_VERSION_MAJOR; // 硬件版本主版本
    const uint8_t hw_version_minor_ = HW_VERSION_MINOR; // 硬件版本次版本
    const uint8_t hw_version_variant_ = HW_VERSION_VOLTAGE; // 硬件版本变体

    // the corresponding macros are defined in the autogenerated version.h
    const uint8_t fw_version_major_ = ::fw_version_major_; // 固件版本主版本
    const uint8_t fw_version_minor_ = ::fw_version_minor_; // 固件版本次版本
    const uint8_t fw_version_revision_ = ::fw_version_revision_; // 固件版本修订号
    const uint8_t fw_version_unreleased_ = ::fw_version_unreleased_; // 固件版本未发布 | 0 for official releases, 1 otherwise

    // 制动电阻器已使能
    bool &brake_resistor_armed_ = ::brake_resistor_armed; // TODO: make this the actual variable
    // 制动电阻器已饱和
    bool &brake_resistor_saturated_ = ::brake_resistor_saturated; // TODO: make this the actual variable
    float &brake_resistor_current_ = ::brake_resistor_current; // 制动电阻器电流

    SystemStats_t system_stats_; // 系统统计

    // Edit these to suit your capture needs
    // 示波器
    Oscilloscope oscilloscope_{
        nullptr, // trigger_src
        0.5f, // trigger_threshold
        nullptr // data_src TODO: change data type
    };

    ODriveCAN can_; // 设备的CAN通信接口

    BoardConfig_t config_; // 配置
    uint32_t user_config_loaded_ = 0; // 固件是否已加载用户配置
    bool misconfigured_ = false; // 配置错误

    uint32_t test_property_ = 0; // 测试属性

    uint32_t last_update_timestamp_ = 0; // 上次更新时间戳
    uint32_t n_evt_sampling_ = 0; // n事件采样
    uint32_t n_evt_control_loop_ = 0; // n事件控制循环
    bool task_timers_armed_ = false; // 任务定时器已使能
    TaskTimes task_times_; // 任务次数
    const bool otp_valid_ = ((uint8_t *)FLASH_OTP_BASE)[0] != 0xff; // 一次性可编程存储有效
};

extern ODrive odrv; // ODrive设备对象 | defined in main.cpp

#endif // __cplusplus

#endif /* __ODRIVE_MAIN_H */
