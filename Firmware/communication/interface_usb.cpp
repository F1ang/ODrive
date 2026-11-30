
#include "interface_usb.h"
#include "ascii_protocol.hpp"

#include <MotorControl/utils.hpp>

#include <fibre/async_stream.hpp>
#include <fibre/../../legacy_protocol.hpp>
#include <usbd_cdc.h>
#include <usbd_cdc_if.h>
#include <usb_device.h>
#include <cmsis_os.h>
#include <freertos_vars.h>

#include <odrive_main.h>

osThreadId usb_thread; // USB线程
const uint32_t stack_size_usb_thread = 4096; // 栈大小USB线程 | Bytes
USBStats_t usb_stats_; // USB统计

namespace fibre {

class Stm32UsbTxStream : public AsyncStreamSink {
public:
    // 初始化STM32USB发送数据流实例，endpoint_num 表示端点编号
    Stm32UsbTxStream(uint8_t endpoint_num) : endpoint_num_(endpoint_num) {}

    void start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) final; // 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_write(TransferHandle transfer_handle) final; // 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄
    void did_finish(); // 已完成

    const uint8_t endpoint_num_; // 端点编号
    bool connected_ = false; // 已连接
    Callback<void, WriteResult> completer_; // 完成回调
    const uint8_t* tx_end_ = nullptr; // 发送区间的尾后位置
};

class Stm32UsbRxStream : public AsyncStreamSource {
public:
    // 初始化STM32USB接收数据流实例，endpoint_num 表示端点编号
    Stm32UsbRxStream(uint8_t endpoint_num) : endpoint_num_(endpoint_num) {}

    void start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) final; // 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_read(TransferHandle transfer_handle) final; // 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄
    void did_finish(); // 已完成
    
    const uint8_t endpoint_num_; // 端点编号
    bool connected_ = false; // 已连接
    Callback<void, ReadResult> completer_; // 完成回调
    uint8_t* rx_end_ = nullptr; // 接收区间的尾后位置
};

}

using namespace fibre;

// 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
void Stm32UsbTxStream::start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) {
    if (handle) {
        *handle = reinterpret_cast<TransferHandle>(this);
    }

    if (!connected_) {
        completer.invoke({kStreamClosed, buffer.begin()});
        return;
    }

    // Note on MTU: on the physical layer, a full speed device can transmit up
    // to 64 bytes of payload per bulk package. However a single logical
    // transfer can consist of multiple 64 byte packets terminated by a 0 byte
    // packet. Currently we don't implement this segmentation. Therefore we
    // must ensure that all packets are < 64 bytes, otherwise the host will wait
    // for more.
    if (buffer.size() >= USB_TX_DATA_SIZE) {
        completer.invoke({kStreamError, buffer.begin()});
        return;
    }

    if (completer_ || tx_end_) {
        completer.invoke({kStreamError, buffer.begin()});
        return;
    }

    completer_ = completer;
    tx_end_ = buffer.end();

    if (
#if HW_VERSION_MAJOR == 3 // TODO: remove preprocessor switch
        CDC_Transmit_FS
#elif HW_VERSION_MAJOR == 4
        CDC_Transmit_HS
#else
#error "not supported"
#endif
        (const_cast<uint8_t*>(buffer.begin()), buffer.size(), endpoint_num_) != USBD_OK) {
        tx_end_ = nullptr;
        completer_.invoke_and_clear({kStreamError, buffer.begin()});
    }
}

// 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄
void Stm32UsbTxStream::cancel_write(TransferHandle transfer_handle) {
    // not implemented
}

// 已完成
void Stm32UsbTxStream::did_finish() {
    const uint8_t* tx_end = tx_end_; // 发送区间的尾后位置
    tx_end_ = nullptr;
    completer_.invoke_and_clear({connected_ ? kStreamOk : kStreamClosed, tx_end});
}

// 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
void Stm32UsbRxStream::start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) {
    if (handle) {
        *handle = reinterpret_cast<TransferHandle>(this);
    }

    if (!connected_) {
        completer.invoke({kStreamClosed, buffer.begin()});
        return;
    }

    if (completer_ || rx_end_) {
        completer.invoke({kStreamError, buffer.begin()});
        return;
    }

    completer_ = completer;
    rx_end_ = buffer.begin(); // the pointer is updated at the end of the transfer

    if (USBD_CDC_ReceivePacket(&usb_dev_handle, buffer.begin(), buffer.size(), endpoint_num_) != USBD_OK) {
        rx_end_ = nullptr;
        completer_.invoke_and_clear({kStreamError, buffer.begin()});
        return;
    }
}

// 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄
void Stm32UsbRxStream::cancel_read(TransferHandle transfer_handle) {
    // not implemented
}

