/**
 * @brief Transport provider: libusb
 * 
 * Platform Compatibility: Linux, Windows, macOS
 */

#include "libusb_transport.hpp"
#include "../logging.hpp"
#include "../print_utils.hpp"
#include <fibre/fibre.hpp>

#include <algorithm>
#include <string.h>

#if !FIBRE_ALLOW_HEAP
#  error "The libusb backend requires heap allocation."
#endif

using namespace fibre;

DEFINE_LOG_TOPIC(USB);
USE_LOG_TOPIC(USB);

// This probably has no noteworthy effect since we automatically restart
// timed out operations anyway.
constexpr unsigned int kBulkTimeoutMs = 10000; // k批量传输超时毫秒

// Only relevant for platforms don't support hotplug detection and thus
// need polling.
constexpr unsigned int kPollingIntervalMs = 1000; // k轮询间隔毫秒

/* LibusbDiscoverer ----------------------------------------------------------*/

/**
 * @brief Initializes the discoverer.
 * 
 * Asynchronous tasks will be executed on the provided event_loop.
 * 
 * @param event_loop: The event loop that is used to execute background tasks. The
 *        pointer must be non-null and initialized when this function is called.
 *        It must remain initialized until deinit() of this discoverer was called.
 */
// 初始化libusbtransport，event_loop 表示负责分派异步事件的循环
bool LibusbDiscoverer::init(EventLoop* event_loop) {
    if (!event_loop)
        return false;
    event_loop_ = event_loop;

    if (libusb_init(&libusb_ctx_) != LIBUSB_SUCCESS) {
        FIBRE_LOG(E) << "libusb_init() failed: " << sys_err();
        return deinit(0), false;
    }

    // Fetch initial list of file-descriptors we have to monitor.
    // Note: this will fail on Windows. Since this is used for epoll, we need a
    // different approach for Windows anyway.
    const struct libusb_pollfd** pollfds = libusb_get_pollfds(libusb_ctx_); // 轮询描述符列表
    using_sparate_libusb_thread_ = !pollfds;

    if (!using_sparate_libusb_thread_) {
        // This code path is taken on Linux
        FIBRE_LOG(D) << "Using externally provided event loop";

        // Check if libusb needs special time-based polling on this platform
        if (libusb_pollfds_handle_timeouts(libusb_ctx_) == 0) {
            FIBRE_LOG(D) << "Using time-based polling";
        }

        // libusb maintains a (dynamic) list of file descriptors that need to be
        // monitored (via select/poll/epoll) so that I/O events can be processed when
        // needed. Since we use the async libusb interface, we do the monitoring
        // ourselves. That means we always need keep track of the libusb file
        // descriptor list.

        // Subscribe to changes to the list of file-descriptors we have to monitor.
        libusb_set_pollfd_notifiers(libusb_ctx_,
                // fd 表示文件描述符，events 表示事件，user_data 表示用户数据
                [](int fd, short events, void *user_data) {
                    ((LibusbDiscoverer*)user_data)->on_add_pollfd(fd, events);
                },
                // fd 表示文件描述符，user_data 表示用户数据
                [](int fd, void *user_data) {
                    ((LibusbDiscoverer*)user_data)->on_remove_pollfd(fd);
                }, this);

        // Fetch initial list of file-descriptors we have to monitor.
        // Note: this will fail on Windows. Since this is used for epoll, we need a
        // different approach for Windows anyway.
        const struct libusb_pollfd** pollfds = libusb_get_pollfds(libusb_ctx_); // 轮询描述符列表
        if (!pollfds) {
            return deinit(2), false;
        }

        // 当前迭代的索引
        for (size_t i = 0; pollfds[i]; ++i) {
            on_add_pollfd(pollfds[i]->fd, pollfds[i]->events);
        }
        libusb_free_pollfds(pollfds);
        pollfds = nullptr;

    } else {
        FIBRE_LOG(D) << "Using internal event loop thread";

        // This code path is taken on Windows (which does not support epoll)
        run_internal_event_loop_ = true;
        // 调用方传递的上下文
        internal_event_loop_thread_ = new std::thread([](void* ctx) {
            ((LibusbDiscoverer*)ctx)->internal_event_loop();
        }, this);
    }

    if (libusb_has_capability(LIBUSB_CAP_HAS_HOTPLUG)) {
        // This code path is taken on Linux
        FIBRE_LOG(D) << "Using libusb native hotplug detection";

        // Subscribe to hotplug events
        // 操作结果
        int result = libusb_hotplug_register_callback(libusb_ctx_,
                             (libusb_hotplug_event)(LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED | LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT),
                             LIBUSB_HOTPLUG_ENUMERATE /* trigger callback for all currently connected devices too */,
                             LIBUSB_HOTPLUG_MATCH_ANY, LIBUSB_HOTPLUG_MATCH_ANY, LIBUSB_HOTPLUG_MATCH_ANY,
                             // ctx 表示调用方传递的上下文，dev 表示设备，event 表示事件，user_data 表示用户数据
                             [](struct libusb_context *ctx, struct libusb_device *dev, libusb_hotplug_event event, void *user_data){
                                 return ((LibusbDiscoverer*)user_data)->on_hotplug(dev, event);
                             }, this, &hotplug_callback_handle_);
        if (LIBUSB_SUCCESS != result) {
            FIBRE_LOG(E) << "Error subscribing to hotplug events";
            hotplug_callback_handle_ = 0;
            return deinit(3), false;
        }

    } else {
        // This code path is taken on Windows
        FIBRE_LOG(D) << "Using periodic polling to discover devices";

        poll_devices_now(); // this will also start a timer to poll again periodically
    }

    if (!pollfds && libusb_has_capability(LIBUSB_CAP_HAS_HOTPLUG)) {
        // The hotplug callback handler above is not yet thread-safe. To make it thread-safe
        // we'd need to post it on the application's event loop.
        FIBRE_LOG(E) << "Hotplug detection with separate libusb thread will cause trouble.";
    }

    return true;
}

