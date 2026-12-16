/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __LOW_LEVEL_H
#define __LOW_LEVEL_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <cmsis_os.h>
#include <stdbool.h>
#include <adc.h>

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
#define ADC_CHANNEL_COUNT 16 // ADC通道计数
extern const float adc_full_scale; // ADC全部比例
extern const float adc_ref_voltage; // ADC参考电压
/* Exported variables --------------------------------------------------------*/
extern float vbus_voltage; // 直流母线电压
extern float ibus_; // 母线电流
extern bool brake_resistor_armed; // 制动电阻器已使能
extern bool brake_resistor_saturated; // 制动电阻器已饱和
extern float brake_resistor_current; // 制动电阻器电流
extern uint16_t adc_measurements_[ADC_CHANNEL_COUNT]; // ADC测量结果
extern osThreadId analog_thread; // 模拟量线程
extern const uint32_t stack_size_analog_thread; // 栈大小模拟量线程
/* Exported macro ------------------------------------------------------------*/
/* Exported functions --------------------------------------------------------*/

void safety_critical_arm_brake_resistor(); // 在临界区内启用制动电阻输出
void safety_critical_disarm_brake_resistor(); // 安全关闭制动电阻输出
void safety_critical_apply_brake_resistor_timings(uint32_t low_off,
                                                  uint32_t high_on); // 将制动电阻的开关时刻写入定时器，low_off 表示低关闭，high_on 表示高处理

// called from STM platform code
extern "C" {
void vbus_sense_adc_cb(uint32_t adc_value); // 母线检测ADC回调，adc_value 为ADC值
void pwm_in_cb(TIM_HandleTypeDef *htim); // PWMin回调，htim 表示定时器外设句柄
}

// Initalisation
void start_adc_pwm(); // 启动ADCPWM
void start_pwm(TIM_HandleTypeDef *htim); // 启动PWM，htim 表示定时器外设句柄
// 同步定时器，htim_a 表示定时器句柄a，htim_b 表示定时器句柄b
void sync_timers(TIM_HandleTypeDef *htim_a, TIM_HandleTypeDef *htim_b,
                 // TIM_CLOCKSOURCE_ITRx 表示定时器时钟源迭代器接收，count_offset 表示计数偏移
                 uint16_t TIM_CLOCKSOURCE_ITRx, uint16_t count_offset,
                 // 定时器句柄refbase
                 TIM_HandleTypeDef *htim_refbase = nullptr);
void start_general_purpose_adc(); // 启动通用用途ADC
void pwm_in_init(); // PWMin初始化
void start_analog_thread(); // 启动模拟量线程

// ADC getters
uint16_t channel_from_gpio(Stm32Gpio gpio); // 查找引脚对应的ADC通道，gpio 表示本次操作使用的GPIO引脚
float get_adc_voltage(Stm32Gpio gpio); // 将ADC采样值换算为引脚电压，gpio 表示本次操作使用的GPIO引脚
float get_adc_relative_voltage(Stm32Gpio gpio); // 读取相对于ADC满量程的电压比例，gpio 表示本次操作使用的GPIO引脚
float get_adc_relative_voltage_ch(uint16_t channel); // 获取ADC相对电压通道，channel 表示通道

void update_brake_current(); // 更新制动电流

#ifdef __cplusplus
}
#endif

#endif //__LOW_LEVEL_H
