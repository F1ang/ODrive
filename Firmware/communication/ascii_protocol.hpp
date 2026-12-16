#ifndef __ASCII_PROTOCOL_HPP
#define __ASCII_PROTOCOL_HPP

#include <fibre/async_stream.hpp>
#include <fibre/../../stream_utils.hpp>

#define MAX_LINE_LENGTH ((size_t)256) // 最大行长度

class AsciiProtocol
{
public:
    // 初始化ASCII协议实例，rx_channel 表示接收通道，tx_channel 表示发送通道
    AsciiProtocol(fibre::AsyncStreamSource *rx_channel, fibre::AsyncStreamSink *tx_channel)
        : rx_channel_(rx_channel)
        , sink_(*tx_channel)
    {
    }

    void start(); // 启动ASCII协议

private:
    void cmd_set_position(char *pStr, bool use_checksum); // 命令设置位置，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_set_position_wl(char *pStr, bool use_checksum); // 命令设置位置wl，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_set_velocity(char *pStr, bool use_checksum); // 命令设置速度，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_set_torque(char *pStr, bool use_checksum); // 命令设置转矩，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_set_trapezoid_trajectory(char *pStr,
                                      bool use_checksum); // 命令设置梯形轨迹轨迹，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_get_feedback(char *pStr, bool use_checksum); // 命令获取反馈，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_help(char *pStr, bool use_checksum); // 命令帮助，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_info_dump(char *pStr, bool use_checksum); // 命令信息导出，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_system_ctrl(char *pStr, bool use_checksum); // 命令系统控制，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_read_property(char *pStr, bool use_checksum); // 命令读取属性，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_write_property(char *pStr, bool use_checksum); // 命令写入属性，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_update_axis_wdg(char *pStr, bool use_checksum); // 命令更新轴看门狗，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_unknown(char *pStr, bool use_checksum); // 命令未知，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和
    void cmd_encoder(char *pStr, bool use_checksum); // 命令编码器，pStr 表示待处理的字符串，use_checksum 表示是否启用校验和

    template <typename... TArgs>
    void respond(bool include_checksum, const char *fmt, TArgs &&...args); // 应答，include_checksum 表示包含校验和，fmt 表示格式
    void process_line(fibre::cbufptr_t buffer); // 处理行，buffer 表示缓冲区
    void on_write_finished(fibre::WriteResult result); // 写入已完成时的回调，result 表示操作结果
    void on_read_finished(fibre::ReadResult result); // 读取已完成时的回调，result 表示操作结果

    fibre::AsyncStreamSource *rx_channel_ = nullptr; // 接收通道
    uint8_t *rx_end_ =
        nullptr; // 接收区间的尾后位置 | non-zero if an RX operation has finished but wasn't handled yet because the TX channel was busy

    uint8_t rx_buf_[MAX_LINE_LENGTH]; // 接收数据缓冲区
    bool read_active_ = true; // 读取生效

    fibre::BufferedStreamSink<512> sink_; // 接收端
};

#endif // __ASCII_PROTOCOL_HPP
