
#include "oscilloscope.hpp"

// if you use the oscilloscope feature you can bump up this value
#define OSCILLOSCOPE_SIZE 4096  // 示波器大小

// 根据触发条件将输入值写入采样缓冲区
void Oscilloscope::update() {
    float trigger_data = trigger_src_ ? *trigger_src_ : 0.0f; // 触发数据
    float trigger_threshold = trigger_threshold_; // 触发阈值
    float sample_data = data_src_ ? **data_src_ : 0.0f; // 采样数据

    if (trigger_data < trigger_threshold) {
        ready_ = true;
    }
    if (ready_ && trigger_data >= trigger_threshold) {
        capturing_ = true;
        ready_ = false;
    }
    if (capturing_) {
        if (pos_ < OSCILLOSCOPE_SIZE) {
            data_[pos_++] = sample_data;
        } else {
            pos_ = 0;
            capturing_ = false;
        }
    }
}