// 已完成
void Stm32UsbRxStream::did_finish() {
    uint8_t* rx_end = rx_end_; // 接收区间的尾后位置
    rx_end_ = nullptr;
    completer_.invoke_and_clear({connected_ ? kStreamOk : kStreamClosed, rx_end});
}

Stm32UsbTxStream usb_cdc_tx_stream(CDC_IN_EP); // USBCDC发送数据流
Stm32UsbTxStream usb_native_tx_stream(ODRIVE_IN_EP); // USB原生发送数据流
Stm32UsbRxStream usb_cdc_rx_stream(CDC_OUT_EP); // USBCDC接收数据流
Stm32UsbRxStream usb_native_rx_stream(ODRIVE_OUT_EP); // USB原生接收数据流

LegacyProtocolStreamBased fibre_over_cdc(&usb_cdc_rx_stream, &usb_cdc_tx_stream); // Fibre过载CDC
LegacyProtocolPacketBased fibre_over_usb(&usb_native_rx_stream, &usb_native_tx_stream, USB_TX_DATA_SIZE - 1); // Fibre过载USB | See note on MTU above

fibre::AsyncStreamSinkMultiplexer<2> usb_cdc_tx_multiplexer(usb_cdc_tx_stream); // USBCDC发送多路选择器
fibre::BufferedStreamSink<64> usb_cdc_stdout_sink(usb_cdc_tx_multiplexer); // USBCDC标准输出接收端 | Used in communication.cpp
AsciiProtocol ascii_over_cdc(&usb_cdc_rx_stream, &usb_cdc_tx_multiplexer); // ASCII过载CDC

bool usb_cdc_stdout_pending = false; // USBCDC标准输出待处理

// USB服务端线程，ctx 表示调用方传递的上下文
static void usb_server_thread(void * ctx) {
    (void) ctx;
 
    for (;;) {
        osEvent event = osMessageGet(usb_event_queue, osWaitForever); // 事件

        if (event.status != osEventMessage) {
            continue;
        }

        usb_stats_.rx_cnt++;

        switch (event.value.v) {
            case 1: { // USB connected event
                usb_cdc_tx_stream.connected_ = true;
                usb_native_tx_stream.connected_ = true;
                usb_cdc_rx_stream.connected_ = true;
                usb_native_rx_stream.connected_ = true;

                fibre_over_usb.start({});

                if (odrv.config_.usb_cdc_protocol == ODrive::STREAM_PROTOCOL_TYPE_FIBRE) {
                    fibre_over_cdc.start({});
                } else if (odrv.config_.usb_cdc_protocol == ODrive::STREAM_PROTOCOL_TYPE_ASCII
                        || odrv.config_.usb_cdc_protocol == ODrive::STREAM_PROTOCOL_TYPE_ASCII_AND_STDOUT) {
                    ascii_over_cdc.start();
                }
            } break;

            case 2: { // USB disconnected event
                usb_cdc_tx_stream.connected_ = false;
                usb_native_tx_stream.connected_ = false;
                usb_cdc_rx_stream.connected_ = false;
                usb_native_rx_stream.connected_ = false;
                usb_cdc_tx_stream.did_finish();
                usb_native_tx_stream.did_finish();
                usb_cdc_rx_stream.did_finish();
                usb_native_rx_stream.did_finish();
            } break;

            case 3: { // TX on CDC interface done
                usb_cdc_tx_stream.did_finish();
            } break;

            case 4: { // TX on custom interface done
                usb_native_tx_stream.did_finish();
            } break;

            case 5: { // RX on CDC interface done
                usb_cdc_rx_stream.did_finish();
            } break;

            case 6: { // RX on custom interface done
                usb_native_rx_stream.did_finish();
            } break;

            case 7: { // stdout has data
                usb_cdc_stdout_pending = false;
                usb_cdc_stdout_sink.maybe_start_async_write();
            } break;
        }
    }
}

// Called from CDC_Receive_FS callback function, this allows the communication
// thread to handle the incoming data
// USB接收处理数据包，buf 表示缓冲区，len 表示长度，endpoint_pair 表示端点对
void usb_rx_process_packet(uint8_t *buf, uint32_t len, uint8_t endpoint_pair) {
    if (endpoint_pair == CDC_OUT_EP && usb_cdc_rx_stream.rx_end_) {
        usb_cdc_rx_stream.rx_end_ += len;
        osMessagePut(usb_event_queue, 5, 0);
    } else if (endpoint_pair == ODRIVE_OUT_EP && usb_native_rx_stream.rx_end_) {
        usb_native_rx_stream.rx_end_ += len;
        osMessagePut(usb_event_queue, 6, 0);
    }
}

// 启动USB服务端
void start_usb_server() {
    // Start USB communication thread
    osThreadDef(usb_server_thread_def, usb_server_thread, osPriorityNormal, 0, stack_size_usb_thread / sizeof(StackType_t));
    usb_thread = osThreadCreate(osThread(usb_server_thread_def), NULL);
}
