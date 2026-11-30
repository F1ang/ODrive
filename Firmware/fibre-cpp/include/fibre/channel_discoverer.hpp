#ifndef __FIBRE_CHANNEL_DISCOVERER
#define __FIBRE_CHANNEL_DISCOVERER

#include "async_stream.hpp"
#include <fibre/callback.hpp>
#include <fibre/status.hpp>

namespace fibre {

struct ChannelDiscoveryResult {
    Status status; // 状态
    AsyncStreamSource* rx_channel; // 接收通道
    AsyncStreamSink* tx_channel; // 发送通道
    size_t mtu; // 最大传输单元
};

struct ChannelDiscoveryContext {};

class Domain; // defined in fibre.hpp

class ChannelDiscoverer {
public:
    // TODO: maybe we should remove "handle" because a discovery can also be
    // uniquely identified by domain.
    // 启动通道发现
    virtual void start_channel_discovery(
        // 通信域
        Domain* domain,
        // specs 表示描述，specs_len 表示描述长度
        const char* specs, size_t specs_len,
        // 句柄
        ChannelDiscoveryContext** handle) = 0;
    virtual int stop_channel_discovery(ChannelDiscoveryContext* handle) = 0; // 停止通道发现，handle 表示句柄

protected:
    // 尝试解析键，begin 表示起点，end 表示结束，key 表示键，val_begin 表示值文本的起始位置
    // val_end 表示值文本的尾后位置
    bool try_parse_key(const char* begin, const char* end, const char* key, const char** val_begin, const char** val_end);
    bool try_parse_key(const char* begin, const char* end, const char* key, int* val); // 尝试解析键，begin 表示起点，end 表示结束，key 表示键，val 表示数值
};

}

#endif // __FIBRE_CHANNEL_DISCOVERER