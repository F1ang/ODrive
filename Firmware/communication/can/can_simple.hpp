#ifndef __CAN_SIMPLE_HPP_
#define __CAN_SIMPLE_HPP_

#include "canbus.hpp"
#include "axis.hpp"

class CANSimple
{
public:
    enum {
        MSG_CO_NMT_CTRL = 0x000, // 报文CONMT控制 | CANOpen NMT Message REC
        MSG_ODRIVE_HEARTBEAT, // 报文ODrive心跳
        MSG_ODRIVE_ESTOP, // 报文ODrive急停
        MSG_GET_MOTOR_ERROR, // 报文获取电机错误 | Errors
        MSG_GET_ENCODER_ERROR, // 报文获取编码器错误
        MSG_GET_SENSORLESS_ERROR, // 报文获取无传感器错误
        MSG_SET_AXIS_NODE_ID, // 报文设置轴节点标识符
        MSG_SET_AXIS_REQUESTED_STATE, // 报文设置轴请求的状态
        MSG_SET_AXIS_STARTUP_CONFIG, // 报文设置轴启动配置
        MSG_GET_ENCODER_ESTIMATES, // 报文获取编码器估计值
        MSG_GET_ENCODER_COUNT, // 报文获取编码器计数
        MSG_SET_CONTROLLER_MODES, // 报文设置控制器模式
        MSG_SET_INPUT_POS, // 报文设置输入位置
        MSG_SET_INPUT_VEL, // 报文设置输入速度
        MSG_SET_INPUT_TORQUE, // 报文设置输入转矩
        MSG_SET_LIMITS, // 报文设置限值
        MSG_START_ANTICOGGING, // 报文启动齿槽转矩补偿
        MSG_SET_TRAJ_VEL_LIMIT, // 报文设置轨迹速度限值
        MSG_SET_TRAJ_ACCEL_LIMITS, // 报文设置轨迹加速度限值
        MSG_SET_TRAJ_INERTIA, // 报文设置轨迹转动惯量
        MSG_GET_IQ, // 报文获取q轴电流
        MSG_GET_SENSORLESS_ESTIMATES, // 报文获取无传感器估计值
        MSG_RESET_ODRIVE, // 报文复位ODrive
        MSG_GET_BUS_VOLTAGE_CURRENT, // 报文获取总线电压电流
        MSG_CLEAR_ERRORS, // 报文清除错误
        MSG_SET_LINEAR_COUNT, // 报文设置线性计数
        MSG_SET_POS_GAIN, // 报文设置位置增益
        MSG_SET_VEL_GAINS, // 报文设置速度增益
        MSG_GET_ADC_VOLTAGE, // 报文获取ADC电压
        MSG_GET_CONTROLLER_ERROR, // 报文获取控制器错误
        MSG_CO_HEARTBEAT_CMD = 0x700, // 报文CO心跳命令 | CANOpen NMT Heartbeat  SEND
    };

    // 初始化CAN简单实例，canbus 为CAN总线
    CANSimple(CanBusBase *canbus)
        : canbus_(canbus)
    {
    }

    bool init(); // 初始化CAN简单
    uint32_t service_stack(); // 服务栈

private:
    bool renew_subscription(size_t i); // 续期订阅，i 表示当前迭代的索引
    bool send_heartbeat(const Axis &axis); // 发送心跳，axis 表示轴

    void handle_can_message(const can_Message_t &msg); // 处理CAN消息，msg 表示报文

    void do_command(Axis &axis, const can_Message_t &cmd); // 执行命令，axis 表示轴，cmd 表示命令

    // Get functions (msg.rtr bit must be set)
    bool get_motor_error_callback(const Axis &axis); // 获取电机错误回调，axis 表示轴
    bool get_encoder_error_callback(const Axis &axis); // 获取编码器错误回调，axis 表示轴
    bool get_controller_error_callback(const Axis &axis); // 获取控制器错误回调，axis 表示轴
    bool get_sensorless_error_callback(const Axis &axis); // 获取无传感器错误回调，axis 表示轴
    bool get_encoder_estimates_callback(const Axis &axis); // 获取编码器估计值回调，axis 表示轴
    bool get_encoder_count_callback(const Axis &axis); // 获取编码器计数回调，axis 表示轴
    bool get_iq_callback(const Axis &axis); // 获取q轴电流回调，axis 表示轴
    bool get_sensorless_estimates_callback(const Axis &axis); // 获取无传感器估计值回调，axis 表示轴
    bool get_bus_voltage_current_callback(const Axis &axis); // 获取总线电压电流回调，axis 表示轴
    // msg.rtr bit must NOT be set
    bool get_adc_voltage_callback(const Axis &axis, const can_Message_t &msg); // 获取ADC电压回调，axis 表示轴，msg 表示报文

