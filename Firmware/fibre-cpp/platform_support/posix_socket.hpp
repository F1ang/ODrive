#ifndef __FIBRE_POSIX_SOCKET_HPP
#define __FIBRE_POSIX_SOCKET_HPP

#include <fibre/event_loop.hpp>
#include <netinet/in.h>
#include <string>
#include <fibre/cpp_utils.hpp>
#include <fibre/bufptr.hpp>
#include <fibre/async_stream.hpp>

namespace fibre {


#if defined(__linux__)
//using PosixSocketWorker = LinuxWorker; // TODO: rename to EPollWorker or LinuxEPollWorker
using socket_id_t = int;
#elif defined(_WIN32) || defined(_WIN64)
//using PosixSocketWorker = PosixPollWorker;
using socket_id_t = SOCKET;
#else
//using PosixSocketWorker = KQueueWorker;
using socket_id_t = int;
#endif

#if defined(_Win32) || defined(_Win64)
#define IS_INVALID_SOCKET(socket_id)    (socket_id == INVALID_SOCKET)  // 是否无效套接字
#else
#define INVALID_SOCKET (-1)  // 无效套接字
#define IS_INVALID_SOCKET(socket_id)    (socket_id < 0)  // 是否无效套接字
#endif

struct AddressResolutionContext;
struct ConnectionContext;

/**
 * @brief Starts resolving a hostname (such as www.google.com) to one or
 * multiple IP addresses.
 * 
 * If available, both IPv4 and IPv6 addresses are returned.
 * 
 * @param passive: If false, the returned address will be suitable for use with
 *        connect(2), sendto(2), or sendmsg(2).
 * @param callback: Invoked for every address that is found. Invoked with null
 *        if no more addresses are available, including in case of an error or
 *        cancellation.
 * 
 * @returns: false if the lookup could not be started. `callback` will not be
 *           called.
 */
// 启动解析地址，event_loop 表示负责分派异步事件的循环
bool start_resolving_address(EventLoop* event_loop,
    // address 表示地址，passive 表示被动
    std::tuple<std::string, int> address, bool passive,
    // 句柄
    AddressResolutionContext** handle,
    // 回调函数
    Callback<void, std::optional<cbufptr_t>> callback);

/**
 * @brief Cancels the ongoing address resolution.
 * 
 * The cancellation is complete once the associated callback is invoked with
 * null.
 */
void cancel_resolving_address(AddressResolutionContext* handle); // 取消解析地址，handle 表示句柄

/**
 * @brief Starts connecting to the specified address
 * 
 * @param addr: The address to connect to. Usually this buffer contains an
 *        address of the type `struct sockaddr`. The family parameter of this
 *        address will be passed as 1st argument to socket().
 * @param type: Will be passed as 2nd argument to socket(). Can be for
 *        instance SOCK_DGRAM or SOCKET_STREAM.
 * @param protocol: Will be passed as 3rd argument to socket(). Can be for
 *        instance IPPROTO_UDP or IPPROTO_TCP.
 * @param on_connected: Called when the connection attempt succeeds or fails.
 *        If the connection was established, the socket ID is passed to the
 *        callback. This socket ID will only be valid for the duration of the
 *        callback and must be duplicated (dup) if the application intends to
 *        keep using it.
 *        If the connection failed, std::nullopt is passed.
 */
// 启动连接中，event_loop 表示负责分派异步事件的循环，addr 表示地址，type 表示类型，protocol 表示协议
// ctx 表示调用方传递的上下文，on_connected 表示连接建立时调用的回调
bool start_connecting(EventLoop* event_loop, cbufptr_t addr, int type, int protocol, ConnectionContext** ctx, Callback<void, std::optional<socket_id_t>> on_connected);
void stop_connecting(ConnectionContext* ctx); // 停止连接中，ctx 表示调用方传递的上下文

/**
 * @brief Starts listening and accepting connections on the specified local
 * address.
 *
 * @param addr: The local address to listen on. Usually this buffer contains an
 *        address of the type `struct sockaddr`. The family parameter of this
 *        address will be passed as 1st argument to socket().
 * @param type: Will be passed as 2nd argument to socket(). Can be for
 *        instance SOCK_DGRAM or SOCKET_STREAM.
 * @param protocol: Will be passed as 3rd argument to socket(). Can be for
 *        instance IPPROTO_UDP or IPPROTO_TCP.
 * @param on_connected: Called for every connection that is accepted. The new
 *        socket ID is passed to the callback. This socket ID will only be valid
 *        for the duration of the callback and must be duplicated (dup) if the
 *        application intends to keep using it.
 *        If the attempt to listen fails permanently or is cancelled,
 *        std::nullopt is passed.
 */
// 启动监听，event_loop 表示负责分派异步事件的循环，addr 表示地址，type 表示类型，protocol 表示协议
// ctx 表示调用方传递的上下文，on_connected 表示连接建立时调用的回调
bool start_listening(EventLoop* event_loop, cbufptr_t addr, int type, int protocol, ConnectionContext** ctx, Callback<void, std::optional<socket_id_t>> on_connected);
void stop_listening(ConnectionContext* ctx); // 停止监听，ctx 表示调用方传递的上下文

/**
 * @brief AsyncStreamSource and AsyncStreamSink based on a Posix or WinSock
 * socket ID.
 * 
 * Note: To make this work on Windows, a "poll"-based worker must be implemented.
 */
class PosixSocket final : public AsyncStreamSource, public AsyncStreamSink {
public:
    /**
     * @brief Initializes the object with the given socket ID.
     * 
     * The socket must be bound to a local address before this function is
     * called.
     * 
     * @param socket_id: For Unix-like systems this should be a file descriptor,
     *        for Windows this should be a Windows Socket ID (as returned by
     *        socket()).
     *        The socket must be in non-blocking mode (opened with O_NONBLOCK).
     *        The socket will internally be duplicated using dup() so it can be
     *        closed after this call.
     */
    bool init(EventLoop* event_loop, socket_id_t socket_id); // 初始化posix套接字，event_loop 表示负责分派异步事件的循环，socket_id 表示套接字标识符

