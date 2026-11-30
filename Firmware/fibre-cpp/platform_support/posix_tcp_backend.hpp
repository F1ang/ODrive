#ifndef __FIBRE_POSIX_TCP_BACKEND_HPP
#define __FIBRE_POSIX_TCP_BACKEND_HPP

#include <fibre/event_loop.hpp>
#include "posix_socket.hpp"
#include <fibre/channel_discoverer.hpp>
#include <string>
#include <netdb.h>

namespace fibre {

/**
 * TCP client and TCP server implementations are identical up to the function
 * that is used to convert an address to one or more connected socket IDs.
 * The client uses the posix function `connect` to do so, while the server uses
 * the posix functions `listen` and `accept`.
 */
class PosixTcpBackend : public ChannelDiscoverer {
public:
    bool init(EventLoop* event_loop); // 初始化posixtcp后端，event_loop 表示负责分派异步事件的循环
    bool deinit(); // 反初始化

    void start_channel_discovery(Domain* domain, const char* specs, size_t specs_len, ChannelDiscoveryContext** handle) final; // 启动通道发现，domain 表示通信域，specs 表示描述，specs_len 表示描述长度，handle 表示句柄
    int stop_channel_discovery(ChannelDiscoveryContext* handle) final; // 停止通道发现，handle 表示句柄

private:
    struct TcpChannelDiscoveryContext {
        PosixTcpBackend* parent; // 父对象
        std::tuple<std::string, int> address; // 地址
        Domain* domain; // 通信域
        AddressResolutionContext* addr_resolution_ctx; // 地址解析上下文
        ConnectionContext* connection_ctx; // 连接上下文
        float lookup_period = 1.0f; // 查询周期 | wait 1s for next address resolution

        struct AddrContext {
            std::vector<uint8_t> addr; // 地址
            ConnectionContext* connection_ctx; // 连接上下文
        };

        std::vector<AddrContext> known_addresses; // 已知地址列表
        void resolve_address(); // 解析地址
        void on_found_address(std::optional<cbufptr_t> addr); // 已发现地址时的回调，addr 表示地址
        void on_connected(std::optional<socket_id_t> socket_id); // 连接建立时调用的回调，socket_id 表示套接字标识符
        void on_disconnected(); // 已断开时的回调
    };

    // 启动建立连接，event_loop 表示负责分派异步事件的循环，addr 表示地址，type 表示类型，protocol 表示协议
    // ctx 表示调用方传递的上下文，on_connected 表示连接建立时调用的回调
    virtual bool start_opening_connections(EventLoop* event_loop, cbufptr_t addr, int type, int protocol, ConnectionContext** ctx, Callback<void, std::optional<socket_id_t>> on_connected) = 0;
    virtual void cancel_opening_connections(ConnectionContext* ctx) = 0; // 取消建立连接，ctx 表示调用方传递的上下文

    EventLoop* event_loop_ = nullptr; // 负责分派异步事件的循环
    size_t n_discoveries_ = 0; // n发现结果
};

class PosixTcpClientBackend : public PosixTcpBackend {
public:
    // 获取名称
    constexpr static const char* get_name() { return "tcp-client"; }

    // 启动建立连接，event_loop 表示负责分派异步事件的循环，addr 表示地址，type 表示类型，protocol 表示协议
    // ctx 表示调用方传递的上下文，on_connected 表示连接建立时调用的回调
    bool start_opening_connections(EventLoop* event_loop, cbufptr_t addr, int type, int protocol, ConnectionContext** ctx, Callback<void, std::optional<socket_id_t>> on_connected) final {
        return start_connecting(event_loop, addr, type, protocol, ctx, on_connected);
    }
    // 取消建立连接，ctx 表示调用方传递的上下文
    void cancel_opening_connections(ConnectionContext* ctx) final {
        stop_connecting(ctx);
    }
};

class PosixTcpServerBackend : public PosixTcpBackend {
public:
    // 获取名称
    constexpr static const char* get_name() { return "tcp-server"; }

    // 启动建立连接，event_loop 表示负责分派异步事件的循环，addr 表示地址，type 表示类型，protocol 表示协议
    // ctx 表示调用方传递的上下文，on_connected 表示连接建立时调用的回调
    bool start_opening_connections(EventLoop* event_loop, cbufptr_t addr, int type, int protocol, ConnectionContext** ctx, Callback<void, std::optional<socket_id_t>> on_connected) final {
        return start_listening(event_loop, addr, type, protocol, ctx, on_connected);
    }
    // 取消建立连接，ctx 表示调用方传递的上下文
    void cancel_opening_connections(ConnectionContext* ctx) final {
        stop_listening(ctx);
    }
};

}

#endif // __FIBRE_POSIX_TCP_BACKEND_HPP