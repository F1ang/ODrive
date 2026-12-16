#pragma once

#include <algorithm>
template <class T> class Timer
{
public:
    // 设置超时，timeout 表示超时
    void setTimeout(const T timeout)
    {
        timeout_ = timeout;
    }

    // 递增值
    void setIncrement(const T increment)
    {
        increment_ = increment;
    }

    // 启动定时器
    void start()
    {
        running_ = true;
    }

    // 停止定时器
    void stop()
    {
        running_ = false;
    }

    // If the timer is started, increment the timer
    // 更新定时器状态
    void update()
    {
        if (running_)
            timer_ = std::min<T>(timer_ + increment_, timeout_);
    }

    // 复位定时器状态
    void reset()
    {
        timer_ = static_cast<T>(0);
    }

    // 已过期
    bool expired()
    {
        return timer_ >= timeout_;
    }

private:
    T timer_ = static_cast<T>(0); // 定时器 | Current state
    T timeout_ = static_cast<T>(0); // 超时 | Time to count
    T increment_ = static_cast<T>(0); // 递增 | Amount to increment each time update() is called
    bool running_ = false; // 运行中 | update() only increments if runing_ is true
};
