#ifndef __PHASE_CONTROL_LAW_HPP
#define __PHASE_CONTROL_LAW_HPP

#include <autogen/interfaces.hpp>
#include <variant>

// N各相
template<size_t N_PHASES>
class PhaseControlLaw {
public:
    /**
     * @brief Called when this controller becomes the active controller.
     */
    virtual void reset() = 0; // 复位相位控制律状态

    /**
     * @brief Informs the control law about a new set of measurements.
     *
     * This function gets called in a high priority interrupt context and should
     * run fast.
     *
     * Beware that all inputs can be NAN.
     *
     * @param vbus_voltage: The most recently measured DC link voltage. Can be
     *        std::nullopt if the measurement is not available or valid for any
     *        reason.
     * @param currents: The most recently measured (or inferred) phase currents
     *        in Amps. Can be std::nullopt if no valid measurements are available
     *        (e.g. because the opamp isn't started or because the sensors were
     *        saturated).
     * @param input_timestamp: The timestamp (in HCLK ticks) corresponding to
     *        the vbus_voltage and current measurement.
     */
    // 接收本次电流与母线电压采样
    virtual ODriveIntf::MotorIntf::Error on_measurement(
            // 直流母线电压
            std::optional<float> vbus_voltage,
            // 各相电流
            std::optional<std::array<float, N_PHASES>> currents,
            // 输入采样对应的定时器计数
            uint32_t input_timestamp) = 0;

    /**
     * @brief Shall calculate the PWM timings for the specified target time.
     *
     * This function gets called in a high priority interrupt context and should
     * run fast.
     *
     * Beware that this function can be called before a call to on_measurement().
     * 
     * @param output_timestamp: The timestamp (in HCLK ticks) corresponding to
     *        the middle of the time span during which the output will be
     *        active.
     * @param pwm_timings: This array referenced by this argument shall be
     *        filled with the desired PWM timings. Each item corresponds to one
     *        phase and must lie in [0.0f, 1.0f].
     *        The function is not required to return valid PWM timings in case
     *        of an error.
     * @param ibus: The variable pointed to by this argument is set to the
     *        estimated DC current around the output timestamp when the desired
     *        PWM timings get applied.
     *        The function is not required to return a valid I_bus estimate in
     *        case of an error.
     * 
     * @returns: An error code or ERROR_NONE. If the function returns an error
     *           the motor gets disarmed with one exception: If the controller
     *           never returned valid PWM timings since it became active then it
     *           is allowed to return ERROR_CONTROLLER_INITIALIZING without
     *           triggering a motor disarm. In this phase the PWMs will not yet
     *           be truly active.
     */
    // 计算本次控制输出
    virtual ODriveIntf::MotorIntf::Error get_output(
            // 预期输出生效时的定时器计数
            uint32_t output_timestamp,
            // 三相PWM边沿的归一化时刻
            float (&pwm_timings)[N_PHASES],
            // 母线电流
            std::optional<float>* ibus) = 0;
};

class AlphaBetaFrameController : public PhaseControlLaw<3> {
private:
    // 接收本次电流与母线电压采样
    ODriveIntf::MotorIntf::Error on_measurement(
            // 直流母线电压
            std::optional<float> vbus_voltage,
            // 各相电流
            std::optional<std::array<float, 3>> currents,
            // 输入采样对应的定时器计数
            uint32_t input_timestamp) final;

    // 计算本次控制输出
    ODriveIntf::MotorIntf::Error get_output(
            // 预期输出生效时的定时器计数
            uint32_t output_timestamp,
            // 三相PWM边沿的归一化时刻
            float (&pwm_timings)[3],
            // 母线电流
            std::optional<float>* ibus) final;

protected:
    // 接收本次电流与母线电压采样
    virtual ODriveIntf::MotorIntf::Error on_measurement(
            // 直流母线电压
            std::optional<float> vbus_voltage,
            // 静止坐标系中的α、β轴电流
            std::optional<float2D> Ialpha_beta,
            // 输入采样对应的定时器计数
            uint32_t input_timestamp) = 0;

    // 计算静止坐标系下的调制量和母线电流
    virtual ODriveIntf::MotorIntf::Error get_alpha_beta_output(
            // 预期输出生效时的定时器计数
            uint32_t output_timestamp,
            // 静止坐标系中的α、β轴调制量
            std::optional<float2D>* mod_alpha_beta,
            // 母线电流
            std::optional<float>* ibus) = 0;
};

#endif // __PHASE_CONTROL_LAW_HPP