// 反初始化，stage 表示阶段
bool LibusbDiscoverer::deinit(int stage) {
    // TODO: verify that all devices are closed and hotplug detection is disabled

    if (stage > 3 && libusb_has_capability(LIBUSB_CAP_HAS_HOTPLUG)) {
        libusb_hotplug_deregister_callback(libusb_ctx_, hotplug_callback_handle_);
    }
    
    if (stage > 3 && device_polling_timer_) {
        event_loop_->cancel_timer(device_polling_timer_);
        device_polling_timer_ = nullptr;
    }

    if (stage > 2 && !run_internal_event_loop_) {
        // Deregister libusb events from our event loop.
        const struct libusb_pollfd** pollfds = libusb_get_pollfds(libusb_ctx_); // 轮询描述符列表
        if (pollfds) {
            // 当前迭代的索引
            for (size_t i = 0; pollfds[i]; ++i) {
                on_remove_pollfd(pollfds[i]->fd);
            }
            libusb_free_pollfds(pollfds);
            pollfds = nullptr;
        }
    }

    if (stage > 1 && !run_internal_event_loop_) {
        libusb_set_pollfd_notifiers(libusb_ctx_, nullptr, nullptr, nullptr);
    }

    if (stage > 0 && run_internal_event_loop_) {
        run_internal_event_loop_ = false;
        libusb_interrupt_event_handler(libusb_ctx_);
        internal_event_loop_thread_->join();
        delete internal_event_loop_thread_;
        internal_event_loop_thread_ = nullptr;
    }

    if (stage > 0) {
        // TODO: we should probably deinit and close all connected channels
        // 设备
        for (auto& dev: known_devices_) {
            libusb_unref_device(dev.second.dev);
        }
    }

    // FIXME: the libusb_hotplug_deregister_callback call will still trigger a
    // usb_handler event. We need to wait until this has finished before we
    // truly discard libusb resources
    // Update: is this still relevant?
    //usleep(100000);

    if (stage > 0) {
        libusb_exit(libusb_ctx_);
        libusb_ctx_ = nullptr;
    }

    event_loop_ = nullptr;

    return true;
}

