#ifndef __AXIS_HPP
#define __AXIS_HPP

class Axis;

#include "encoder.hpp"
#include "acim_estimator.hpp"
#include "sensorless_estimator.hpp"
#include "controller.hpp"
#include "open_loop_controller.hpp"
#include "trapTraj.hpp"
#include "endstop.hpp"
#include "mechanical_brake.hpp"
#include "low_level.h"
#include "utils.hpp"
#include "task_timer.hpp"

#include <array>

class Axis : public ODriveIntf::AxisIntf
{
public:
    struct LockinConfig_t {
        float current = 10.0f; // 电流 [A]
        float ramp_time = 0.4f; // 斜坡时间 [s]
        float ramp_distance = 1 * M_PI; // 斜坡距离 [rad]
        float accel = 20.0f; // 加速度 [rad/s^2]
        float vel = 40.0f; // 速度 [rad/s]
        float finish_distance = 100.0f; // 完成距离 [rad]
        bool finish_on_vel = false; // 完成处理速度
        bool finish_on_distance = false; // 完成处理距离
        bool finish_on_enc_idx = false; // 完成处理编码器索引
    };

    struct TaskTimes {
        TaskTimer thermistor_update; // 热敏电阻更新
        TaskTimer encoder_update; // 编码器更新
        TaskTimer sensorless_estimator_update; // 无传感器估算器更新
        TaskTimer endstop_update; // 限位开关更新
        TaskTimer can_heartbeat; // CAN心跳
        TaskTimer controller_update; // 控制器更新
        TaskTimer open_loop_controller_update; // 打开循环控制器更新
        TaskTimer acim_estimator_update; // 感应电机估算器更新
        TaskTimer motor_update; // 电机更新
        TaskTimer current_controller_update; // 电流控制器更新
        TaskTimer dc_calib; // 直流校准
        TaskTimer current_sense; // 电流检测
        TaskTimer pwm_update; // PWM更新
    };

    static LockinConfig_t default_calibration(); // 默认校准
    static LockinConfig_t default_sensorless(); // 默认无传感器
    static LockinConfig_t default_lockin(); // 默认开环锁定

    struct CANConfig_t {
        uint32_t node_id = 0; // CAN节点编号
        bool is_extended = false; // 是否扩展
        uint32_t heartbeat_rate_ms = 100; // 心跳速率毫秒
        uint32_t encoder_rate_ms = 10; // 编码器速率毫秒
        uint32_t motor_error_rate_ms = 0; // 电机错误速率毫秒
        uint32_t encoder_error_rate_ms = 0; // 编码器错误速率毫秒
        uint32_t controller_error_rate_ms = 0; // 控制器错误速率毫秒
        uint32_t sensorless_error_rate_ms = 0; // 无传感器错误速率毫秒
        uint32_t encoder_count_rate_ms = 0; // 编码器计数速率毫秒
        uint32_t iq_rate_ms = 0; // q轴电流速率毫秒
        uint32_t sensorless_rate_ms = 0; // 无传感器速率毫秒
        uint32_t bus_vi_rate_ms = 0; // 总线vi速率毫秒
    };

    struct Config_t {
        // 启动电机校准
        bool startup_motor_calibration = false; //<! run motor calibration at startup, skip otherwise
        // 启动编码器索引搜索
        bool startup_encoder_index_search = false; //<! run encoder index search after startup, skip otherwise
                                                   // this only has an effect if encoder.config.use_index is also true
        // 启动编码器偏移校准
        bool startup_encoder_offset_calibration = false; //<! run encoder offset calibration after startup, skip otherwise
        // 启动已关闭循环控制
        bool startup_closed_loop_control = false; //<! enable closed loop control after calibration/startup
        // 启动回零
        bool startup_homing = false; //<! enable homing after calibration/startup

        // 是否使用步进与方向输入
        bool enable_step_dir = false; //<! enable step/dir input after calibration
                                      //   For M0 this has no effect if enable_uart is true
        // 步进方向始终处理
        bool step_dir_always_on = false; //<! Keep step/dir enabled while the motor is disabled.
                                         //<! This is ignored if enable_step_dir is false.
                                         //<! This setting only takes effect on a state transition
                                         //<! into idle or out of closed loop control.

        bool enable_sensorless_mode = false; // 启用无传感器模式

        float watchdog_timeout = 0.0f; // 看门狗超时 [s]
        bool enable_watchdog = false; // 启用看门狗

        // Defaults loaded from hw_config in load_configuration in main.cpp
        uint16_t step_gpio_pin = 0; // 步进GPIO引脚
        uint16_t dir_gpio_pin = 0; // 方向GPIO引脚

        LockinConfig_t calibration_lockin = default_calibration(); // 校准开环锁定
        LockinConfig_t sensorless_ramp = default_sensorless(); // 无传感器斜坡
        LockinConfig_t general_lockin; // 通用开环锁定

        CANConfig_t can; // 轴使用的CAN通信配置或运行状态

        // custom setters
        Axis *parent = nullptr; // 父对象
        // 设置步进GPIO引脚，value 表示新值
        void set_step_gpio_pin(uint16_t value)
        {
            step_gpio_pin = value;
            parent->decode_step_dir_pins();
        }
        // 设置方向GPIO引脚，value 表示新值
        void set_dir_gpio_pin(uint16_t value)
        {
            dir_gpio_pin = value;
            parent->decode_step_dir_pins();
        }
    };

    struct Homing_t {
        bool is_homed = false; // 是否已回零
    };

