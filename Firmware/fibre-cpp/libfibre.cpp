
#include <fibre/libfibre.h>
#include <fibre/fibre.hpp>
#include "logging.hpp"
#include "print_utils.hpp"
#include "legacy_protocol.hpp" // TODO: remove this include
#include "legacy_object_client.hpp" // TODO: remove this include
#include <algorithm>

DEFINE_LOG_TOPIC(LIBFIBRE);
USE_LOG_TOPIC(LIBFIBRE);


struct LibFibreChannelDiscoveryCtx {
    fibre::Domain* domain; // 通信域
};

// 到c，ptr 表示指针
LibFibreFunction* to_c(fibre::Function* ptr) {
    return reinterpret_cast<LibFibreFunction*>(ptr);
}
// 从c，ptr 表示指针
fibre::Function* from_c(LibFibreFunction* ptr) {
    return reinterpret_cast<fibre::Function*>(ptr);
}
// 从c，ptr 表示指针
void** from_c(LibFibreCallContext** ptr) {
    return reinterpret_cast<void**>(ptr);
}
// 到c，ptr 表示指针
LibFibreDomain* to_c(fibre::Domain* ptr) {
    return reinterpret_cast<LibFibreDomain*>(ptr);
}
// 从c，ptr 表示指针
fibre::Domain* from_c(LibFibreDomain* ptr) {
    return reinterpret_cast<fibre::Domain*>(ptr);
}
// 到c，ptr 表示指针
LibFibreObject* to_c(fibre::Object* ptr) {
    return reinterpret_cast<LibFibreObject*>(ptr);
}
// 从c，ptr 表示指针
fibre::Object* from_c(LibFibreObject* ptr) {
    return reinterpret_cast<fibre::Object*>(ptr);
}
// 到c，ptr 表示指针
LibFibreInterface* to_c(fibre::Interface* ptr) {
    return reinterpret_cast<LibFibreInterface*>(ptr);
}
// 从c，ptr 表示指针
fibre::Interface* from_c(LibFibreInterface* ptr) {
    return reinterpret_cast<fibre::Interface*>(ptr);
}
// 到c，status 表示状态
LibFibreStatus to_c(fibre::Status status) {
    return static_cast<LibFibreStatus>(status);
}
// 从c，status 表示状态
fibre::Status from_c(LibFibreStatus status) {
    return static_cast<fibre::Status>(status);
}
// 到c，ptr 表示指针
LibFibreChannelDiscoveryCtx* to_c(fibre::ChannelDiscoveryContext* ptr) {
    return reinterpret_cast<LibFibreChannelDiscoveryCtx*>(ptr);
}
// 从c，ptr 表示指针
fibre::ChannelDiscoveryContext* from_c(LibFibreChannelDiscoveryCtx* ptr) {
    return reinterpret_cast<fibre::ChannelDiscoveryContext*>(ptr);
}


static const struct LibFibreVersion libfibre_version = { 0, 1, 4 }; // libfibre版本

// 事件循环
class FIBRE_PRIVATE ExternalEventLoop final : public fibre::EventLoop {
public:
    // 实现
    ExternalEventLoop(LibFibreEventLoop impl) : impl_(impl) {}

    // 将回调投递到事件循环的函数，callback 表示回调函数
    bool post(fibre::Callback<void> callback) final {
        return impl_.post && ((*impl_.post)(callback.get_ptr(), callback.get_ctx()) == 0);
    }

    // 注册事件，event_fd 表示事件文件描述符，events 表示事件，callback 表示回调函数
    bool register_event(int event_fd, uint32_t events, fibre::Callback<void, uint32_t> callback) final {
        return impl_.register_event && ((*impl_.register_event)(event_fd, events, callback.get_ptr(), callback.get_ctx()) == 0);
    }

    // 注销事件，event_fd 表示事件文件描述符
    bool deregister_event(int event_fd) final {
        return impl_.deregister_event && ((*impl_.deregister_event)(event_fd) == 0);
    }

    // 调用延后，delay 表示延时，callback 表示回调函数
    struct fibre::EventLoopTimer* call_later(float delay, fibre::Callback<void> callback) final {
        if (!impl_.call_later) {
            return nullptr;
        }
        return (fibre::EventLoopTimer*)(*impl_.call_later)(delay, callback.get_ptr(), callback.get_ctx());
    }