/**
 * @brief Starts looking for Fibre devices accessible through USB.
 *
 * Multiple discovery requests can be active at the same time but beware that a
 * channel will be announced to all matching subscribers so be careful with access
 * multiplexing.
 * 
 * If the function succeeds, an opaque context pointer is returned which must be
 * passed to stop_channel_discovery() to terminate this particular request.
 * 
 * @param specs: See README of the main Fibre repository for details.
 *        (https://github.com/samuelsadok/fibre/tree/devel).
 *
 * @param on_found_channels: Invoked when a matching pair of RX/TX channels is found.
 *        This callback will also be called for any matching channels that already exist when
 *        the discovery is started.
 */
// 启动通道发现，domain 表示通信域，specs 表示描述，specs_len 表示描述长度，handle 表示句柄
void LibusbDiscoverer::start_channel_discovery(Domain* domain, const char* specs, size_t specs_len, ChannelDiscoveryContext** handle) {
    FIBRE_LOG(D) << "starting discovery with filter \"" << std::string(specs, specs_len) << "\"";

    InterfaceSpecs interface_specs; // 接口描述

    try_parse_key(specs, specs + specs_len, "bus", &interface_specs.bus);
    try_parse_key(specs, specs + specs_len, "address", &interface_specs.address);
    try_parse_key(specs, specs + specs_len, "idVendor", &interface_specs.vendor_id);
    try_parse_key(specs, specs + specs_len, "idProduct", &interface_specs.product_id);
    try_parse_key(specs, specs + specs_len, "bInterfaceClass", &interface_specs.interface_class);
    try_parse_key(specs, specs + specs_len, "bInterfaceSubClass", &interface_specs.interface_subclass);
    try_parse_key(specs, specs + specs_len, "bInterfaceProtocol", &interface_specs.interface_protocol);

    MyChannelDiscoveryContext* subscription = new MyChannelDiscoveryContext{}; // 订阅
    subscription->interface_specs = interface_specs;
    subscription->domain = domain;
    subscriptions_.push_back(subscription);

    // 设备
    for (auto& dev: known_devices_) {
        consider_device(dev.second.dev, subscription);
    }

    if (handle) {
        *handle = subscription;
    }

    return;
}

/**
 * @brief Stops an object discovery process that was started with start_channel_discovery().
 * 
 * Channels which were already discovered will remain open. However if the discovery is restarted
 * it is possible that the same channels are returned again (their pointers need not match the old instance).
 * 
 * The discovery must be considered still in progress until the callback is
 * invoked with kFibreCancelled.
 */
// 停止通道发现，handle 表示句柄
int LibusbDiscoverer::stop_channel_discovery(ChannelDiscoveryContext* handle) {
    auto it = std::find(subscriptions_.begin(), subscriptions_.end(), handle); // 迭代器

    if (it == subscriptions_.end()) {
        FIBRE_LOG(E) << "Not an active subscription";
        return -1;
    }

    subscriptions_.erase(it);
    delete handle;
    return 0;
}

/**
 * @brief Runs the event handling loop. This function blocks until
 * run_internal_event_loop_ is false.
 * 
 * This loop is only executed on Windows. On other platforms the provided EventLoop is used.
 */
// 内部事件循环
void LibusbDiscoverer::internal_event_loop() {
    while (run_internal_event_loop_)
        libusb_handle_events(libusb_ctx_);
}

// 事件循环迭代时的回调
void LibusbDiscoverer::on_event_loop_iteration() {
    if (event_loop_timer_) {
        FIBRE_LOG(D) << "cancelling event loop timer";
        event_loop_->cancel_timer(event_loop_timer_);
        event_loop_timer_ = nullptr;
    }

    timeval tv = { .tv_sec = 0, .tv_usec = 0 }; // 等待事件的超时间隔
    if (libusb_handle_events_timeout(libusb_ctx_, &tv) != 0) {
        FIBRE_LOG(E) << "libusb_handle_events_timeout() failed";
    }

    timeval timeout; // 超时
    if (libusb_get_next_timeout(libusb_ctx_, &timeout)) {
        float timeout_sec = (float)timeout.tv_sec + (float)timeout.tv_usec * 1e-6; // 超时秒
        FIBRE_LOG(D) << "setting event loop timeout to " << timeout_sec << " s";
        event_loop_timer_ = event_loop_->call_later(timeout_sec,
            MEMBER_CB(this, on_event_loop_iteration));
    }
}