    struct CAN_t {
        uint32_t last_heartbeat = 0; // 上次心跳
        uint32_t last_encoder = 0; // 上次编码器
        uint32_t last_motor_error = 0; // 上次电机错误
        uint32_t last_encoder_error = 0; // 上次编码器错误
        uint32_t last_controller_error = 0; // 上次控制器错误
        uint32_t last_sensorless_error = 0; // 上次无传感器错误
        uint32_t last_encoder_count = 0; // 上次编码器计数
        uint32_t last_iq = 0; // 上次q轴电流
        uint32_t last_sensorless = 0; // 上次无传感器
        uint32_t last_bus_vi = 0; // 上次总线vi
    };

    // 初始化轴实例，axis_num 表示目标轴编号
    Axis(int axis_num,
         // 默认步进GPIO引脚
         uint16_t default_step_gpio_pin,
         // 默认方向GPIO引脚
         uint16_t default_dir_gpio_pin,
         // 线程优先级
         osPriority thread_priority,
         // 编码器
         Encoder &encoder,
         // 无传感器估算器
         SensorlessEstimator &sensorless_estimator,
         // 控制器
         Controller &controller,
         // 电机
         Motor &motor,
         // 梯形轨迹
         TrapezoidalTrajectory &trap,
         // 最小限位开关
         Endstop &min_endstop,
         // 最大限位开关
         Endstop &max_endstop,
         // 机械制动
         MechanicalBrake &mechanical_brake);

    bool apply_config(); // 应用当前模块的配置
    void clear_config(); // 清除配置

    void start_thread(); // 启动线程
    bool wait_for_control_iteration(); // 等待对应控制迭代

    void step_cb(); // 步进回调
    void set_step_dir_active(bool enable); // 设置步进方向生效，enable 表示启用
    void decode_step_dir_pins(); // 解码步进方向引脚

    bool do_checks(uint32_t timestamp); // 检查运行条件并记录故障

    void watchdog_feed(); // 重装轴看门狗计数器
    bool watchdog_check(); // 检查看门狗是否超时

    // True if there are no errors
    // 检查对应错误
    bool inline check_for_errors()
    {
        return error_ == ERROR_NONE;
    }

    bool start_closed_loop_control(); // 连接控制环所需的反馈和指令并启动闭环
    bool stop_closed_loop_control(); // 停止闭环控制并解除输出
    // 按指定开环加速参数牵引电机旋转，lockin_config 表示开环锁定配置，remain_armed 表示剩余已使能
    bool run_lockin_spin(const LockinConfig_t &lockin_config, bool remain_armed,
                         // 循环回调
                         std::function<bool(bool)> loop_cb = {});
    bool run_closed_loop_control_loop(); // 保持闭环运行并检查退出条件
    bool run_homing(); // 执行轴回零流程
    bool run_idle_loop(); // 在轴空闲期间处理状态请求

    // 计算喂狗时需要重装的计数
    constexpr uint32_t get_watchdog_reset()
    {
        return static_cast<uint32_t>(std::clamp<float>(config_.watchdog_timeout, 0, UINT32_MAX / (current_meas_hz + 1)) * current_meas_hz);
    }

    void run_state_machine_loop(); // 根据请求状态执行轴的任务序列

    // hardware config
    int axis_num_; // 目标轴编号
    uint16_t default_step_gpio_pin_; // 默认步进GPIO引脚
    uint16_t default_dir_gpio_pin_; // 默认方向GPIO引脚
    osPriority thread_priority_; // 线程优先级
    Config_t config_; // 配置

    Encoder &encoder_; // 编码器
    AcimEstimator acim_estimator_; // 感应电机估算器
    SensorlessEstimator &sensorless_estimator_; // 无传感器估算器
    Controller &controller_; // 控制器
    OpenLoopController open_loop_controller_; // 打开循环控制器
    Motor &motor_; // 电机
    TrapezoidalTrajectory &trap_traj_; // 梯形轨迹轨迹
    Endstop &min_endstop_; // 最小限位开关
    Endstop &max_endstop_; // 最大限位开关
    MechanicalBrake &mechanical_brake_; // 机械制动
    TaskTimes task_times_; // 任务次数

    osThreadId thread_id_ = 0; // 线程标识符
    const uint32_t stack_size_ = 2048; // 栈大小 | Bytes
    volatile bool thread_id_valid_ = false; // 线程标识符有效

    // variables exposed on protocol
    Error error_ = ERROR_NONE; // 错误
    bool step_dir_active_ = false; // 步进方向生效 | auto enabled after calibration, based on config.enable_step_dir
    int64_t steps_ = 0; // 步数 | Steps counted at interface
    uint32_t last_drv_fault_ = 0; // 上次驱动故障

    // updated from config in constructor, and on protocol hook
    Stm32Gpio step_gpio_; // 步进GPIO
    Stm32Gpio dir_gpio_; // 方向GPIO

    AxisState requested_state_ = AXIS_STATE_STARTUP_SEQUENCE; // 请求进入的状态
    std::array<AxisState, 10> task_chain_ = {AXIS_STATE_UNDEFINED}; // 任务链
    AxisState &current_state_ = task_chain_.front(); // 当前状态
    Homing_t homing_; // 回零
    CAN_t can_; // 轴使用的CAN通信配置或运行状态

    // watchdog
    uint32_t watchdog_current_value_ = 0; // 看门狗电流值
};

#endif /* __AXIS_HPP */
