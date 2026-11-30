#ifndef __FOC_HPP
#define __FOC_HPP

#include "phase_control_law.hpp"
#include "component.hpp"

/**
 * @brief Field oriented controller.
 * 
 * This controller can run in either current control mode or voltage control
 * mode.
 */
class FieldOrientedController : public AlphaBetaFrameController, public ComponentBase {
public:
    void update(uint32_t timestamp) final; // 锁存下一次电流控制计算所用的指令和相位

    void reset() final; // 清零电流环积分状态和历史测量
    
    // 接收本次电流与母线电压采样
    ODriveIntf::MotorIntf::Error on_measurement(
            // 直流母线电压
            std::optional<float> vbus_voltage,
            // 静止坐标系中的α、β轴电流
            std::optional<float2D> Ialpha_beta,
            // 输入采样对应的定时器计数
            uint32_t input_timestamp) final;

    // 计算静止坐标系下的调制量和母线电流
    ODriveIntf::MotorIntf::Error get_alpha_beta_output(
            // 预期输出生效时的定时器计数
            uint32_t output_timestamp,
            // 静止坐标系中的α、β轴调制量
            std::optional<float2D>* mod_alpha_beta,
            // 母线电流
            std::optional<float>* ibus) final;

    // Config - these values are set while this controller is inactive
    std::optional<float2D> pi_gains_; // PI增益 [V/A, V/As] should be auto set after resistance and inductance measurement
    float I_measured_report_filter_k_ = 1.0f; // I实测值报告滤波k

    // Inputs
    bool enable_current_control_src_ = false; // 启用电流控制的信号来源
    InputPort<float2D> Idq_setpoint_src_; // d、q轴电流设定值的信号来源
    InputPort<float2D> Vdq_setpoint_src_; // d、q轴电压设定值的信号来源
    InputPort<float> phase_src_; // 相位的信号来源
    InputPort<float> phase_vel_src_; // 估算或给定的电角速度的信号来源

    // These values are set atomically by the update() function and read by the
    // calculate() function in an interrupt context.
    uint32_t ctrl_timestamp_; // 控制时间戳 [HCLK ticks]
    bool enable_current_control_ = false; // 启用电流控制 | true: FOC runs in current control mode using I{dq}_setpoint, false: FOC runs in voltage control mode using V{dq}_setpoint
    std::optional<float2D> Idq_setpoint_; // d、q轴电流设定值 [A] only used if enable_current_control_ == true
    std::optional<float2D> Vdq_setpoint_; // d、q轴电压设定值 [V] feed-forward voltage term (or standalone setpoint if enable_current_control_ == false)
    std::optional<float> phase_; // 相位 [rad]
    std::optional<float> phase_vel_; // 估算或给定的电角速度 [rad/s]

    // These values (or some of them) are updated inside on_measurement() and get_alpha_beta_output()
    uint32_t i_timestamp_; // i时间戳
    std::optional<float> vbus_voltage_measured_; // 母线电压实测值 [V]
    std::optional<float2D> Ialpha_beta_measured_; // α轴电流β实测值 [A, A]
    float Id_measured_; // 标识符实测值 [A]
    float Iq_measured_; // q轴电流实测值 [A]
    float v_current_control_integral_d_ = 0.0f; // d轴电流环的积分电压 [V]
    float v_current_control_integral_q_ = 0.0f; // q轴电流环的积分电压 [V]
    //float mod_to_V_ = 0.0f;
    //float mod_d_ = 0.0f;
    //float mod_q_ = 0.0f;
    //float ibus_ = 0.0f;
    // 最终vα
    float final_v_alpha_ = 0.0f; // [V]
    float final_v_beta_ = 0.0f; // 最终vβ [V]
    float power_ = 0.0f; // 功率 [W] dot product of Vdq and Idq
};

#endif // __FOC_HPP