/**
 * @brief Called when libusb wants to add a file descriptor to our event loop.
 */
// 添加轮询描述符时的回调，fd 表示文件描述符，events 表示事件
void LibusbDiscoverer::on_add_pollfd(int fd, short events) {
    event_loop_->register_event(fd, events,
        MEMBER_CB(this, on_event_loop_iteration2));
}

/**
 * @brief Called when libusb wants to remove a file descriptor to our event loop.
 */
// 移除轮询描述符时的回调，fd 表示文件描述符
void LibusbDiscoverer::on_remove_pollfd(int fd) {
    event_loop_->deregister_event(fd);
}

/**
 * @brief Called by libusb when a USB device was plugged in or out.
 *
 * If this function returns a non-zero value, libusb removes this filter.
 */
// 热插拔时的回调，dev 表示设备
int LibusbDiscoverer::on_hotplug(struct libusb_device *dev,
                                 // 事件
                                 libusb_hotplug_event event) {
    uint8_t bus_number = libusb_get_bus_number(dev); // 总线编号
    uint8_t dev_number = libusb_get_device_address(dev); // 设备编号
    
    if (LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED == event) {
        FIBRE_LOG(D) << "device arrived: bus " << (int)bus_number << ", " << (int)dev_number;

        // add empty placeholder to the list of known devices
        known_devices_[bus_number << 8 | dev_number] = {
            .dev = libusb_ref_device(dev),
            .handle = nullptr
        };

        // 订阅
        for (auto& subscription: subscriptions_) {
            consider_device(dev, subscription);
        }

    } else if (LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT == event) {
        FIBRE_LOG(D) << "device left: bus " << (int)bus_number << ", " << (int)dev_number;

        auto it = known_devices_.find(bus_number << 8 | dev_number); // 迭代器

        if (it != known_devices_.end()) {
            // 端点
            for (auto& ep: it->second.ep_in) {
                ep->deinit();
            }
            // 端点
            for (auto& ep: it->second.ep_out) {
                ep->deinit();
            }
            if (it->second.handle) {
                libusb_close(it->second.handle);
            }

            known_devices_.erase(it);
        }

        libusb_unref_device(dev);

    } else {
        FIBRE_LOG(W) << "Unexpected event: " << event;
    }
    
    return 0;
}

// 轮询设备列表当前时刻
void LibusbDiscoverer::poll_devices_now() {
    FIBRE_LOG(D) << "poll_devices_now() called.";

    device_polling_timer_ = nullptr;

    libusb_device** list = nullptr; // 列表
    ssize_t n_devices = libusb_get_device_list(libusb_ctx_, &list); // n设备列表
    std::unordered_map<uint16_t, libusb_device*> current_devices; // 电流设备列表

    if (n_devices < 0) {
        FIBRE_LOG(W) << "libusb_get_device_list() failed.";
    } else {
        // 当前迭代的索引
        for (ssize_t i = 0; i < n_devices; ++i) {
            uint8_t bus_number = libusb_get_bus_number(list[i]); // 总线编号
            uint8_t dev_number = libusb_get_device_address(list[i]); // 设备编号
            current_devices[bus_number << 8 | dev_number] = list[i];
        }

        // Call on_hotplug for all new devices
        // 设备
        for (auto& dev: current_devices) {
            if (known_devices_.find(dev.first) == known_devices_.end()) {
                on_hotplug(dev.second, LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED);

                // Immediately forget about the devices that weren't opened on plugin.
                // The reason is this: On Windows the device address and even the
                // device pointer can remain equal across device reset. Since we don't
                // poll at infinite frequency This means we could miss a device reset.
                // To avoid this, we reinspect the all unopened devices on
                // every polling iteration.
                auto it = known_devices_.find(dev.first); // 迭代器
                if (it->second.handle == nullptr) {
                    known_devices_.erase(it);
                }
            }
        }

        // Call on_hotplug for all lost devices

        std::vector<libusb_device*> lost_devices; // 丢失设备列表

        // 设备
        for (auto& dev: known_devices_) {
            if (current_devices.find(dev.first) == current_devices.end()) {
                lost_devices.push_back(dev.second.dev);
            }
        }

        // 设备
        for (auto& dev: lost_devices) {
            on_hotplug(dev, LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT);
        }

        libusb_free_device_list(list, 1 /* unref the devices */);
    }

    // It's possible that the discoverer was deinited during this function.
    if (event_loop_) {
        device_polling_timer_ = event_loop_->call_later(kPollingIntervalMs * 0.001f,
            MEMBER_CB(this, poll_devices_now));
    }
}

