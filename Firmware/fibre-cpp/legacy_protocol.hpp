#ifndef __FIBRE_LEGACY_PROTOCOL_HPP
#define __FIBRE_LEGACY_PROTOCOL_HPP

#include <fibre/async_stream.hpp>

#ifdef FIBRE_ENABLE_CLIENT
#include "legacy_object_client.hpp"
#include <unordered_map>
#include <optional>
#include <queue>
#endif

namespace fibre {

// Default CRC-8 Polynomial: x^8 + x^5 + x^4 + x^2 + x + 1
// Can protect a 4 byte payload against toggling of up to 5 bits
//  source: https://users.ece.cmu.edu/~koopman/crc/index.html
constexpr uint8_t CANONICAL_CRC8_POLYNOMIAL = 0x37; // 标准CRC8多项式
constexpr uint8_t CANONICAL_CRC8_INIT = 0x42; // 标准CRC8初始化

// Default CRC-16 Polynomial: 0x9eb2 x^16 + x^13 + x^12 + x^11 + x^10 + x^8 + x^6 + x^5 + x^2 + 1
// Can protect a 135 byte payload against toggling of up to 5 bits
//  source: https://users.ece.cmu.edu/~koopman/crc/index.html
// Also known as CRC-16-DNP
constexpr uint16_t CANONICAL_CRC16_POLYNOMIAL = 0x3d65; // 标准CRC16多项式
constexpr uint16_t CANONICAL_CRC16_INIT = 0x1337; // 标准CRC16初始化

constexpr uint8_t CANONICAL_PREFIX = 0xAA; // 标准前缀

constexpr uint16_t PROTOCOL_VERSION = 1; // 协议版本


class PacketWrapper : public AsyncStreamSink {
public:
    // 初始化数据包包装器实例，tx_channel 表示发送通道
    PacketWrapper(AsyncStreamSink* tx_channel)
        : tx_channel_(tx_channel) {}

    void start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) final; // 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_write(TransferHandle transfer_handle) final; // 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄

private:
    void complete(WriteResult result); // 完成，result 表示操作结果

    AsyncStreamSink* tx_channel_; // 发送通道
    TransferHandle inner_transfer_handle_; // 内层传输句柄
    uint8_t header_buf_[3]; // 头部缓冲区
    uint8_t trailer_buf_[2]; // 尾部缓冲区
    const uint8_t* expected_tx_end_; // 预期发送结束
    cbufptr_t payload_buf_ = {nullptr, nullptr}; // 有效载荷缓冲区
    Callback<void, WriteResult> completer_; // 完成回调

    enum {
        kStateIdle, // k状态空闲
        kStateCancelling, // k状态正在取消
        kStateSendingHeader, // k状态发送中头部
        kStateSendingPayload, // k状态发送中有效载荷
        kStateSendingTrailer // k状态发送中尾部
    // 状态
    } state_ = kStateIdle;
};


class PacketUnwrapper : public AsyncStreamSource {
public:
    // 初始化数据包解包器实例，rx_channel 表示接收通道
    PacketUnwrapper(AsyncStreamSource* rx_channel)
        : rx_channel_(rx_channel) {}

    void start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) final; // 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_read(TransferHandle transfer_handle) final; // 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄

private:
    void complete(ReadResult result); // 完成，result 表示操作结果

    AsyncStreamSource* rx_channel_; // 接收通道
    TransferHandle inner_transfer_handle_; // 内层传输句柄
    uint8_t rx_buf_[3]; // 接收数据缓冲区
    uint8_t* expected_rx_end_; // 预期接收结束
    size_t payload_length_ = 0; // 有效载荷长度
    bufptr_t payload_buf_ = {nullptr, nullptr}; // 有效载荷缓冲区
    Callback<void, ReadResult> completer_; // 完成回调

    enum {
        kStateIdle, // k状态空闲
        kStateCancelling, // k状态正在取消
        kStateReceivingHeader, // k状态接收中头部
        kStateReceivingPayload, // k状态接收中有效载荷
        kStateReceivingTrailer // k状态接收中尾部
    // 状态
    } state_ = kStateIdle;
};


struct LegacyProtocolPacketBased {
public:
    // 初始化旧版协议数据包Based实例，rx_channel 表示接收通道，tx_channel 表示发送通道
    // tx_mtu 表示发送最大传输单元
    LegacyProtocolPacketBased(AsyncStreamSource* rx_channel, AsyncStreamSink* tx_channel, size_t tx_mtu)
        : rx_channel_(rx_channel), tx_channel_(tx_channel), tx_mtu_(std::min(tx_mtu, sizeof(tx_buf_))) {}

    AsyncStreamSource* rx_channel_ = nullptr; // 接收通道
    AsyncStreamSink* tx_channel_ = nullptr; // 发送通道
    size_t tx_mtu_; // 发送最大传输单元
    uint8_t tx_buf_[128]; // 待发送数据缓冲区
    uint8_t rx_buf_[128]; // 接收数据缓冲区

