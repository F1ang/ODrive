#ifndef __ENCODER_HPP
#define __ENCODER_HPP

class Encoder;

#include <board.h> // needed for arm_math.h
#include <Drivers/STM32/stm32_spi_arbiter.hpp>
#include "utils.hpp"
#include <autogen/interfaces.hpp>
#include "component.hpp"

class Encoder : public ODriveIntf::EncoderIntf
{
public:
    static constexpr uint32_t MODE_FLAG_ABS = 0x100; // 模式标志绝对值
    // 霍尔边沿默认值
    static constexpr std::array<float, 6> hall_edge_defaults = {0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f};

    struct Config_t {
        Mode mode = MODE_INCREMENTAL; // 模式
        float calib_range = 0.02f; // 校准范围 | Accuracy required to pass encoder cpr check
        float calib_scan_distance = 16.0f * M_PI; // 校准扫描距离 | rad electrical
        float calib_scan_omega = 4.0f * M_PI; // 校准扫描角速度 | rad/s electrical
        float bandwidth = 1000.0f; // 带宽
        int32_t phase_offset = 0; // 定子与转子电角度的偏移 | Offset between encoder count and rotor electrical phase
        float phase_offset_float = 0.0f; // 相位偏移浮点数 | Sub-count phase alignment offset
        int32_t cpr = (2048 * 4); // 每转计数 | Default resolution of CUI-AMT102 encoder,
        float index_offset = 0.0f; // 机械位置偏移
        bool use_index = false; // 使用索引
        bool pre_calibrated = false; // 预先已校准 | If true, this means the offset stored in
                                     // configuration is valid and does not need
                                     // be determined by run_offset_calibration.
                                     // In this case the encoder will enter ready
                                     // state as soon as the index is found.
        int32_t direction = 0; // 方向 | direction with respect to motor
        bool use_index_offset = true; // 使用索引偏移
        bool enable_phase_interpolation = true; // 启用相位插值 | Use velocity to interpolate inside the count state
        bool find_idx_on_lockin_only = false; // 查找索引处理开环锁定仅 | Only be sensitive during lockin scan constant vel state
        bool ignore_illegal_hall_state = false; // 忽略非法霍尔状态 | dont error on bad states like 000 or 111
        uint8_t hall_polarity = 0; // 霍尔极性
        bool hall_polarity_calibrated = false; // 霍尔极性已校准
        std::array<float, 6> hall_edge_phcnt = hall_edge_defaults; // 霍尔边沿角度(归一化6/(2*pi)(θ_i-θ_0),θ_i=360°,θ_0=0°)
        uint16_t abs_spi_cs_gpio_pin = 1; // 绝对值SPI片选GPIO引脚
        uint16_t sincos_gpio_pin_sin = 3; // 正余弦GPIO引脚正弦
        uint16_t sincos_gpio_pin_cos = 4; // 正余弦GPIO引脚余弦

        // custom setters
        Encoder *parent = nullptr; // 父对象
        // 设置使用索引，value 表示新值
        void set_use_index(bool value)
        {
            use_index = value;
            parent->set_idx_subscribe();
        }
        // 设置查找索引处理开环锁定仅，value 表示新值
        void set_find_idx_on_lockin_only(bool value)
        {
            find_idx_on_lockin_only = value;
            parent->set_idx_subscribe();
        }
        // 设置绝对值SPI片选GPIO引脚，value 表示新值
        void set_abs_spi_cs_gpio_pin(uint16_t value)
        {
            abs_spi_cs_gpio_pin = value;
            parent->abs_spi_cs_pin_init();
        }
        // 设置预先已校准，value 表示新值
        void set_pre_calibrated(bool value)
        {
            pre_calibrated = value;
            parent->check_pre_calibrated();
        }
        // 设置带宽，value 表示新值
        void set_bandwidth(float value)
        {
            bandwidth = value;
            parent->update_pll_gains();
        }
    };

    // 初始化编码器实例，timer 表示定时器，index_gpio 表示索引GPIO
    Encoder(TIM_HandleTypeDef *timer, Stm32Gpio index_gpio,
            // hallA_gpio 表示霍尔AGPIO，hallB_gpio 表示霍尔BGPIO，hallC_gpio 表示霍尔CGPIO
            Stm32Gpio hallA_gpio, Stm32Gpio hallB_gpio, Stm32Gpio hallC_gpio,
            // SPI仲裁器
            Stm32SpiArbiter *spi_arbiter);

    bool apply_config(ODriveIntf::MotorIntf::MotorType motor_type); // 应用当前模块的配置，motor_type 表示电机类型
    void setup(); // 初始化编码器硬件与采样方式
    void set_error(Error error); // 记录故障状态，error 表示错误
    bool do_checks(); // 检查运行条件并记录故障

    void enc_index_cb(); // 编码器索引回调
    void set_idx_subscribe(bool override_enable = false); // 编码器Z相响应
    void check_pre_calibrated(); // 检查预先已校准

    void set_linear_count(int32_t count); // 设置线性计数，count 表示计数
    void set_circular_count(int32_t count, bool update_offset); // 设置周期性计数
    bool calib_enc_offset(float voltage_magnitude); // 校准编码器偏移，voltage_magnitude 表示电压幅值

