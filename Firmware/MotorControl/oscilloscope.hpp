#ifndef __OSCILLOSCOPE_HPP
#define __OSCILLOSCOPE_HPP

#include <autogen/interfaces.hpp>

// if you use the oscilloscope feature you can bump up this value
#define OSCILLOSCOPE_SIZE 4096 // 示波器大小

class Oscilloscope : public ODriveIntf::OscilloscopeIntf
{
public:
    // 初始化示波器实例，trigger_src 表示通过端点调用设备上的无参数函数的信号来源，trigger_threshold 表示触发阈值
    // data_src 表示数据的信号来源
    Oscilloscope(float *trigger_src, float trigger_threshold, float **data_src)
        : trigger_src_(trigger_src)
        , trigger_threshold_(trigger_threshold)
        , data_src_(data_src)
    {
    }

    // 获取数值，index 表示索引
    float get_val(uint32_t index) override
    {
        return index < OSCILLOSCOPE_SIZE ? data_[index] : NAN;
    }

    void update(); // 根据触发条件将输入值写入采样缓冲区

    const uint32_t size_ = OSCILLOSCOPE_SIZE; // 大小
    const float *trigger_src_; // 通过端点调用设备上的无参数函数的信号来源
    const float trigger_threshold_; // 触发阈值
    float *const *data_src_; // 数据的信号来源

    float data_[OSCILLOSCOPE_SIZE] = {0}; // 数据
    size_t pos_ = 0; // 位置
    bool ready_ = false; // 就绪
    bool capturing_ = false; // 捕获中
};

#endif // __OSCILLOSCOPE_HPP