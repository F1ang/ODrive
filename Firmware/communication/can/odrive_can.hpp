#ifndef __ODRIVE_CAN_HPP
#define __ODRIVE_CAN_HPP

#include <cmsis_os.h>

#include "canbus.hpp"
#include "can_simple.hpp"
#include <autogen/interfaces.hpp>

#define CAN_CLK_HZ (42000000) // CAN时钟Hz
#define CAN_CLK_MHZ (42) // CAN时钟MHz

// Anonymous enum for defining the most common CAN baud rates
enum {
    CAN_BAUD_125K = 125000, // CAN波特125K
    CAN_BAUD_250K = 250000, // CAN波特250K
    CAN_BAUD_500K = 500000, // CAN波特500K
    CAN_BAUD_1000K = 1000000, // CAN波特1000K
    CAN_BAUD_1M = 1000000 // CAN波特1M
};

class ODriveCAN : public CanBusBase, public ODriveIntf::CanIntf
{
public:
    struct Config_t {
        uint32_t baud_rate = CAN_BAUD_250K; // 总线波特率
        Protocol protocol = PROTOCOL_SIMPLE; // 协议

        ODriveCAN *parent = nullptr; // 父对象 | set in apply_config()
        // 设置总线波特率，value 表示新值
        void set_baud_rate(uint32_t value)
        {
            parent->set_baud_rate(value);
        }
    };

    // 初始化ODriveCAN实例
    ODriveCAN() {}

    bool apply_config(); // 应用当前模块的配置
    bool start_server(CAN_HandleTypeDef *handle); // 启动服务端，handle 表示句柄

    Error error_ = ERROR_NONE; // 错误

    Config_t config_; // 配置
    CANSimple can_simple_{this}; // CAN简单

    osThreadId thread_id_; // 线程标识符
    const uint32_t stack_size_ = 1024; // 栈大小 | Bytes

private:
    static const uint8_t kCanFifoNone = 0xff; // kCANFIFO无

    struct ODriveCanSubscription : CanSubscription {
        uint8_t fifo = kCanFifoNone; // 接收队列编号
        on_can_message_cb_t callback; // 回调函数
        void *ctx; // 调用方传递的上下文
    };

    bool reinit(); // 重新初始化
    void can_server_thread(); // CAN服务端线程
    bool set_baud_rate(uint32_t baud_rate); // 设置总线波特率，baud_rate 表示总线波特率
    void process_rx_fifo(uint32_t fifo); // 处理接收FIFO，fifo 表示接收队列编号
    bool send_message(const can_Message_t &message) final; // 发送消息，message 表示消息
    bool subscribe(const MsgIdFilterSpecs &filter, on_can_message_cb_t callback, void *ctx,
                   CanSubscription **handle) final; // 订阅，filter 表示过滤条件，callback 表示回调函数，ctx 表示调用方传递的上下文，handle 表示句柄
    bool unsubscribe(CanSubscription *handle) final; // 取消订阅，handle 表示句柄

    // Hardware supports at most 28 filters unless we do optimizations. For now
    // we don't need that many.
    std::array<ODriveCanSubscription, 8> subscriptions_; // 订阅列表
    CAN_HandleTypeDef *handle_ = nullptr; // 句柄
};

#endif // __ODRIVE_CAN_HPP
