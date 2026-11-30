
#include <fibre/fibre.hpp>
#include "logging.hpp"
#include <fibre/channel_discoverer.hpp>
#include "legacy_protocol.hpp"
#include "print_utils.hpp"
#include <memory>
#include <algorithm>
#include <array>

#if FIBRE_ALLOW_HEAP
#include <unordered_map>
#include <string>
#endif

DEFINE_LOG_TOPIC(FIBRE);
USE_LOG_TOPIC(FIBRE);

#if FIBRE_ENABLE_EVENT_LOOP
#  ifdef __linux__
#    include "platform_support/epoll_event_loop.hpp"
using EventLoopImpl = fibre::EpollEventLoop;
#  else
#    error "No event loop implementation available for this operating system."
#  endif
#endif

using namespace fibre;

struct DiscoveryContext {
};

#if FIBRE_ALLOW_HEAP

template<typename T>
// my分配
T* my_alloc() {
    return new T{};
}

template<typename T>
// my空闲，ctx 表示调用方传递的上下文
void my_free(T* ctx) {
    delete ctx;
}

#else

template<typename T>
struct TheInstance {
    static T instance; // 实例
    static bool in_use; // in使用
};

template<typename T> T TheInstance<T>::instance{}; // 实例
template<typename T> bool TheInstance<T>::in_use = false; // in使用

template<typename T>
// my分配
T* my_alloc() {
    if (!TheInstance<T>::in_use) {
        TheInstance<T>::in_use = true;
        return &TheInstance<T>::instance;
    } else {
        return nullptr;
    }
}

template<typename T>
// my空闲，ctx 表示调用方传递的上下文
void my_free(T* ctx) {
    if (ctx == &TheInstance<T>::instance) {
        TheInstance<T>::in_use = false;
    } else {
        FIBRE_LOG(E) << "bad instance";
    }
}

#endif

// 启动事件循环，on_started 表示已启动时的回调
bool fibre::launch_event_loop(Callback<void, EventLoop*> on_started) {
#if FIBRE_ENABLE_EVENT_LOOP
    // 负责分派异步事件的循环
    EventLoopImpl* event_loop = my_alloc<EventLoopImpl>(); // TODO: free
    return event_loop->start([&](){ on_started.invoke(event_loop); });
#else
    return false;
#endif
}

struct BackendInitializer {
    template<typename T>
    // 后端
    bool operator()(T& backend) {
        if (!backend.init(ctx->event_loop)) {
            return false;
        }
        ctx->register_backend(backend.get_name(), &backend);
        return true;
    }
    Context* ctx; // 调用方传递的上下文
};
struct BackendDeinitializer {
    template<typename T>
    // 后端
    bool operator()(T& backend) {
        ctx->deregister_backend(backend.get_name());
        return backend.deinit();
    }
    Context* ctx; // 调用方传递的上下文
};

template<typename ... T, size_t ... Is>
// 全部，args 表示参数
bool all(std::tuple<T...> args, std::index_sequence<Is...>) {
    std::array<bool, sizeof...(T)> arr = { std::get<Is>(args) ... }; // 自动重装载值
    // 数值
    return std::all_of(arr.begin(), arr.end(), [](bool val) { return val; });
}

template<typename ... T>
// 全部，args 表示参数
bool all(std::tuple<T...> args) {
    return all(args, std::make_index_sequence<sizeof...(T)>());
}

// 打开，event_loop 表示负责分派异步事件的循环
Context* fibre::open(EventLoop* event_loop) {
    Context* ctx = my_alloc<Context>(); // 调用方传递的上下文
    if (!ctx) {
        FIBRE_LOG(E) << "already opened";
        return nullptr;
    }

    ctx->event_loop = event_loop;
    // 静态后端正常
    auto static_backends_good = for_each_in_tuple(BackendInitializer{ctx},
            ctx->static_backends);

    if (!all(static_backends_good)) {
        // TODO: shutdown backends
        FIBRE_LOG(E) << "some backends failed to initialize";
        return nullptr;
    }

    return ctx;
}

// 关闭，ctx 表示调用方传递的上下文
void fibre::close(Context* ctx) {
    if (ctx->n_domains) {
        FIBRE_LOG(W) <<ctx->n_domains << " domains are still open";
    }

    for_each_in_tuple(BackendDeinitializer{ctx},
            ctx->static_backends);

    my_free<Context>(ctx);
}