// 判断设备，device 表示设备，subscription 表示订阅
void LibusbDiscoverer::consider_device(struct libusb_device *device, MyChannelDiscoveryContext* subscription) {
    uint8_t bus_number = libusb_get_bus_number(device); // 总线编号
    uint8_t dev_number = libusb_get_device_address(device); // 设备编号

    // 不匹配
    bool mismatch = (subscription->interface_specs.bus != -1 && bus_number != subscription->interface_specs.bus)
                 || (subscription->interface_specs.address != -1 && dev_number != subscription->interface_specs.address);

    if (mismatch) {
        return;
    }

    if (subscription->interface_specs.vendor_id != -1 || subscription->interface_specs.product_id != -1) {
        struct libusb_device_descriptor dev_desc; // 设备描述符
        int result = libusb_get_device_descriptor(device, &dev_desc); // 操作结果
        if (result != LIBUSB_SUCCESS) {
            FIBRE_LOG(W) << "Failed to get device descriptor: " << result;
        }

        mismatch = (subscription->interface_specs.vendor_id != -1 && dev_desc.idVendor != subscription->interface_specs.vendor_id)
                || (subscription->interface_specs.product_id != -1 && dev_desc.idProduct != subscription->interface_specs.product_id);

        if (mismatch) {
            return;
        }
    }
    
    struct libusb_config_descriptor* config_desc = nullptr; // 配置描述符

    if (libusb_get_active_config_descriptor(device, &config_desc) != LIBUSB_SUCCESS) {
        FIBRE_LOG(E) << "Failed to get active config descriptor: " << sys_err();
    } else {
        // 当前迭代的索引
        for (uint8_t i = 0; i < config_desc->bNumInterfaces; ++i) {
            // 当前迭代的索引
            for (int j = 0; j < config_desc->interface[i].num_altsetting; ++j) {
                // TODO: probably we should only chose one alt setting
                const struct libusb_interface_descriptor* intf_desc = &(config_desc->interface[i].altsetting[j]); // 接口描述符

                mismatch = (subscription->interface_specs.interface_class != -1 && intf_desc->bInterfaceClass != subscription->interface_specs.interface_class)
                        || (subscription->interface_specs.interface_subclass != -1 && intf_desc->bInterfaceSubClass != subscription->interface_specs.interface_subclass)
                        || (subscription->interface_specs.interface_protocol != -1 && intf_desc->bInterfaceProtocol != subscription->interface_specs.interface_protocol);
                if (mismatch) {
                    continue;
                }

                // We found a matching interface. Now find one bulk IN and one bulk OUT endpoint.
                const libusb_endpoint_descriptor* libusb_ep_in = nullptr; // libusb端点in
                const libusb_endpoint_descriptor* libusb_ep_out = nullptr; // libusb端点输出
                // 当前迭代的索引
                for (uint8_t k = 0; k < intf_desc->bNumEndpoints; ++k) {
                    if ((intf_desc->endpoint[k].bmAttributes & 0x03) == LIBUSB_TRANSFER_TYPE_BULK
                        && (intf_desc->endpoint[k].bEndpointAddress & 0x80) == LIBUSB_ENDPOINT_IN) {
                        libusb_ep_in = &intf_desc->endpoint[k];
                    } else if ((intf_desc->endpoint[k].bmAttributes & 0x03) == LIBUSB_TRANSFER_TYPE_BULK
                               && (intf_desc->endpoint[k].bEndpointAddress & 0x80) == LIBUSB_ENDPOINT_OUT) {
                        libusb_ep_out = &intf_desc->endpoint[k];
                    }
                }

                Device& my_dev = known_devices_[bus_number << 8 | dev_number]; // my设备

                // If the same device was already returned in a previous discovery
                // then it will already be open.

                if (!my_dev.handle) {
                    int result = libusb_open(device, &my_dev.handle); // 操作结果
                    if (LIBUSB_SUCCESS != result) {
                        FIBRE_LOG(E) << "Could not open USB device: " << result;
                        continue;
                    }
                }

                int result = libusb_claim_interface(my_dev.handle, i); // 操作结果
                if (LIBUSB_SUCCESS != result) {
                    FIBRE_LOG(E) << "Could not claim interface " << i << " on USB device: " << result;
                    continue;
                }

                size_t mtu = SIZE_MAX; // 最大传输单元

                LibusbBulkInEndpoint* ep_in = new LibusbBulkInEndpoint(); // 端点in
                if (libusb_ep_in && ep_in->init(this, my_dev.handle, libusb_ep_in->bEndpointAddress)) {
                    my_dev.ep_in.push_back(ep_in);
                    mtu = std::min(mtu, (size_t)libusb_ep_in->wMaxPacketSize);
                } else {
                    delete ep_in;
                    ep_in = nullptr;
                }

                LibusbBulkOutEndpoint* ep_out = new LibusbBulkOutEndpoint(); // 端点输出
                if (libusb_ep_out && ep_out->init(this, my_dev.handle, libusb_ep_out->bEndpointAddress)) {
                    my_dev.ep_out.push_back(ep_out);
                    mtu = std::min(mtu, (size_t)libusb_ep_out->wMaxPacketSize);
                } else {
                    delete ep_out;
                    ep_out = nullptr;
                }

                subscription->domain->add_channels({kFibreOk, ep_in, ep_out, mtu});
            }
        }

        libusb_free_config_descriptor(config_desc);
        config_desc = nullptr;
    }
}


