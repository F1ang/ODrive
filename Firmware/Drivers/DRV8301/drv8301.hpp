#ifndef __DRV8301_HPP
#define __DRV8301_HPP

#include "stdbool.h"
#include "stdint.h"

#include <Drivers/gate_driver.hpp>
#include <Drivers/STM32/stm32_spi_arbiter.hpp>
#include <Drivers/STM32/stm32_gpio.hpp>

class Drv8301 : public GateDriverBase, public OpAmpBase
{
public:
    typedef enum : uint32_t {
        // 故障类型无故障
        FaultType_NoFault = (0 << 0), //!< No fault

        // Status Register 1
        // 故障类型FETLC输出比较
        FaultType_FETLC_OC = (1 << 0), //!< FET Low side, Phase C Over Current fault
        // 故障类型FETHC输出比较
        FaultType_FETHC_OC = (1 << 1), //!< FET High side, Phase C Over Current fault
        // 故障类型FETLB输出比较
        FaultType_FETLB_OC = (1 << 2), //!< FET Low side, Phase B Over Current fault
        // 故障类型FETHB输出比较
        FaultType_FETHB_OC = (1 << 3), //!< FET High side, Phase B Over Current fault
        // 故障类型FETLA输出比较
        FaultType_FETLA_OC = (1 << 4), //!< FET Low side, Phase A Over Current fault
        // 故障类型FETHA输出比较
        FaultType_FETHA_OC = (1 << 5), //!< FET High side, Phase A Over Current fault
        // 故障类型OTW
        FaultType_OTW = (1 << 6), //!< Over Temperature Warning fault
        // 故障类型OTSD
        FaultType_OTSD = (1 << 7), //!< Over Temperature Shut Down fault
        // 故障类型PVDDUV
        FaultType_PVDD_UV = (1 << 8), //!< Power supply Vdd Under Voltage fault
        // 故障类型GVDDUV
        FaultType_GVDD_UV = (1 << 9), //!< DRV8301 Vdd Under Voltage fault
        FaultType_FAULT = (1 << 10), // 故障类型故障

        // Status Register 2
        // 故障类型GVDDOV
        FaultType_GVDD_OV = (1 << 23) //!< DRV8301 Vdd Over Voltage fault
    } FaultType_e;

    // 初始化驱动8301实例，spi_arbiter 为SPI仲裁器，ncs_gpio 表示低有效片选GPIO
    Drv8301(Stm32SpiArbiter *spi_arbiter, Stm32Gpio ncs_gpio,
            // enable_gpio 表示启用GPIO，nfault_gpio 表示低有效故障信号GPIO
            Stm32Gpio enable_gpio, Stm32Gpio nfault_gpio)
        : spi_arbiter_(spi_arbiter)
        , ncs_gpio_(ncs_gpio)
        , enable_gpio_(enable_gpio)
        , nfault_gpio_(nfault_gpio)
    {
    }

    /**
     * @brief Prepares the gate driver's configuration.
     *
     * If the gate driver was in ready state and the new configuration is
     * different from the old one then the gate driver will exit ready state.
     *
     * In any case changes to the configuration only take effect with a call to
     * init().
     */
    bool config(float requested_gain, float *actual_gain); // 配置，requested_gain 表示请求的增益，actual_gain 表示实际增益

    /**
     * @brief Initializes the gate driver to the configuration prepared with
     * config().
     *
     * Returns true on success or false otherwise (e.g. if the gate driver is
     * not connected or not powered or if config() was not yet called).
     */
    bool init(); // 初始化驱动8301

    /**
     * @brief Monitors the nFAULT pin.
     *
     * This must be run at an interval of <8ms from the moment the init()
     * functions starts to run, otherwise it's possible that a temporary power
     * loss is missed, leading to unwanted register values.
     * In case of power loss the nFAULT pin can be low for as little as 8ms.
     */
    void do_checks(); // 检查运行条件并记录故障

    /**
     * @brief Returns true if and only if the DRV8301 chip is in an initialized
     * state and ready to do switching and current sensor opamp operation.
     */
    bool is_ready() final; // 是否已就绪

    /**
     * @brief This has no effect on this driver chip because the drive stages are
     * always enabled while the chip is initialized
     */
    // 设置已启用，enabled 表示已启用
    bool set_enabled(bool enabled) final
    {
        return true;
    }

    FaultType_e get_error(); // 获取错误

    // 获取中点
    float get_midpoint() final
    {
        return 0.5f; // [V]
    }

    // 获取最大输出摆幅
    float get_max_output_swing() final
    {
        return 1.35f / 1.65f; // +-1.35V, normalized from a scale of +-1.65V to +-0.5
    }

private:
    enum CtrlMode_e {
        // 驱动8301控制模式读取
        DRV8301_CtrlMode_Read = 1 << 15, //!< Read Mode
        // 驱动8301控制模式写入
        DRV8301_CtrlMode_Write = 0 << 15 //!< Write Mode
    };

    enum RegName_e {
        // k寄存器名称状态1
        kRegNameStatus1 = 0 << 11, //!< Status Register 1
        // k寄存器名称状态2
        kRegNameStatus2 = 1 << 11, //!< Status Register 2
        // k寄存器名称控制1
        kRegNameControl1 = 2 << 11, //!< Control Register 1
        // k寄存器名称控制2
        kRegNameControl2 = 3 << 11 //!< Control Register 2
    };

    struct RegisterFile {
        uint16_t control_register_1; // 控制注册1
        uint16_t control_register_2; // 控制注册2
    };

    // 构建控制字，ctrlMode 表示控制模式
    static inline uint16_t build_ctrl_word(const CtrlMode_e ctrlMode,
                                           // 寄存器名称
                                           const RegName_e regName,
                                           // 数据
                                           const uint16_t data)
    {
        return ctrlMode | regName | (data & 0x07FF);
    }

    /** @brief Reads data from a DRV8301 register */
    bool read_reg(const RegName_e regName, uint16_t *data); // 读取寄存器，regName 表示寄存器名称，data 表示数据

    /** @brief Writes data to a DRV8301 register. There is no check if the write succeeded. */
    bool write_reg(const RegName_e regName, const uint16_t data); // 写入寄存器，regName 表示寄存器名称，data 表示数据

    static const SPI_InitTypeDef spi_config_; // SPI配置

    // Configuration
    Stm32SpiArbiter *spi_arbiter_; // SPI仲裁器
    Stm32Gpio ncs_gpio_; // 低有效片选GPIO
    Stm32Gpio enable_gpio_; // 启用GPIO
    Stm32Gpio nfault_gpio_; // 低有效故障信号GPIO

    // 寄存器
    RegisterFile regs_; //!< Current configuration. If is_ready_ is
                        //!< true then this can be considered consistent
                        //!< with the actual file on the DRV8301 chip.

    // We don't put these buffers on the stack because we place the stack in
    // a RAM section which cannot be used by DMA.
    uint16_t tx_buf_, rx_buf_; // tx_buf_ 表示待发送数据缓冲区，rx_buf_ 表示接收数据缓冲区

    enum {
        kStateUninitialized, // k状态未初始化
        kStateStartupChecks, // k状态启动检查项
        kStateReady, // k状态就绪
        // 状态
    } state_ = kStateUninitialized;
};

#endif // __DRV8301_HPP
