#ifndef __CONTROLLER_HPP
#define __CONTROLLER_HPP

class Controller : public ODriveIntf::ControllerIntf
{
public:
    struct Anticogging_t {
        uint32_t index = 0; // 索引
        float cogging_map[3600]; // 齿槽转矩补偿表
        bool pre_calibrated = false; // 预先已校准
        bool calib_anticogging = false; // 校准齿槽转矩补偿
        float calib_pos_threshold = 1.0f; // 校准位置阈值
        float calib_vel_threshold = 1.0f; // 校准速度阈值
        float cogging_ratio = 1.0f; // 齿槽转矩比例
        bool anticogging_enabled = true; // 齿槽转矩补偿已启用
    };

    struct Autotuning_t {
        float frequency = 0.0f; // 频率
        float pos_amplitude = 0.0f; // 位置幅值
        float vel_amplitude = 0.0f; // 速度幅值
        float torque_amplitude = 0.0f; // 转矩幅值
    };

    struct Config_t {
        ControlMode control_mode = CONTROL_MODE_POSITION_CONTROL; // 控制模式 | see: ControlMode_t
        InputMode input_mode = INPUT_MODE_PASSTHROUGH; // 输入模式 | see: InputMode_t
        float pos_gain = 20.0f; // 位置环比例增益 [(turn/s) / turn]
        float vel_gain = 1.0f / 6.0f; // 速度环比例增益 [Nm/(turn/s)]
        // float vel_gain = 0.2f / 200.0f,       // [Nm/(rad/s)] <sensorless example>
        float vel_integrator_gain = 2.0f / 6.0f; // 速度环积分增益 [Nm/(turn/s * s)]
        float vel_limit = 2.0f; // 速度上限 [turn/s] Infinity to disable.
        float vel_limit_tolerance = 1.2f; // 超速保护阈值的线性比例
        float vel_integrator_limit = INFINITY; // 速度环积分项的限幅值 | Vel. integrator clamping value. Infinity to disable.
        float vel_ramp_rate = 1.0f; // 速度设定值每秒允许的最大变化量 [(turn/s) / s]
        float torque_ramp_rate = 0.01f; // 转矩斜坡速率 | Nm / sec
        bool circular_setpoints = false; // 周期性设定值
        float circular_setpoint_range = 1.0f; // 周期性设定值范围 | Circular range when circular_setpoints is true. [turn]
        uint32_t steps_per_circular_range = 1024; // 每个循环位置区间对应的步进脉冲数
        float inertia = 0.0f; // 转动惯量 [Nm/(turn/s^2)]
        float input_filter_bandwidth = 2.0f; // 输入滤波带宽 [1/s]
        float homing_speed = 0.25f; // 回零速度 [turn/s]
        Anticogging_t anticogging; // 齿槽转矩补偿
        float gain_scheduling_width = 10.0f; // 调整增益的位置误差区间宽度
        bool enable_gain_scheduling = false; // 启用增益调度
        bool enable_vel_limit = true; // 启用速度限值
        bool enable_overspeed_error = true; // 启用超速错误
        bool enable_torque_mode_vel_limit =
            true; // 启用转矩模式速度限值 | enable velocity limit in current control mode (requires a valid velocity estimator)
        uint8_t axis_to_mirror = -1; // 提供跟随位置和转矩的源轴编号
        float mirror_ratio = 1.0f; // 镜像比例
        float torque_mirror_ratio = 0.0f; // 转矩镜像比例
        uint8_t load_encoder_axis = -1; // 提供负载位置反馈的编码器所在轴 | default depends on Axis number and is set in load_configuration(). Set to
                                        // -1 to select sensorless estimator.
        float mechanical_power_bandwidth = 20.0f; // 机械功率带宽 [rad/s] filter cutoff for mechanical power for spinout detction
        float electrical_power_bandwidth = 20.0f; // 电气功率带宽 [rad/s] filter cutoff for electrical power for spinout detection
        float spinout_electrical_power_threshold = 10.0f; // 失步电气功率阈值 [W] electrical power threshold for spinout detection
        float spinout_mechanical_power_threshold = -10.0f; // 失步机械功率阈值 [W] mechanical power threshold for spinout detection

