#ifndef __FIBRE_USB_DISCOVERER_HPP
#define __FIBRE_USB_DISCOVERER_HPP

#include <fibre/event_loop.hpp>
#include <fibre/async_stream.hpp>
#include <fibre/channel_discoverer.hpp>

#include <libusb.h>
#include <thread>
#include <vector>
#include <unordered_map>

namespace fibre {

class LibusbBulkInEndpoint;
class LibusbBulkOutEndpoint;

template<typename TRes> class LibusbBulkEndpoint;

class LibusbDiscoverer : public ChannelDiscoverer {
public:

    struct InterfaceSpecs {
        // 总线
        int bus = -1; // -1 to ignore
        // 地址
        int address = -1; // -1 to ignore
        // 厂商标识符
        int vendor_id = -1; // -1 to ignore
        // 产品标识符
        int product_id = -1; // -1 to ignore
        // 接口类
        int interface_class = -1; // -1 to ignore
        // 接口子类
        int interface_subclass = -1; // -1 to ignore
        // 接口协议
        int interface_protocol = -1; // -1 to ignore
    };

    struct MyChannelDiscoveryContext : ChannelDiscoveryContext {
        InterfaceSpecs interface_specs; // 接口描述
        Domain* domain; // 通信域
    };

    // 获取名称
    constexpr static const char* get_name() { return "usb"; }
    bool init(EventLoop* event_loop); // 初始化libusbtransport，event_loop 表示负责分派异步事件的循环
    // 反初始化
    bool deinit() { return deinit(INT_MAX); }
    void start_channel_discovery(Domain* domain, const char* specs, size_t specs_len, ChannelDiscoveryContext** handle) final; // 启动通道发现，domain 表示通信域，specs 表示描述，specs_len 表示描述长度，handle 表示句柄
    int stop_channel_discovery(ChannelDiscoveryContext* handle) final; // 停止通道发现，handle 表示句柄

private:
    friend class LibusbBulkEndpoint<ReadResult>;
    friend class LibusbBulkEndpoint<WriteResult>;

    struct Device {
        struct libusb_device* dev; // 设备
        struct libusb_device_handle* handle; // 句柄
        std::vector<LibusbBulkInEndpoint*> ep_in; // 端点in
        std::vector<LibusbBulkOutEndpoint*> ep_out; // 端点输出
    };

    bool deinit(int stage); // 反初始化，stage 表示阶段
    void internal_event_loop(); // 内部事件循环
    void on_event_loop_iteration(); // 事件循环迭代时的回调
    // 事件循环迭代2时的回调
    void on_event_loop_iteration2(uint32_t) { on_event_loop_iteration(); }
    void on_add_pollfd(int fd, short events); // 添加轮询描述符时的回调，fd 表示文件描述符，events 表示事件
    void on_remove_pollfd(int fd); // 移除轮询描述符时的回调，fd 表示文件描述符
    int on_hotplug(struct libusb_device *dev, libusb_hotplug_event event); // 热插拔时的回调，dev 表示设备，event 表示事件
    void poll_devices_now(); // 轮询设备列表当前时刻
    void consider_device(struct libusb_device *device, MyChannelDiscoveryContext* subscription); // 判断设备，device 表示设备，subscription 表示订阅

    EventLoop* event_loop_ = nullptr; // 负责分派异步事件的循环
    bool using_sparate_libusb_thread_; // usingsparatelibusb线程 | true on Windows. Initialized in init()
    libusb_context *libusb_ctx_ = nullptr; // libusb上下文 | libusb session
    libusb_hotplug_callback_handle hotplug_callback_handle_ = 0; // 热插拔回调句柄
    bool run_internal_event_loop_ = false; // 运行内部事件循环
    std::thread* internal_event_loop_thread_; // 内部事件循环线程
    EventLoopTimer* device_polling_timer_; // 设备轮询定时器
    EventLoopTimer* event_loop_timer_ = nullptr; // 事件循环定时器
    std::unordered_map<uint16_t, Device> known_devices_; // 已知设备列表 | key: bus_number << 8 | dev_number
    std::vector<MyChannelDiscoveryContext*> subscriptions_; // 订阅列表
};

template<typename TRes>
class LibusbBulkEndpoint {
public:
    bool init(LibusbDiscoverer* parent, struct libusb_device_handle* handle, uint8_t endpoint_id); // 初始化libusbtransport，parent 表示父对象，handle 表示句柄，endpoint_id 表示通信端点编号
    bool deinit(); // 反初始化

protected:
    void start_transfer(bufptr_t buffer, TransferHandle* handle, Callback<void, TRes> completer); // 启动传输，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_transfer(TransferHandle transfer_handle); // 取消传输，transfer_handle 表示用于识别或取消本次传输的句柄

private:
    void submit_transfer(); // 提交传输
    void on_transfer_finished(); // 传输已完成时的回调

    LibusbDiscoverer* parent_ = nullptr; // 父对象
    struct libusb_device_handle* handle_ = nullptr; // 句柄
    uint8_t endpoint_id_ = 0; // 通信端点编号
    struct libusb_transfer* transfer_ = nullptr; // 传输
    Callback<void, TRes> completer_ = nullptr; // 完成回调
};

class LibusbBulkInEndpoint final : public LibusbBulkEndpoint<ReadResult>, public AsyncStreamSource {
public:
    // 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) final {
        start_transfer(buffer, handle, completer);
    }

    // 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄
    void cancel_read(TransferHandle transfer_handle) final {
        cancel_transfer(transfer_handle);
    }
};

class LibusbBulkOutEndpoint final : public LibusbBulkEndpoint<WriteResult>, public AsyncStreamSink {
public:
    // 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) final {
        start_transfer({
            (unsigned char*)buffer.begin(),
            buffer.size()
        }, handle, completer);
    }

    // 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄
    void cancel_write(TransferHandle transfer_handle) final {
        cancel_transfer(transfer_handle);
    }
};

}

#endif // __FIBRE_USB_DISCOVERER_HPP