    // 取消定时器，timer 表示定时器
    bool cancel_timer(struct fibre::EventLoopTimer* timer) final {
        return impl_.cancel_timer && ((*impl_.cancel_timer)((EventLoopTimer*)timer) == 0);
    }

private:
    LibFibreEventLoop impl_; // 实现
};

class ExternalDiscoverer : public fibre::ChannelDiscoverer {
    // 启动通道发现
    void start_channel_discovery(
        // 通信域
        fibre::Domain* domain,
        // specs 表示描述，specs_len 表示描述长度
        const char* specs, size_t specs_len,
        // 句柄
        fibre::ChannelDiscoveryContext** handle) final;
    int stop_channel_discovery(fibre::ChannelDiscoveryContext* handle) final; // 停止通道发现，handle 表示句柄
public:
    on_start_discovery_cb_t on_start_discovery; // 启动发现时的回调
    on_stop_discovery_cb_t on_stop_discovery; // 停止发现时的回调
    void* cb_ctx; // 调用回调时传回的上下文
};


// 启动通道发现，domain 表示通信域，specs 表示描述，specs_len 表示描述长度，handle 表示句柄
void ExternalDiscoverer::start_channel_discovery(fibre::Domain* domain, const char* specs, size_t specs_len, fibre::ChannelDiscoveryContext** handle) {
    LibFibreChannelDiscoveryCtx* ctx = new LibFibreChannelDiscoveryCtx{}; // 调用方传递的上下文
    if (handle) {
        *handle = from_c(ctx);
    }
    if (on_start_discovery) {
        (*on_start_discovery)(cb_ctx, to_c(domain), specs, specs_len);
    }
}

// 停止通道发现，handle 表示句柄
int ExternalDiscoverer::stop_channel_discovery(fibre::ChannelDiscoveryContext* handle) {
    LibFibreChannelDiscoveryCtx* ctx = to_c(handle); // 调用方传递的上下文
    if (on_stop_discovery) {
        (*on_stop_discovery)(cb_ctx, to_c(ctx->domain));
    }
    delete ctx;
    return 0;
}

namespace fibre {

class AsyncStreamLink final : public AsyncStreamSink, public AsyncStreamSource {
public:
    void start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) final; // 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_write(TransferHandle transfer_handle) final; // 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄
    void start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) final; // 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_read(TransferHandle transfer_handle) final; // 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄
    void close(StreamStatus status); // 关闭，status 表示状态

    Callback<void, ReadResult> read_completer_; // 读取完成回调
    bufptr_t read_buf_; // 读取缓冲区
    Callback<void, WriteResult> write_completer_; // 写入完成回调
    cbufptr_t write_buf_; // 写入缓冲区
};

// 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
void AsyncStreamLink::start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) {
    if (read_completer_) {
        size_t n_copy = std::min(read_buf_.size(), buffer.size()); // 本次复制的字节数
        memcpy(read_buf_.begin(), buffer.begin(), n_copy);
        read_completer_.invoke_and_clear({kStreamOk, read_buf_.begin() + n_copy});
        completer.invoke({kStreamOk, buffer.begin() + n_copy});
    } else {
        if (handle) {
            *handle = reinterpret_cast<uintptr_t>(this);
        }
        write_buf_ = buffer;
        write_completer_ = completer;
    }
}

// 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄
void AsyncStreamLink::cancel_write(TransferHandle transfer_handle) {
    write_completer_.invoke_and_clear({kStreamCancelled, write_buf_.begin()});
}

// 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
void AsyncStreamLink::start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) {
    if (write_completer_) {
        size_t n_copy = std::min(buffer.size(), write_buf_.size()); // 本次复制的字节数
        memcpy(buffer.begin(), write_buf_.begin(), n_copy);
        write_completer_.invoke_and_clear({kStreamOk, write_buf_.begin() + n_copy});
        completer.invoke({kStreamOk, buffer.begin() + n_copy});
    } else {
        if (handle) {
            *handle = reinterpret_cast<uintptr_t>(this);
        }
        read_buf_ = buffer;
        read_completer_ = completer;
    }
}

// 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄
void AsyncStreamLink::cancel_read(TransferHandle transfer_handle) {
    read_completer_.invoke_and_clear({kStreamCancelled, read_buf_.begin()});
}