#if FIBRE_ALLOW_HEAP
// 创建通信域，specs 表示描述
Domain* Context::create_domain(std::string specs) {
    FIBRE_LOG(D) << "creating domain with path \"" << specs << "\"";

    Domain* domain = new Domain(); // 通信域 | deleted in close_domain
    domain->ctx = this;

    std::string::iterator prev_delim = specs.begin(); // 上次分隔符
    while (prev_delim < specs.end()) {
        auto next_delim = std::find(prev_delim, specs.end(), ';'); // 下一项分隔符
        auto colon = std::find(prev_delim, next_delim, ':'); // 冒号
        auto colon_end = std::min(colon + 1, next_delim); // 冒号结束

        std::string name{prev_delim, colon}; // 名称
        auto it = discoverers.find(name); // 迭代器

        if (it == discoverers.end()) {
            FIBRE_LOG(W) << "transport layer \"" << name << "\" not implemented";
        } else {
            domain->channel_discovery_handles[name] = nullptr;
            it->second->start_channel_discovery(domain,
                    &*colon_end, next_delim - colon_end,
                    &domain->channel_discovery_handles[name]);
        }

        prev_delim = std::min(next_delim + 1, specs.end());
    }

    n_domains++;
    return domain;
}

// 关闭通信域，domain 表示通信域
void Context::close_domain(Domain* domain) {
    // 迭代器
    for (auto& it: domain->channel_discovery_handles) {
        discoverers[it.first]->stop_channel_discovery(it.second);
    }
    domain->channel_discovery_handles.clear();
    delete domain;
    n_domains--;
}

// 注册后端，name 表示名称，backend 表示后端
void Context::register_backend(std::string name, ChannelDiscoverer* backend) {
    if (discoverers.find(name) != discoverers.end()) {
        FIBRE_LOG(W) << "Discoverer " << name << " already registered";
        return; // TODO: report status
    }
    
    discoverers[name] = backend;
}

// 注销后端，name 表示名称
void Context::deregister_backend(std::string name) {
    auto it = discoverers.find(name); // 迭代器
    if (it == discoverers.end()) {
        FIBRE_LOG(W) << "Discoverer " << name << " not registered";
        return; // TODO: report status
    }
    
    discoverers.erase(it);
}
#endif

#if FIBRE_ENABLE_CLIENT
// 启动发现，on_found_object 表示发现远端对象时调用的回调，on_lost_object 表示远端对象断开时调用的回调
void Domain::start_discovery(Callback<void, Object*, Interface*> on_found_object, Callback<void, Object*> on_lost_object) {
    on_found_object_ = on_found_object;
    on_lost_object_ = on_lost_object;
    // 迭代器
    for (auto& it: root_objects_) {
        on_found_object_.invoke(it.first, it.second);
    }
}

// 停止发现
void Domain::stop_discovery() {
    auto on_lost_object = on_lost_object_; // 远端对象断开时调用的回调
    on_found_object_ = nullptr;
    on_lost_object_ = nullptr;
    // 迭代器
    for (auto& it: root_objects_) {
        on_lost_object.invoke(it.first);
    }
}
#endif

// 添加通道，result 表示操作结果
void Domain::add_channels(ChannelDiscoveryResult result) {
    FIBRE_LOG(D) << "found channels!";

    if (result.status != kFibreOk) {
        FIBRE_LOG(W) << "discoverer stopped";
        return;
    }

    if (!result.rx_channel || !result.tx_channel) {
        FIBRE_LOG(W) << "unidirectional operation not supported yet";
        return;
    }

#if FIBRE_ENABLE_CLIENT || FIBRE_ENABLE_SERVER
    // Deleted during on_stopped()
    auto protocol = new fibre::LegacyProtocolPacketBased(result.rx_channel, result.tx_channel, result.mtu); // 协议
#if FIBRE_ENABLE_CLIENT
    protocol->start(MEMBER_CB(this, on_found_root_object), MEMBER_CB(this, on_lost_root_object), MEMBER_CB(this, on_stopped));
#else
    protocol->start(MEMBER_CB(this, on_stopped));
#endif
#endif
}

#if FIBRE_ENABLE_CLIENT
// 发现远端根对象时调用的回调，obj_client 表示对象客户端，obj 表示对象
void Domain::on_found_root_object(LegacyObjectClient* obj_client, std::shared_ptr<LegacyObject> obj) {
    Object* root_object = reinterpret_cast<Object*>(obj.get()); // 根对象
    Interface* root_intf = reinterpret_cast<Interface*>(obj->intf.get()); // 根接口
    root_objects_[root_object] = root_intf;
    on_found_object_.invoke(root_object, root_intf);
}

// 远端根对象断开时调用的回调，obj_client 表示对象客户端，obj 表示对象
void Domain::on_lost_root_object(LegacyObjectClient* obj_client, std::shared_ptr<LegacyObject> obj) {
    Object* root_object = reinterpret_cast<Object*>(obj.get()); // 根对象
    auto it = root_objects_.find(root_object); // 迭代器
    root_objects_.erase(it);
    on_lost_object_.invoke(root_object);
}
#endif

// 操作停止时调用的回调，protocol 表示协议，status 表示状态
void Domain::on_stopped(LegacyProtocolPacketBased* protocol, StreamStatus status) {
    delete protocol;
}
