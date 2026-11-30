#ifndef __FIBRE_LINUX_EVENT_LOOP_HPP
#define __FIBRE_LINUX_EVENT_LOOP_HPP

//#include <thread>
#include <sys/epoll.h>
#include <unordered_map>
#include <vector>
#include <mutex>
//#include <algorithm>

#include <fibre/event_loop.hpp>

namespace fibre {

/**
 * @brief Event loop based on the Linux-specific `epoll()` infrastructure.
 * 
 * Thread safety: None of the public functions are thread-safe with respect to
 * each other. However they are thread safe with respect to the internal event
 * loop, that means register_event() and deregister_event() can be called from
 * within an event callback (which executes on the event loop thread), provided
 * those calls are properly synchronized with calls from other threads.
 */
class EpollEventLoop : public EventLoop {
public:

    /**
     * @brief Starts the event loop on the current thread and places the
     * specified start callback on the event queue.
     * 
     * The function returns when the event loop becomes empty or if a platform
     * error occurs.
     */
    bool start(Callback<void> on_started); // 启动epoll事件循环，on_started 表示已启动时的回调

    bool post(Callback<void> callback) final; // 将回调投递到事件循环的函数，callback 表示回调函数
    bool register_event(int fd, uint32_t events, Callback<void, uint32_t> callback) final; // 注册事件，fd 表示文件描述符，events 表示事件，callback 表示回调函数
    bool deregister_event(int fd) final; // 注销事件，fd 表示文件描述符
    struct EventLoopTimer* call_later(float delay, Callback<void> callback) final; // 调用延后，delay 表示延时，callback 表示回调函数
    bool cancel_timer(EventLoopTimer* timer) final; // 取消定时器，timer 表示定时器

private:
    struct EventContext {
        //int fd;
        // 回调函数
        Callback<void, uint32_t> callback;
    };

    void run_callbacks(uint32_t); // 运行回调列表

    int epoll_fd_ = -1; // epoll文件描述符
    int post_fd_ = -1; // post文件描述符
    unsigned int iterations_ = 0; // 迭代次数

    std::unordered_map<int, EventContext*> context_map_; // 上下文映射 | required to deregister callbacks

    static const size_t max_triggered_events_ = 16; // 最大已触发事件 | max number of events that can be handled per iteration
    int n_triggered_events_ = 0; // n已触发事件
    struct epoll_event triggered_events_[max_triggered_events_]; // 已触发事件

    // List of callbacks that were submitted through post().
    std::vector<Callback<void>> pending_callbacks_; // 待处理回调列表

    // Mutex to protect pending_callbacks_
    std::mutex pending_callbacks_mutex_; // 待处理回调列表互斥锁
};

}

#endif // __FIBRE_LINUX_EVENT_LOOP_HPP