// 关闭，status 表示状态
void AsyncStreamLink::close(StreamStatus status) {
    write_completer_.invoke_and_clear({status, write_buf_.begin()});
    read_completer_.invoke_and_clear({status, read_buf_.begin()});
}

}

// 转换状态，status 表示状态
LibFibreStatus convert_status(fibre::StreamStatus status) {
    switch (status) {
        case fibre::kStreamOk: return kFibreOk;
        case fibre::kStreamCancelled: return kFibreCancelled;
        case fibre::kStreamClosed: return kFibreClosed;
        default: return kFibreInternalError; // TODO: this may not always be appropriate
    }
}

// 转换状态，status 表示状态
fibre::StreamStatus convert_status(LibFibreStatus status) {
    switch (status) {
        case kFibreOk: return fibre::kStreamOk;
        case kFibreCancelled: return fibre::kStreamCancelled;
        case kFibreClosed: return fibre::kStreamClosed;
        default: return fibre::kStreamError; // TODO: this may not always be appropriate
    }
}

// libfibre上下文
struct FIBRE_PRIVATE LibFibreCtx {
    ExternalEventLoop* event_loop; // 负责分派异步事件的循环
    //size_t n_discoveries = 0;
    // Fibre上下文
    fibre::Context* fibre_ctx;
    //std::unordered_map<std::string, std::shared_ptr<fibre::ChannelDiscoverer>> discoverers;
};

// libfibre发现上下文
struct FIBRE_PRIVATE LibFibreDiscoveryCtx {
    void on_found_object(fibre::Object* obj, fibre::Interface* intf); // 发现远端对象时调用的回调，obj 表示对象，intf 表示接口
    void on_lost_object(fibre::Object* obj); // 远端对象断开时调用的回调，obj 表示对象

    on_found_object_cb_t on_found_object_; // 发现远端对象时调用的回调
    on_lost_object_cb_t on_lost_object_; // 远端对象断开时调用的回调
    void* cb_ctx_; // 调用回调时传回的上下文
    fibre::Domain* domain_; // 通信域
};

struct LibFibreTxStream {
    // 发送完成时的回调，result 表示操作结果
    void on_tx_done(fibre::WriteResult result) {
        if (on_completed) {
            (*on_completed)(ctx, this, convert_status(result.status), result.end);
        }
    }

    fibre::AsyncStreamSink* sink; // 接收端
    fibre::TransferHandle handle; // 句柄
    on_tx_completed_cb_t on_completed; // 操作结束时调用的回调
    void* ctx; // 调用方传递的上下文
    void (*on_closed)(LibFibreTxStream*, void*, fibre::StreamStatus); // 已关闭时的回调
    void* on_closed_ctx; // 已关闭上下文时的回调
};

struct LibFibreRxStream {
    // 接收完成时的回调，result 表示操作结果
    void on_rx_done(fibre::ReadResult result) {
        if (on_completed) {
            (*on_completed)(ctx, this, convert_status(result.status), result.end);
        }
    }

    fibre::AsyncStreamSource* source; // 来源
    fibre::TransferHandle handle; // 句柄
    on_rx_completed_cb_t on_completed; // 操作结束时调用的回调
    void* ctx; // 调用方传递的上下文
    void (*on_closed)(LibFibreRxStream*, void*, fibre::StreamStatus); // 已关闭时的回调
    void* on_closed_ctx; // 已关闭上下文时的回调
};


// 发现远端对象时调用的回调，obj 表示对象，intf 表示接口
void LibFibreDiscoveryCtx::on_found_object(fibre::Object* obj, fibre::Interface* intf) {
    if (on_found_object_) {
        FIBRE_LOG(D) << "discovered object " << fibre::as_hex(reinterpret_cast<uintptr_t>(obj));
        (*on_found_object_)(cb_ctx_, to_c(obj), to_c(intf));
    }
}

// 远端对象断开时调用的回调，obj 表示对象
void LibFibreDiscoveryCtx::on_lost_object(fibre::Object* obj) {
    if (on_lost_object_) {
        FIBRE_LOG(D) << "lost object " << fibre::as_hex(reinterpret_cast<uintptr_t>(obj));
        (*on_lost_object_)(cb_ctx_, to_c(obj));
    }
}

// libfibre获取版本
const struct LibFibreVersion* libfibre_get_version() {
    return &libfibre_version;
}