    TransferHandle tx_handle_ = 0; // 发送句柄 | non-zero while a TX operation is in progress
    uint8_t* rx_end_ = nullptr; // 接收区间的尾后位置 | non-zero if an RX operation has finished but wasn't handled yet because the TX channel was busy
    StreamStatus rx_status_ = kStreamOk; // 接收状态 | non-ok if the RX process was terminated permanently.
                                         // This signals to the TX process that it should close
                                         // the protocol instance at the next possible instant.
    
    Callback<void, LegacyProtocolPacketBased*, StreamStatus> on_stopped_ = nullptr; // 操作停止时调用的回调

#if FIBRE_ENABLE_CLIENT
    // 启动端点操作，endpoint_id 表示通信端点编号，tx_buf 表示待发送数据缓冲区，rx_buf 表示接收数据缓冲区
    // handle 表示句柄，callback 表示回调函数
    void start_endpoint_operation(uint16_t endpoint_id, cbufptr_t tx_buf, bufptr_t rx_buf, EndpointOperationHandle* handle, Callback<void, EndpointOperationResult> callback);
    void cancel_endpoint_operation(EndpointOperationHandle handle); // 取消端点操作，handle 表示句柄

    LegacyObjectClient client_{this}; // 客户端
#endif

#if FIBRE_ENABLE_CLIENT
    // 启动旧版协议，on_found_root_object 表示发现远端根对象时调用的回调
    // on_lost_root_object 表示远端根对象断开时调用的回调，on_stopped 表示操作停止时调用的回调
    void start(Callback<void, LegacyObjectClient*, std::shared_ptr<LegacyObject>> on_found_root_object, Callback<void, LegacyObjectClient*, std::shared_ptr<LegacyObject>> on_lost_root_object, Callback<void, LegacyProtocolPacketBased*, StreamStatus> on_stopped);
#else
    void start(Callback<void, LegacyProtocolPacketBased*, StreamStatus> on_stopped); // 启动旧版协议，on_stopped 表示操作停止时调用的回调
#endif

private:

#if FIBRE_ENABLE_CLIENT
    struct EndpointOperation {
        uint16_t seqno; // 序列号
        uint16_t endpoint_id; // 通信端点编号
        cbufptr_t tx_buf; // 待发送数据缓冲区
        bool tx_done; // 发送完成
        bufptr_t rx_buf; // 接收数据缓冲区
        bool rx_done; // 接收完成
        Callback<void, EndpointOperationResult> callback; // 回调函数
    };

    void start_endpoint_operation(EndpointOperation op); // 启动端点操作，op 表示操作

    uint16_t outbound_seq_no_ = 0; // 出站序号无
    std::vector<EndpointOperation> pending_operations_; // 待处理操作 | operations that are waiting for TX
    EndpointOperationHandle transmitting_op_ = 0; // 正在发送操作 | operation that is in TX
    std::unordered_map<uint16_t, EndpointOperation> expected_acks_; // 预期确认列表 | operations that are waiting for RX
#endif

    void on_write_finished(WriteResult result); // 写入已完成时的回调，result 表示操作结果
    void on_read_finished(ReadResult result); // 读取已完成时的回调，result 表示操作结果
    void on_rx_closed(StreamStatus status); // 接收已关闭时的回调，status 表示状态
    void on_rx_tx_closed(StreamStatus status); // 接收发送已关闭时的回调，status 表示状态
};


struct LegacyProtocolStreamBased {
public:
    // 初始化旧版协议数据流Based实例，rx_channel 表示接收通道，tx_channel 表示发送通道
    LegacyProtocolStreamBased(AsyncStreamSource* rx_channel, AsyncStreamSink* tx_channel)
        : unwrapper_(rx_channel), wrapper_(tx_channel) {}


#if FIBRE_ENABLE_CLIENT
    // 启动旧版协议，on_found_root_object 表示发现远端根对象时调用的回调
    // on_lost_root_object 表示远端根对象断开时调用的回调，on_stopped 表示操作停止时调用的回调
    void start(Callback<void, LegacyObjectClient*, std::shared_ptr<LegacyObject>> on_found_root_object, Callback<void, LegacyObjectClient*, std::shared_ptr<LegacyObject>> on_lost_root_object, Callback<void, LegacyProtocolPacketBased*, StreamStatus> on_stopped) {
        inner_protocol_.start(on_found_root_object, on_lost_root_object, on_stopped);
    }
#else
    // 启动旧版协议，on_stopped 表示操作停止时调用的回调
    void start(Callback<void, LegacyProtocolPacketBased*, StreamStatus> on_stopped) { inner_protocol_.start(on_stopped); }
#endif

private:
    PacketUnwrapper unwrapper_; // 解包器
    PacketWrapper wrapper_; // 包装器
    LegacyProtocolPacketBased inner_protocol_{&unwrapper_, &wrapper_, 127}; // 内层协议
};

}

#endif // __FIBRE_LEGACY_PROTOCOL_HPP