/* LibusbBulkEndpoint --------------------------------------------------------*/

template<typename TRes>
// 初始化libusbtransport，parent 表示父对象，handle 表示句柄，endpoint_id 表示通信端点编号
bool LibusbBulkEndpoint<TRes>::init(LibusbDiscoverer* parent, libusb_device_handle* handle, uint8_t endpoint_id) {
    parent_ = parent;
    handle_ = handle;
    transfer_ = libusb_alloc_transfer(0);
    endpoint_id_ = endpoint_id;
    return true;
}

template<typename TRes>
// 反初始化
bool LibusbBulkEndpoint<TRes>::deinit() {
    if (completer_) {
        FIBRE_LOG(E) << "Transfer on EP " << as_hex(endpoint_id_) << " still in progress. This is gonna be messy.";
    }

    libusb_free_transfer(transfer_);
    transfer_ = nullptr;
    return true;
}

template<typename TRes>
// 启动传输，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
void LibusbBulkEndpoint<TRes>::start_transfer(bufptr_t buffer, TransferHandle* handle, Callback<void, TRes> completer) {
    if (handle) {
        *handle = reinterpret_cast<TransferHandle>(this);
    }

    if (completer_) {
        FIBRE_LOG(E) << "transfer already in progress";
        completer.invoke({kStreamError, nullptr});
        return;
    }

    if (!handle_) {
        FIBRE_LOG(E) << "device not open";
        completer.invoke({kStreamError, nullptr});
        return;
    }

    // direct_callback 表示直接回调函数，transfer 表示传输
    auto direct_callback = [](struct libusb_transfer* transfer){
        ((LibusbBulkEndpoint<TRes>*)transfer->user_data)->on_transfer_finished();
    };

    // This callback is used if we start our own libusb thread
    // separate from the application's event loop thread
    // indirect_callback 表示间接回调函数，transfer 表示传输
    auto indirect_callback = [](struct libusb_transfer* transfer){
        auto ep = (LibusbBulkEndpoint<TRes>*)transfer->user_data; // 端点
        ep->parent_->event_loop_->post(MEMBER_CB(ep, on_transfer_finished));
    };

    //FIBRE_LOG(D) << "transfer of size " << buffer.size();
    libusb_fill_bulk_transfer(transfer_, handle_, endpoint_id_,
        buffer.begin(), buffer.size(),
        parent_->using_sparate_libusb_thread_ ? indirect_callback : direct_callback,
        this, kBulkTimeoutMs);
    
    completer_ = completer;
    submit_transfer();
}

