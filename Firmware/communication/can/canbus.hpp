#ifndef __CANBUS_HPP
#define __CANBUS_HPP

#include "can_helpers.hpp"
#include <variant>

struct MsgIdFilterSpecs {
    std::variant<uint16_t, uint32_t> id; // 标识符
    uint32_t mask; // 位掩码或筛选掩码
};

class CanBusBase
{
public:
    typedef void (*on_can_message_cb_t)(void *ctx, const can_Message_t &message); // ctx 表示调用方传递的上下文，message 表示消息
    struct CanSubscription {
    };

    /**
     * @brief Sends the specified CAN message.
     *
     * @returns: true on success or false otherwise (e.g. if the send queue is
     * full).
     */
    virtual bool send_message(const can_Message_t &message) = 0; // 发送消息，message 表示消息

    /**
     * @brief Registers a callback that will be invoked for every incoming CAN
     * message that matches the filter.
     *
     * @param handle: On success this handle is set to an opaque pointer that
     *        can be used to cancel the subscription.
     *
     * @returns: true on success or false otherwise (e.g. if the maximum number
     * of subscriptions has been reached).
     */
    virtual bool
        subscribe(const MsgIdFilterSpecs &filter, on_can_message_cb_t callback, void *ctx,
                  CanSubscription **handle) = 0; // 订阅，filter 表示过滤条件，callback 表示回调函数，ctx 表示调用方传递的上下文，handle 表示句柄

    /**
     * @brief Deregisters a callback that was previously registered with subscribe().
     */
    virtual bool unsubscribe(CanSubscription *handle) = 0; // 取消订阅，handle 表示句柄
};

#endif // __CANBUS_HPP