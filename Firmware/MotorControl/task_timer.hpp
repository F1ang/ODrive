#ifndef __TASK_TIMER_HPP
#define __TASK_TIMER_HPP

#include <stdint.h>
#include <board.h>

#define MEASURE_START_TIME
#define MEASURE_END_TIME
#define MEASURE_LENGTH
#define MEASURE_MAX_LENGTH

// 采样定时器13
inline uint16_t sample_TIM13()
{
    constexpr uint16_t clocks_per_cnt = (uint16_t)((float)TIM_1_8_CLOCK_HZ / (float)TIM_APB1_CLOCK_HZ); // 时钟周期每计数
    return clocks_per_cnt * TIM13->CNT; // TODO: Use a hw_config
}

struct TaskTimer {
    uint32_t start_time_ = 0; // 启动时间
    uint32_t end_time_ = 0; // 结束时间
    uint32_t length_ = 0; // 长度
    uint32_t max_length_ = 0; // 最大长度

    static bool enabled; // 已启用

    // 启动任务定时器
    uint32_t start()
    {
        return sample_TIM13();
    }

    // 停止任务定时器，start_time 表示启动时间
    void stop(uint32_t start_time)
    {
        uint32_t end_time = sample_TIM13(); // 结束时间
        uint32_t length = end_time - start_time; // 长度

        if (enabled) {
#ifdef MEASURE_START_TIME
            start_time_ = start_time;
#endif
#ifdef MEASURE_END_TIME
            end_time_ = end_time;
#endif
#ifdef MEASURE_LENGTH
            length_ = length;
#endif
        }
#ifdef MEASURE_MAX_LENGTH
        max_length_ = std::max(max_length_, length);
#endif
    }
};

struct TaskTimerContext {
    TaskTimerContext(const TaskTimerContext &) = delete; // 初始化任务定时器上下文实例
    TaskTimerContext(const TaskTimerContext &&) = delete; // 初始化任务定时器上下文实例
    void operator=(const TaskTimerContext &) = delete;
    void operator=(const TaskTimerContext &&) = delete;
    // 初始化任务定时器上下文实例，timer 表示定时器
    TaskTimerContext(TaskTimer &timer)
        : timer_(timer)
        , start_time(timer.start())
    {
    }
    // 释放任务定时器上下文实例持有的资源
    ~TaskTimerContext()
    {
        timer_.stop(start_time);
    }

    TaskTimer &timer_; // 定时器
    uint32_t start_time; // 启动时间
    bool exit_ = false; // 退出
};

#define MEASURE_TIME(timer) for (TaskTimerContext __task_timer_ctx{timer}; !__task_timer_ctx.exit_; __task_timer_ctx.exit_ = true) // 测量时间

#endif // __TASK_TIMER_HPP