template<typename TRes>
// 取消传输，transfer_handle 表示用于识别或取消本次传输的句柄
void LibusbBulkEndpoint<TRes>::cancel_transfer(TransferHandle transfer_handle) {
    if (!completer_) {
        FIBRE_LOG(E) << "transfer not in progress";
        return;
    }

    libusb_cancel_transfer(transfer_);
}

template<typename TRes>
// 提交传输
void LibusbBulkEndpoint<TRes>::submit_transfer() {
    int result = libusb_submit_transfer(transfer_); // 操作结果
    if (LIBUSB_SUCCESS == result) {
        // ok
        FIBRE_LOG(T) << "started USB transfer on EP " << as_hex(endpoint_id_);
    } else if (LIBUSB_ERROR_NO_DEVICE == result) {
        FIBRE_LOG(W) << "couldn't start USB transfer on EP " << as_hex(endpoint_id_) << ": " << libusb_error_name(result);
        completer_.invoke_and_clear({kStreamClosed, nullptr});
    } else {
        FIBRE_LOG(W) << "couldn't start USB transfer on EP " << as_hex(endpoint_id_) << ": " << libusb_error_name(result);
        completer_.invoke_and_clear({kStreamError, nullptr});
    }
}

template<typename TRes>
// 传输已完成时的回调
void LibusbBulkEndpoint<TRes>::on_transfer_finished() {
    // We ignore timeouts here and just retry. If the application wishes to have
    // a timeout on the transfer it can just call cancel_transfer() after a while.
    if (transfer_->status == LIBUSB_TRANSFER_TIMED_OUT) {
        submit_transfer();
        return;
    }
    
    libusb_device* dev = libusb_get_device(handle_); // 设备

    StreamStatus status; // 状态

    if (transfer_->status == LIBUSB_TRANSFER_COMPLETED) {
        status = kStreamOk;
    } else if (transfer_->status == LIBUSB_TRANSFER_CANCELLED) {
        status = kStreamCancelled;
    } else {
        // The error that we get on device removal tends to be inaccurate.
        // Sometimes it's LIBUSB_TRANSFER_STALL, sometimes
        // LIBUSB_TRANSFER_ERROR. Therefore we just check if the device
        // is still present to determine which error code to return.
        // TODO: this detection doesn't really work. The device is still in the
        // device list at this point when it just got unplugged. For now we
        // just ignore transfer errors.

        bool found = false; // 已发现

        libusb_device** list; // 列表
        ssize_t n_devices = libusb_get_device_list(parent_->libusb_ctx_, &list); // n设备列表

        if (n_devices >= 0) {
            // 当前迭代的索引
            for (size_t i = 0; i < (size_t)n_devices; ++i) {
                if (list[i] == dev) {
                    // found = true;
                    break;
                }
            }
            libusb_free_device_list(list, 1);
        }

        if (found) {
            status = kStreamError;
        } else {
            FIBRE_LOG(D) << "device removed during transfer";
            status = kStreamClosed;
        }
    }

    (status == kStreamError ? FIBRE_LOG(W) : FIBRE_LOG(T))
        << "USB transfer on EP " << as_hex(endpoint_id_) << " finished with " << libusb_error_name(transfer_->status);

    if (status == kStreamClosed) {
        handle_ = nullptr; // Ensure that no new transfer is started
    }

    uint8_t* end = std::max(transfer_->buffer + transfer_->actual_length, transfer_->buffer); // 结束
    completer_.invoke_and_clear({status, end});
    
    // If libusb does hotplug detection itself then we don't need to handle
    // device removal here. Libusb will call the corresponding hotplug callback.
    if (status == kStreamClosed && !parent_->hotplug_callback_handle_) {
        if (!parent_->using_sparate_libusb_thread_) {
            FIBRE_LOG(E) << "It's not a good idea to unref the device from within this callback. This will probably hang.";
        }
        parent_->on_hotplug(dev, LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT);
    }
}
