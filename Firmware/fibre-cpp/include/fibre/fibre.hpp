#ifndef __FIBRE_HPP
#define __FIBRE_HPP

#include <fibre/callback.hpp>
#include <fibre/bufptr.hpp>
#include <fibre/cpp_utils.hpp>
#include <fibre/event_loop.hpp>
#include <fibre/channel_discoverer.hpp>
#include <string>
#include <memory>

#if FIBRE_ENABLE_LIBUSB_BACKEND
#include "../../platform_support/libusb_transport.hpp"
#endif

#if FIBRE_ENABLE_TCP_CLIENT_BACKEND
#include "../../platform_support/posix_tcp_backend.hpp"
#endif

namespace fibre {

struct CallBuffers {
    Status status; // 状态
    cbufptr_t tx_buf; // 待发送数据缓冲区
    bufptr_t rx_buf; // 接收数据缓冲区
};

struct CallBufferRelease {
    Status status; // 状态
    const uint8_t* tx_end; // 发送区间的尾后位置
    uint8_t* rx_end; // 接收区间的尾后位置
};

struct Function {
    virtual std::optional<CallBufferRelease>
    // 调用
    call(void**, CallBuffers, Callback<std::optional<CallBuffers>, CallBufferRelease>) = 0;
};

struct Object;
struct Interface;
class Domain;

template<typename T>
struct StaticBackend {
    std::string name; // 名称
    T impl; // 实现
};

struct Context {
    size_t n_domains = 0; // n通信域
    EventLoop* event_loop; // 负责分派异步事件的循环

    std::tuple<
#if FIBRE_ENABLE_LIBUSB_BACKEND
        LibusbDiscoverer
#endif
#if FIBRE_ENABLE_LIBUSB_BACKEND && FIBRE_ENABLE_TCP_CLIENT_BACKEND
        , // TODO: find a less awkward way to do this
#endif
#if FIBRE_ENABLE_TCP_CLIENT_BACKEND
        PosixTcpClientBackend
#endif
#if FIBRE_ENABLE_TCP_CLIENT_BACKEND && FIBRE_ENABLE_TCP_SERVER_BACKEND
        , // TODO: find a less awkward way to do this
#endif
#if FIBRE_ENABLE_TCP_SERVER_BACKEND
        PosixTcpServerBackend
#endif
    // 静态后端
    > static_backends;

#if FIBRE_ALLOW_HEAP
    std::unordered_map<std::string, ChannelDiscoverer*> discoverers; // 发现器
#endif

    /**
     * @brief Creates a domain on which objects can subsequently be published
     * and discovered.
     * 
     * This potentially starts looking for channels on this domain.
     */
    Domain* create_domain(std::string specs); // 创建通信域，specs 表示描述
    void close_domain(Domain* domain); // 关闭通信域，domain 表示通信域

    void register_backend(std::string name, ChannelDiscoverer* backend); // 注册后端，name 表示名称，backend 表示后端
    void deregister_backend(std::string name); // 注销后端，name 表示名称
};

// TODO: don't declare these types here
struct LegacyProtocolPacketBased;
class LegacyObjectClient;
struct LegacyObject;

class Domain {
    friend struct Context;
public:
#if FIBRE_ENABLE_CLIENT
    // TODO: add interface argument
    // TODO: support multiple discovery instances
    void start_discovery(Callback<void, Object*, Interface*> on_found_object, Callback<void, Object*> on_lost_object); // 启动发现，on_found_object 表示发现远端对象时调用的回调，on_lost_object 表示远端对象断开时调用的回调
    void stop_discovery(); // 停止发现
#endif

    void add_channels(ChannelDiscoveryResult result); // 添加通道，result 表示操作结果

    Context* ctx; // 调用方传递的上下文
private:
#if FIBRE_ENABLE_CLIENT
    void on_found_root_object(LegacyObjectClient* obj_client, std::shared_ptr<LegacyObject> obj); // 发现远端根对象时调用的回调，obj_client 表示对象客户端，obj 表示对象
    void on_lost_root_object(LegacyObjectClient* obj_client, std::shared_ptr<LegacyObject> obj); // 远端根对象断开时调用的回调，obj_client 表示对象客户端，obj 表示对象
#endif
    void on_stopped(LegacyProtocolPacketBased* protocol, StreamStatus status); // 操作停止时调用的回调，protocol 表示协议，status 表示状态

#if FIBRE_ALLOW_HEAP
    std::unordered_map<std::string, fibre::ChannelDiscoveryContext*> channel_discovery_handles; // 通道发现句柄
#endif
#if FIBRE_ENABLE_CLIENT
    Callback<void, Object*, Interface*> on_found_object_; // 发现远端对象时调用的回调
    Callback<void, Object*> on_lost_object_; // 远端对象断开时调用的回调
    std::unordered_map<Object*, Interface*> root_objects_; // 根对象列表
#endif
};

/**
 * @brief Opens and initializes a Fibre context.
 * 
 * If FIBRE_ALLOW_HEAP=0 only one Fibre context can be open at a time.
 * 
 * @returns: A non-null pointer on success, null otherwise.
 */
Context* open(EventLoop* event_loop); // 打开，event_loop 表示负责分派异步事件的循环

void close(Context*); // 关闭

/**
 * @brief Launches an event loop on the current thread.
 * 
 * This function returns when the event loop becomes empty.
 * 
 * If FIBRE_ALLOW_HEAP=0 only one event loop can be running at a time.
 * 
 * This function returns false if Fibre was compiled with
 * FIBRE_ENABLE_EVENT_LOOP=0.
 * 
 * @param on_started: This function is the first event that is placed on the
 *        event loop. This function usually creates further events, for instance
 *        by calling open().
 * @returns: true if the event loop ran to completion. False if this function is
 *           not implemented on this operating system or if another error
 *           occurred.
 */
bool launch_event_loop(Callback<void, EventLoop*> on_started); // 启动事件循环，on_started 表示已启动时的回调

}

#endif // __FIBRE_HPP