// 初始化Fibre运行环境并返回库上下文，event_loop 表示负责分派异步事件的循环
LibFibreCtx* libfibre_open(LibFibreEventLoop event_loop) {
    LibFibreCtx* ctx = new LibFibreCtx(); // 调用方传递的上下文
    ctx->event_loop = new ExternalEventLoop(event_loop);
    ctx->fibre_ctx = fibre::open(ctx->event_loop);

    if (!ctx->fibre_ctx) {
        FIBRE_LOG(E) << "fibre::open failed";
        delete ctx->event_loop;
        delete ctx;
        return nullptr;
    }

    return ctx;
}

// 关闭Fibre运行环境并释放上下文，ctx 表示调用方传递的上下文
void libfibre_close(LibFibreCtx* ctx) {
    if (!ctx) {
        FIBRE_LOG(E) << "invalid argument";
        return;
    }

    fibre::close(ctx->fibre_ctx);
    ctx->fibre_ctx = nullptr;

    delete ctx->event_loop;
    delete ctx;

    FIBRE_LOG(D) << "closed (" << fibre::as_hex((uintptr_t)ctx) << ")";
}


// libfibre注册后端，ctx 表示调用方传递的上下文，name 表示名称，name_length 表示名称长度
// on_start_discovery 表示启动发现时的回调，on_stop_discovery 表示停止发现时的回调
// cb_ctx 表示调用回调时传回的上下文
void libfibre_register_backend(LibFibreCtx* ctx, const char* name, size_t name_length, on_start_discovery_cb_t on_start_discovery, on_stop_discovery_cb_t on_stop_discovery, void* cb_ctx) {
    auto disc = new ExternalDiscoverer(); // 发现
    disc->on_start_discovery = on_start_discovery;
    disc->on_stop_discovery = on_stop_discovery;
    disc->cb_ctx = cb_ctx;
    ctx->fibre_ctx->register_backend({name, name + name_length}, disc);
}

// 在指定通信后端上建立通信域，ctx 表示调用方传递的上下文
FIBRE_PUBLIC LibFibreDomain* libfibre_open_domain(LibFibreCtx* ctx,
    // specs 表示描述，specs_len 表示描述长度
    const char* specs, size_t specs_len) {
    if (!ctx) {
        FIBRE_LOG(E) << "invalid context";
        return nullptr;
    } else {
        FIBRE_LOG(D) << "opening domain";
        return to_c(ctx->fibre_ctx->create_domain({specs, specs_len}));
    }
}

// 关闭通信域并释放相关资源，domain 表示通信域
void libfibre_close_domain(LibFibreDomain* domain) {
    if (!domain) {
        FIBRE_LOG(E) << "invalid domain";
        return;
    }
    FIBRE_LOG(D) << "closing domain";

    from_c(domain)->ctx->close_domain(from_c(domain));
}

// libfibre添加通道，domain 表示通信域，tx_channel 表示发送通道，rx_channel 表示接收通道
// mtu 表示最大传输单元
void libfibre_add_channels(LibFibreDomain* domain, LibFibreRxStream** tx_channel, LibFibreTxStream** rx_channel, size_t mtu) {
    fibre::AsyncStreamLink* tx_link = new fibre::AsyncStreamLink(); // 发送链路 | libfibre => backend
    fibre::AsyncStreamLink* rx_link = new fibre::AsyncStreamLink(); // 接收链路 | backend => libfibre
    LibFibreRxStream* tx = new LibFibreRxStream(); // 发送 | libfibre => backend
    LibFibreTxStream* rx = new LibFibreTxStream(); // 接收 | backend => libfibre
    tx->source = tx_link;
    rx->sink = rx_link;

    // stream 表示数据流，ctx 表示调用方传递的上下文，status 表示状态
    tx->on_closed = [](LibFibreRxStream* stream, void* ctx, fibre::StreamStatus status) {
        auto link = reinterpret_cast<fibre::AsyncStreamLink*>(ctx); // 链路
        link->close(status);
        delete link;
        delete stream;
    };
    tx->on_closed_ctx = tx_link;
    // stream 表示数据流，ctx 表示调用方传递的上下文，status 表示状态
    rx->on_closed = [](LibFibreTxStream* stream, void* ctx, fibre::StreamStatus status) {
        auto link = reinterpret_cast<fibre::AsyncStreamLink*>(ctx); // 链路
        link->close(status);
        delete link;
        delete stream;
    };
    rx->on_closed_ctx = rx_link;

    if (tx_channel) {
        *tx_channel = tx;
    }

    if (rx_channel) {
        *rx_channel = rx;
    }

    fibre::ChannelDiscoveryResult result = {fibre::kFibreOk, rx_link, tx_link, mtu}; // 操作结果
    from_c(domain)->add_channels(result);
}