        // custom setters
        Controller *parent; // 父对象
        // 设置输入滤波带宽，value 表示新值
        void set_input_filter_bandwidth(float value)
        {
            input_filter_bandwidth = value;
            parent->update_filter_gains();
        }
        // 设置每个循环位置区间对应的步进脉冲数，value 表示新值
        void set_steps_per_circular_range(uint32_t value)
        {
            steps_per_circular_range = value > 0 ? value : steps_per_circular_range;
        }
        // 设置控制模式，value 表示新值
        void set_control_mode(ControlMode value)
        {
            control_mode = value;
            parent->control_mode_updated();
        }
    };

    bool apply_config(); // 应用当前模块的配置

    void reset(); // 清零控制器的设定值和积分状态
    void set_error(Error error); // 记录故障状态，error 表示错误

    // 输入位置已更新
    constexpr void input_pos_updated()
    {
        input_pos_updated_ = true;
    }
    bool control_mode_updated(); // 切换模式时同步控制器的内部目标
    void set_input_pos_and_steps(float pos); // 设置输入位置与步数，pos 表示位置

    bool select_encoder(size_t encoder_num); // 选择编码器，encoder_num 表示编码器编号

    // Trajectory-Planned control
    void move_to_pos(float goal_point); // 目标位置更新
    void move_incremental(float displacement, bool from_goal_point); // 根据相对位移更新轨迹目标，displacement 表示位移，from_goal_point 表示从目标点

    // TODO: make this more similar to other calibration loops
    void start_anticogging_calibration(); // 启动齿槽转矩补偿校准
    float remove_anticogging_bias(); // 移除齿槽转矩补偿偏置
    bool anticogging_calibration(float pos_estimate, float vel_estimate); // 齿槽转矩补偿校准，pos_estimate 表示估算位置，vel_estimate 表示估算速度

    // 获取齿槽转矩补偿值，index 表示索引
    float get_anticogging_value(uint32_t index)
    {
        return (index < 3600) ? config_.anticogging.cogging_map[index] : 0.0f;
    }

    void update_filter_gains(); // 更新滤波增益
    bool update(); // 根据输入模式和反馈计算输出转矩

    Config_t config_; // 配置
    Axis *axis_ = nullptr; // 轴 | set by Axis constructor

    Error error_ = ERROR_NONE; // 错误
    float last_error_time_ = 0.0f; // 上次错误时间

    // Inputs
    InputPort<float> pos_estimate_linear_src_; // 位置估计值线性的信号来源
    InputPort<float> pos_estimate_circular_src_; // 位置估计值周期性的信号来源
    InputPort<float> vel_estimate_src_; // 估算速度的信号来源
    InputPort<float> pos_wrap_src_; // 位置折返的信号来源

    float pos_setpoint_ = 0.0f; // 位置设定值 [turns]
    float vel_setpoint_ = 0.0f; // 速度设定值 [turn/s]
    // float vel_setpoint = 800.0f; <sensorless example>
    float vel_integrator_torque_ = 0.0f; // 速度环积分项贡献的转矩 [Nm]
    float torque_setpoint_ = 0.0f; // 转矩设定值 [Nm]

    float input_pos_ = 0.0f; // 输入位置 [turns]
    float input_vel_ = 0.0f; // 输入速度 [turn/s]
    float input_torque_ = 0.0f; // 输入转矩 [Nm]
    float input_filter_kp_ = 0.0f; // 输入滤波比例增益
    float input_filter_ki_ = 0.0f; // 输入滤波积分增益

    Autotuning_t autotuning_; // 自动调谐
    float autotuning_phase_ = 0.0f; // 自动调谐相位

    bool input_pos_updated_ = false; // 输入位置已更新

    bool trajectory_done_ = true; // 轨迹完成

    bool anticogging_valid_ = false; // 齿槽转矩补偿有效
    float mechanical_power_ = 0.0f; // 机械功率 [W]
    float electrical_power_ = 0.0f; // 电气功率 [W]

    // Outputs
    OutputPort<float> torque_output_ = 0.0f; // 转矩输出

    // custom setters
    // 设置输入位置，value 表示新值
    void set_input_pos(float value)
    {
        set_input_pos_and_steps(value);
        input_pos_updated();
    }
};

#endif // __CONTROLLER_HPP
