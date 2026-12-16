#ifndef __STM32_GPIO_HPP
#define __STM32_GPIO_HPP

#include <gpio.h>

class Stm32Gpio
{
public:
    static const Stm32Gpio none; // 无

    // 初始化STM32GPIO实例
    Stm32Gpio()
        : port_(nullptr)
        , pin_mask_(0)
    {
    }
    // 初始化STM32GPIO实例，port 表示端口，pin 表示引脚
    Stm32Gpio(GPIO_TypeDef *port, uint16_t pin)
        : port_(port)
        , pin_mask_(pin)
    {
    }

    operator bool() const
    {
        return port_ && pin_mask_;
    }

    /**
     * @brief Configures the GPIO with the specified parameters.
     *
     * This can be done regardless of the current state of the GPIO.
     *
     * If any subscription is in place, it is not disabled by this function.
     */
    bool config(uint32_t mode, uint32_t pull, uint32_t speed = GPIO_SPEED_FREQ_LOW); // 配置，mode 表示模式，pull 表示上下拉，speed 表示速度

    // 写入，state 表示状态
    void write(bool state)
    {
        if (port_) {
            HAL_GPIO_WritePin(port_, pin_mask_, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
        }
    }

    // 读取
    bool read()
    {
        return port_ && (port_->IDR & pin_mask_);
    }

    /**
     * @brief Subscribes to external interrupts on the specified GPIO.
     *
     * Before calling this function the gpio should most likely be configured as
     * input (however this is not mandatory, the interrupt works in output mode
     * too).
     * Also you need to enable the EXTIx_IRQn interrupt vectors in the NVIC,
     * otherwise the subscription won't have any effect.
     *
     * Only one subscription is allowed per pin number. I.e. it is not possible
     * to set up a subscription for both PA0 and PB0 at the same time.
     *
     * This function is thread-safe with respect to all other public functions
     * of this class.
     *
     * Returns true if the subscription was set up successfully or false otherwise.
     */
    bool subscribe(bool rising_edge, bool falling_edge, void (*callback)(void *),
                   void *ctx); // 订阅，回调函数，rising_edge 表示上升沿边沿，falling_edge 表示下降沿边沿，ctx 表示调用方传递的上下文

    /**
     * @brief Unsubscribes from external interrupt on the specified GPIO.
     *
     * If no subscription was active for this GPIO, calling this function has no
     * effect.
     *
     * This function is thread-safe with respect to all other public functions
     * of this class, however it must not be called from an interrupt routine
     * running at a higher priority than the interrupt that is being unsubscribed.
     *
     * After this function returns the callback given to subscribe() will no
     * longer be invoked.
     */
    void unsubscribe(); // 取消订阅

    // 获取引脚编号
    uint16_t get_pin_number()
    {
        uint16_t pin_number = 0; // 引脚编号
        uint16_t pin_mask = pin_mask_ >> 1; // 引脚掩码
        while (pin_mask) {
            pin_mask >>= 1;
            pin_number++;
        }
        return pin_number;
    }

    GPIO_TypeDef *port_; // 端口
    // 引脚掩码
    uint16_t pin_mask_; // TODO: store pin_number_ instead of pin_mask_
};

#endif // __STM32_GPIO_HPP