// 在通信域内开始发现远端对象，domain 表示通信域，handle 表示句柄
void libfibre_start_discovery(LibFibreDomain* domain, LibFibreDiscoveryCtx** handle,
        // on_found_object 表示发现远端对象时调用的回调，on_lost_object 表示远端对象断开时调用的回调
        on_found_object_cb_t on_found_object, on_lost_object_cb_t on_lost_object,
        // on_stopped 表示操作停止时调用的回调，cb_ctx 表示调用回调时传回的上下文
        on_stopped_cb_t on_stopped, void* cb_ctx) {
    if (!domain) {
        FIBRE_LOG(E) << "invalid argument";
        if (on_stopped) {
            (*on_stopped)(cb_ctx, kFibreInvalidArgument);
        }
        return;
    }

    // deleted in libfibre_stop_discovery()
    LibFibreDiscoveryCtx* discovery_ctx = new LibFibreDiscoveryCtx(); // 发现上下文
    discovery_ctx->on_found_object_ = on_found_object;
    discovery_ctx->on_lost_object_ = on_lost_object;
    discovery_ctx->cb_ctx_ = cb_ctx;
    discovery_ctx->domain_ = from_c(domain);

    if (handle) {
        *handle = discovery_ctx;
    }

    from_c(domain)->start_discovery(MEMBER_CB(discovery_ctx, on_found_object),
        MEMBER_CB(discovery_ctx, on_lost_object));
}

// 停止发现并撤销对应的发现句柄，handle 表示句柄
void libfibre_stop_discovery(LibFibreDiscoveryCtx* handle) {
    if (!handle) {
        FIBRE_LOG(E) << "bad handle";
        return;
    }

    handle->domain_->stop_discovery();
    delete handle;
}


// libfibre订阅到接口，interface 表示接口
void libfibre_subscribe_to_interface(LibFibreInterface* interface,
        // 属性已添加时的回调
        on_attribute_added_cb_t on_attribute_added,
        // 属性已移除时的回调
        on_attribute_removed_cb_t on_attribute_removed,
        // 函数已添加时的回调
        on_function_added_cb_t on_function_added,
        // 函数已移除时的回调
        on_function_removed_cb_t on_function_removed,
        // 调用回调时传回的上下文
        void* cb_ctx)
{
    auto intf = reinterpret_cast<fibre::FibreInterface*>(interface); // 接口 | corresponding reverse cast in LibFibreDiscoveryCtx::complete() and libfibre_subscribe_to_interface()

    // 待调用的函数
    for (auto& func: intf->functions) {
        std::vector<const char*> input_names = {"obj"}; // 输入名称列表
        std::vector<const char*> input_codecs = {"object_ref"}; // 输入编解码器
        std::vector<const char*> output_names; // 输出名称列表
        std::vector<const char*> output_codecs; // 输出编解码器
        // 参数
        for (auto& arg: func.second.inputs) {
            input_names.push_back(arg.name.data());
            input_codecs.push_back(arg.app_codec.data());
        }
        // 参数
        for (auto& arg: func.second.outputs) {
            output_names.push_back(arg.name.data());
            output_codecs.push_back(arg.app_codec.data());
        }
        input_names.push_back(nullptr);
        input_codecs.push_back(nullptr);
        output_names.push_back(nullptr);
        output_codecs.push_back(nullptr);

        if (on_function_added) {
            (*on_function_added)(cb_ctx,
                to_c(&func.second),
                func.first.data(), func.first.size(),
                input_names.data(), input_codecs.data(),
                output_names.data(), output_codecs.data());
        }
    }

    // 属性
    for (auto& attr: intf->attributes) {
        if (on_attribute_added) {
            (*on_attribute_added)(cb_ctx,
                reinterpret_cast<LibFibreAttribute*>(&attr.second), // corresponding reverse cast in libfibre_get_attribute()
                attr.first.data(), attr.first.size(),
                reinterpret_cast<LibFibreInterface*>(attr.second.object->intf.get()), // corresponding reverse cast in libfibre_subscribe_to_interface()
                attr.second.object->intf->name.size() ? attr.second.object->intf->name.data() : nullptr, attr.second.object->intf->name.size()
            );
        }
    }
}