    bool run_index_search(); // 运行索引搜索
    bool run_direction_find(); // 运行方向查找
    bool run_hall_polarity_calibration(); // 运行霍尔极性校准
    bool run_hall_phase_calibration(); // 运行霍尔相位校准
    bool run_offset_calibration(); // 运行偏移校准
    void sample_now(); // 锁存本轮编码器测量所需的数据
    bool read_sampled_gpio(Stm32Gpio gpio); // 从已锁存的GPIO输入中读取引脚状态，gpio 表示本次操作使用的GPIO引脚
    void decode_hall_samples(); // 解码霍尔样本
    int32_t hall_model(float internal_pos); // 霍尔模型，internal_pos 表示内部位置
    bool update(); // 更新编码器计数、位置、速度和电角度估计

    TIM_HandleTypeDef *timer_; // 定时器
    Stm32Gpio index_gpio_; // 索引GPIO
    Stm32Gpio hallA_gpio_; // 霍尔AGPIO
    Stm32Gpio hallB_gpio_; // 霍尔BGPIO
    Stm32Gpio hallC_gpio_; // 霍尔CGPIO
    Stm32SpiArbiter *spi_arbiter_; // SPI仲裁器
    Axis *axis_ = nullptr; // 轴 | set by Axis constructor

    Config_t config_; // 配置

    Error error_ = ERROR_NONE; // 错误
    bool index_found_ = false; // 索引已发现
    bool is_ready_ = false; // 是否已就绪
    int32_t shadow_count_ = 0; // 多圈计数
    int32_t count_in_cpr_ = 0; // 单圈计数
    float interpolation_ = 0.0f; // 插值
    OutputPort<float> phase_ = 0.0f; // 相位 [rad]
    OutputPort<float> phase_vel_ = 0.0f; // 估算或给定的电角速度 [rad/s]
    float pos_estimate_counts_ = 0.0f; // 位置估计值计数 [count]
    float pos_cpr_counts_ = 0.0f; // 单圈内的位置估计值，以编码器计数表示 [count]
    float delta_pos_cpr_counts_ = 0.0f; // 增量位置每转计数计数 [count] phase detector result for debug
    float vel_estimate_counts_ = 0.0f; // 速度估计值计数 [count/s]
    float pll_kp_ = 0.0f; // 锁相环比例增益 [count/s / count]
    float pll_ki_ = 0.0f; // 锁相环积分增益 [(count/s^2) / count]
    float calib_scan_response_ = 0.0f; // 校准扫描响应 | debug report from offset calib
    int32_t pos_abs_ = 0; // 位置绝对值
    float spi_error_rate_ = 0.0f; // SPI错误速率

    OutputPort<float> pos_estimate_ = 0.0f; // 估算位置 [turn]
    OutputPort<float> vel_estimate_ = 0.0f; // 估算速度 [turn/s]
    OutputPort<float> pos_circular_ = 0.0f; // 位置周期性 [turn]

    bool pos_estimate_valid_ = false; // 位置估计值有效
    bool vel_estimate_valid_ = false; // 速度估计值有效

    int16_t tim_cnt_sample_ = 0; // 定时器计数采样
    static const constexpr GPIO_TypeDef *ports_to_sample[] = {GPIOA, GPIOB, GPIOC}; // 端口到采样
    uint16_t port_samples_[sizeof(ports_to_sample) / sizeof(ports_to_sample[0])]; // 端口样本
    // Updated by low_level pwm_adc_cb
    uint8_t hall_state_ = 0x0; // 霍尔状态 | bit[0] = HallA, .., bit[2] = HallC
    std::optional<uint8_t> last_hall_cnt_ = std::nullopt; // 上次霍尔计数 | Used to find hall edges for calibration
    bool calibrate_hall_phase_ = false; // 校准霍尔相位
    bool sample_hall_states_ = false; // 霍尔状态
    bool sample_hall_phase_ = false; // 霍尔相位
    std::array<int, 8> states_seen_count_; // 各状态出现计数统计->标定用
    std::array<int, 6> hall_phase_calib_seen_count_; // 霍尔相位校准计数

    float sincos_sample_s_ = 0.0f; // 正余弦采样s
    float sincos_sample_c_ = 0.0f; // 正余弦采样c

    bool abs_spi_start_transaction(); // 绝对值SPI启动事务
    void abs_spi_cb(bool success); // 绝对值SPI回调，success 表示操作是否成功
    void abs_spi_cs_pin_init(); // 绝对值SPI片选引脚初始化
    bool abs_spi_pos_updated_ = false; // 绝对值SPI位置已更新
    Mode mode_ = MODE_INCREMENTAL; // 模式
    Stm32Gpio abs_spi_cs_gpio_; // 绝对值SPI片选GPIO
    uint32_t abs_spi_cr1; // 绝对值SPIcr1
    uint32_t abs_spi_cr2; // 绝对值SPIcr2
    uint16_t abs_spi_dma_tx_[1] = {0xFFFF}; // 绝对值SPIDMA发送
    uint16_t abs_spi_dma_rx_[1]; // 绝对值SPIDMA接收
    Stm32SpiArbiter::SpiTask spi_task_; // SPI任务

    // 获取齿槽转矩补偿的采样间隔
    constexpr float getCoggingRatio()
    {
        return 1.0f / 3600.0f;
    }
};

#endif // __ENCODER_HPP