    // Set functions
    static void set_axis_nodeid_callback(Axis &axis, const can_Message_t &msg); // 设置轴节点编号回调，axis 表示轴，msg 表示报文
    static void set_axis_requested_state_callback(Axis &axis, const can_Message_t &msg); // 设置轴请求的状态回调，axis 表示轴，msg 表示报文
    static void set_axis_startup_config_callback(Axis &axis, const can_Message_t &msg); // 设置轴启动配置回调，axis 表示轴，msg 表示报文
    static void set_input_pos_callback(Axis &axis, const can_Message_t &msg); // 设置输入位置回调，axis 表示轴，msg 表示报文
    static void set_input_vel_callback(Axis &axis, const can_Message_t &msg); // 设置输入速度回调，axis 表示轴，msg 表示报文
    static void set_input_torque_callback(Axis &axis, const can_Message_t &msg); // 设置输入转矩回调，axis 表示轴，msg 表示报文
    static void set_controller_modes_callback(Axis &axis, const can_Message_t &msg); // 设置控制器模式回调，axis 表示轴，msg 表示报文
    static void set_limits_callback(Axis &axis, const can_Message_t &msg); // 设置限值回调，axis 表示轴，msg 表示报文
    static void set_traj_vel_limit_callback(Axis &axis, const can_Message_t &msg); // 设置轨迹速度限值回调，axis 表示轴，msg 表示报文
    static void set_traj_accel_limits_callback(Axis &axis, const can_Message_t &msg); // 设置轨迹加速度限值回调，axis 表示轴，msg 表示报文
    static void set_traj_inertia_callback(Axis &axis, const can_Message_t &msg); // 设置轨迹转动惯量回调，axis 表示轴，msg 表示报文
    static void set_linear_count_callback(Axis &axis, const can_Message_t &msg); // 设置线性计数回调，axis 表示轴，msg 表示报文
    static void set_pos_gain_callback(Axis &axis, const can_Message_t &msg); // 设置位置增益回调，axis 表示轴，msg 表示报文
    static void set_vel_gains_callback(Axis &axis, const can_Message_t &msg); // 设置速度增益回调，axis 表示轴，msg 表示报文

    // Other functions
    static void nmt_callback(const Axis &axis, const can_Message_t &msg); // nmt回调函数，axis 表示轴，msg 表示报文
    static void estop_callback(Axis &axis, const can_Message_t &msg); // 急停回调函数，axis 表示轴，msg 表示报文
    static void clear_errors_callback(Axis &axis, const can_Message_t &msg); // 清除错误回调，axis 表示轴，msg 表示报文
    static void start_anticogging_callback(const Axis &axis, const can_Message_t &msg); // 启动齿槽转矩补偿回调函数，axis 表示轴，msg 表示报文

    static constexpr uint8_t NUM_NODE_ID_BITS = 6; // 编号节点标识符位数
    static constexpr uint8_t NUM_CMD_ID_BITS = 11 - NUM_NODE_ID_BITS; // 编号命令标识符位数

    // Utility functions
    // 获取CAN节点编号，msgID 表示报文标识符
    static constexpr uint32_t get_node_id(uint32_t msgID)
    {
        return (msgID >> NUM_CMD_ID_BITS); // Upper 6 or more bits
    };

    // 获取命令标识符，msgID 表示报文标识符
    static constexpr uint8_t get_cmd_id(uint32_t msgID)
    {
        return (msgID & 0x01F); // Bottom 5 bits
    }

    CanBusBase *canbus_; // CAN总线
    CanBusBase::CanSubscription *subscription_handles_[AXIS_COUNT]; // 订阅句柄

    // TODO: we this is a hack but actually we should use protocol hooks to
    // renew our filter when the node ID changes
    uint32_t node_ids_[AXIS_COUNT]; // 节点标识符
    bool extended_node_ids_[AXIS_COUNT]; // 扩展节点标识符
};

#endif