// libfibre获取属性，parent_obj 表示父对象对象，attr 表示属性，child_obj_ptr 表示子项对象指针
LibFibreStatus libfibre_get_attribute(LibFibreObject* parent_obj, LibFibreAttribute* attr, LibFibreObject** child_obj_ptr) {
    if (!parent_obj || !attr) {
        return kFibreInvalidArgument;
    }

    fibre::LegacyObject* parent_obj_cast = reinterpret_cast<fibre::LegacyObject*>(parent_obj); // 父对象对象转换
    fibre::LegacyFibreAttribute* attr_cast = reinterpret_cast<fibre::LegacyFibreAttribute*>(attr); // 属性转换 | corresponding reverse cast in libfibre_subscribe_to_interface()
    auto& attributes = parent_obj_cast->intf->attributes; // 属性列表

    // 是否成员
    bool is_member = std::find_if(attributes.begin(), attributes.end(),
        // 转速常数
        [&](std::pair<const std::string, fibre::LegacyFibreAttribute>& kv) {
            return &kv.second == attr_cast;
        }) != attributes.end();

    if (!is_member) {
        FIBRE_LOG(W) << "attempt to fetch attribute from an object that does not implement it";
        return kFibreInvalidArgument;
    }

    //LibFibreCtx* libfibre_ctx = reinterpret_cast<LibFibreCtx*>(parent_obj_cast->client->user_data_);
    // 子项对象
    fibre::LegacyObject* child_obj = attr_cast->object.get();

    if (!attr_cast->object->known_to_application) {
        attr_cast->object->known_to_application = true;

        //if (libfibre_ctx->on_construct_object) {
        //    //FIBRE_LOG(D) << "constructing subobject " << fibre::as_hex(reinterpret_cast<uintptr_t>(child_obj));
        //    (*libfibre_ctx->on_construct_object)(libfibre_ctx->cb_ctx,
        //        reinterpret_cast<LibFibreObject*>(child_obj),
        //        reinterpret_cast<LibFibreInterface*>(child_obj->intf.get()),
        //        child_obj->intf->name.size() ? child_obj->intf->name.data() : nullptr, child_obj->intf->name.size());
        //}
    }

    if (child_obj_ptr) {
        *child_obj_ptr = reinterpret_cast<LibFibreObject*>(child_obj);
    }

    return kFibreOk;
}

/**
 * @brief Inserts or removes the specified number of elements
 * @param delta: Positive value: insert elements, negative value: remove elements
 */
// 调整大小at，vec 表示向量，pos 表示位置，delta 表示增量
void resize_at(std::vector<uint8_t>& vec, size_t pos, ssize_t delta) {
    if (delta > 0) {
        std::fill_n(std::inserter(vec, vec.begin() + pos), delta, 0);
    } else {
        vec.erase(std::min(vec.begin() + pos, vec.end()),
                  std::min(vec.begin() + pos + -delta, vec.end()));
    }
}