    /**
     * @brief Deinits a socket that was initialized with init().
     */
    bool deinit(); // 反初始化

    void start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) final; // 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_read(TransferHandle transfer_handle) final; // 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄

    void start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) final; // 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_write(TransferHandle transfer_handle) final; // 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄

    /**
     * @brief Returns the remote address of this socket.
     * 
     * For connectionless sockets this is origin of the most recently received
     * data and it is only valid from the moment something was actually received.
     * 
     * For connection-oriented sockets this address is valid as soon as the
     * socket is initialized.
     */
    // 获取remote地址
    struct sockaddr_storage get_remote_address() const { return remote_addr_; }

private:
    std::optional<ReadResult> read_sync(bufptr_t buffer); // 读取同步，buffer 表示缓冲区
    std::optional<WriteResult> write_sync(cbufptr_t buffer); // 写入同步，buffer 表示缓冲区
    void update_subscription(); // 更新订阅
    void on_event(uint32_t mask); // 事件时的回调，mask 表示位掩码或筛选掩码

    int socket_id_ = INVALID_SOCKET; // 套接字标识符
    EventLoop* event_loop_ = nullptr; // 负责分派异步事件的循环
    struct sockaddr_storage remote_addr_ = {0}; // remote地址 | updated after each RX event
    uint32_t mask_ = 0; // 位掩码或筛选掩码 | current event subscription mask
    bufptr_t rx_buf_{}; // 接收数据缓冲区 | valid while there is an RX request pending
    cbufptr_t tx_buf_{}; // 待发送数据缓冲区 | valid while there is a TX request pending
    Callback<void, ReadResult> rx_callback_; // 接收回调函数 | valid while there is an RX request pending
    Callback<void, WriteResult> tx_callback_; // 发送回调函数 | valid while there is a TX request pending
};

}

#include <iostream>

namespace std {
std::ostream& operator<<(std::ostream& stream, const struct sockaddr_storage& val); // 执行operator，stream 表示数据流，val 表示数值
}

#endif // __FIBRE_POSIX_SOCKET_HPP