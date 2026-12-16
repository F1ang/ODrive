#ifndef __PWM_INPUT_HPP
#define __PWM_INPUT_HPP

#include <tim.h>
#include <array>

class PwmInput
{
public:
    // 初始化PWM输入实例，htim 表示定时器外设句柄，gpios 为GPIO列表
    PwmInput(TIM_HandleTypeDef *htim, std::array<uint16_t, 4> gpios)
        : htim_(htim)
        , gpios_(gpios)
    {
    }

    void init(); // 初始化PWM输入
    void on_capture(); // 处理定时器输入捕获事件

private:
    void on_capture(int channel, uint32_t timestamp); // 处理定时器输入捕获事件，channel 表示通道

    TIM_HandleTypeDef *htim_; // 定时器外设句柄
    std::array<uint16_t, 4> gpios_; // GPIO列表
};

#endif // __PWM_INPUT_HPP