// libfibre调用，func 表示待调用的函数，handle 表示句柄
LibFibreStatus libfibre_call(LibFibreFunction* func, LibFibreCallContext** handle,
        // 状态
        LibFibreStatus status,
        // tx_buf 表示待发送数据缓冲区，tx_len 表示发送长度
        const unsigned char* tx_buf, size_t tx_len,
        // rx_buf 表示接收数据缓冲区，rx_len 表示接收长度
        unsigned char* rx_buf, size_t rx_len,
        // 发送区间的尾后位置
        const unsigned char** tx_end,
        // 接收区间的尾后位置
        unsigned char** rx_end,
        // callback 表示回调函数，cb_ctx 表示调用回调时传回的上下文
        libfibre_call_cb_t callback, void* cb_ctx) {
    // 有效参数
    bool valid_args = func && handle
                   && (!tx_len || tx_buf) // tx_buf valid
                   && (!rx_len || rx_buf) // rx_buf valid
                   && tx_end && rx_end // tx_end, rx_end valid
                   && ((status != kFibreOk) || tx_len || rx_len || !handle); // progress
    if (!valid_args) {
        FIBRE_LOG(E) << "invalid argument";
        return kFibreInvalidArgument;
    }

    struct Ctx { libfibre_call_cb_t callback; void* ctx; }; // callback 表示回调函数，ctx 表示调用方传递的上下文
    struct Ctx* ctx = new Ctx{callback, cb_ctx}; // 调用方传递的上下文

    // 回调
    fibre::Callback<std::optional<fibre::CallBuffers>, fibre::CallBufferRelease> cb{
        // ctx_ 表示调用方传递的上下文，result 表示操作结果
        [](void* ctx_, fibre::CallBufferRelease result) -> std::optional<fibre::CallBuffers> {
            auto ctx = reinterpret_cast<Ctx*>(ctx_); // 调用方传递的上下文
            const unsigned char* tx_buf; // 待发送数据缓冲区
            size_t tx_len; // 发送长度
            unsigned char* rx_buf; // 接收数据缓冲区
            size_t rx_len; // 接收长度
            auto status = ctx->callback(ctx->ctx, to_c(result.status), result.tx_end, result.rx_end, &tx_buf, &tx_len, &rx_buf, &rx_len); // 状态
            if (status == kFibreBusy) {
                delete ctx;
                return std::nullopt;
            } else {
                return fibre::CallBuffers{from_c(status), {tx_buf, tx_len}, {rx_buf, rx_len}};
            }
    }, ctx};


    auto response = from_c(func)->call(from_c(handle), {from_c(status), {tx_buf, tx_len}, {rx_buf, rx_len}}, cb); // 响应

    if (!response.has_value()) {
        return kFibreBusy;
    } else {
        delete ctx;
        *tx_end = response->tx_end;
        *rx_end = response->rx_end;
        return to_c(response->status);
    }
}

// 通过发送流开始异步发送，tx_stream 表示发送数据流
void libfibre_start_tx(LibFibreTxStream* tx_stream,
        // tx_buf 表示待发送数据缓冲区，tx_len 表示发送长度，on_completed 表示操作结束时调用的回调
        const uint8_t* tx_buf, size_t tx_len, on_tx_completed_cb_t on_completed,
        // 调用方传递的上下文
        void* ctx) {
    tx_stream->on_completed = on_completed;
    tx_stream->ctx = ctx;
    tx_stream->sink->start_write({tx_buf, tx_len}, &tx_stream->handle, MEMBER_CB(tx_stream, on_tx_done));
}

// 取消正在进行的异步发送，tx_stream 表示发送数据流
void libfibre_cancel_tx(LibFibreTxStream* tx_stream) {
    tx_stream->sink->cancel_write(tx_stream->handle);
}

// libfibre关闭发送，tx_stream 表示发送数据流，status 表示状态
void libfibre_close_tx(LibFibreTxStream* tx_stream, LibFibreStatus status) {
    if (tx_stream->on_closed) {
        (tx_stream->on_closed)(tx_stream, tx_stream->on_closed_ctx, convert_status(status));
    }
}

// 通过接收流开始异步读取，rx_stream 表示接收数据流
void libfibre_start_rx(LibFibreRxStream* rx_stream,
        // rx_buf 表示接收数据缓冲区，rx_len 表示接收长度，on_completed 表示操作结束时调用的回调
        uint8_t* rx_buf, size_t rx_len, on_rx_completed_cb_t on_completed,
        // 调用方传递的上下文
        void* ctx) {
    rx_stream->on_completed = on_completed;
    rx_stream->ctx = ctx;
    rx_stream->source->start_read({rx_buf, rx_len}, &rx_stream->handle, MEMBER_CB(rx_stream, on_rx_done));
}

// 取消正在进行的异步读取，rx_stream 表示接收数据流
void libfibre_cancel_rx(LibFibreRxStream* rx_stream) {
    rx_stream->source->cancel_read(rx_stream->handle);
}

// libfibre关闭接收，rx_stream 表示接收数据流，status 表示状态
void libfibre_close_rx(LibFibreRxStream* rx_stream, LibFibreStatus status) {
    if (rx_stream->on_closed) {
        (rx_stream->on_closed)(rx_stream, rx_stream->on_closed_ctx, convert_status(status));
    }
}
