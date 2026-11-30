
#include "interface_uart.h"

#include "ascii_protocol.hpp"

#include <MotorControl/utils.hpp>

#include <fibre/async_stream.hpp>
#include <fibre/../../legacy_protocol.hpp>
#include <usart.h>
#include <cmsis_os.h>
#include <freertos_vars.h>
#include <odrive_main.h>

#define UART_TX_BUFFER_SIZE 64  // UART发送缓冲区大小
#define UART_RX_BUFFER_SIZE 64  // UART接收缓冲区大小

// DMA open loop continous circular buffer
// 1ms delay periodic, chase DMA ptr around
static uint8_t dma_rx_buffer[UART_RX_BUFFER_SIZE]; // DMA接收缓冲区
static uint32_t dma_last_rcv_idx; // DMA上次接收索引

osThreadId uart_thread = 0; // UART线程
static UART_HandleTypeDef* huart_ = nullptr; // UART外设句柄
const uint32_t stack_size_uart_thread = 4096; // 栈大小UART线程 | Bytes

namespace fibre {

class Stm32UartTxStream : public AsyncStreamSink {
public:
    // 初始化STM32UART发送数据流实例，huart 为UART外设句柄
    Stm32UartTxStream(UART_HandleTypeDef* huart) : huart_(huart) {}

    void start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) final; // 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_write(TransferHandle transfer_handle) final; // 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄
    void did_finish(); // 已完成

    UART_HandleTypeDef *huart_; // UART外设句柄
    Callback<void, WriteResult> completer_; // 完成回调
    const uint8_t* tx_end_ = nullptr; // 发送区间的尾后位置
};

class Stm32UartRxStream : public AsyncStreamSource {
public:
    void start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) final; // 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
    void cancel_read(TransferHandle transfer_handle) final; // 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄
    void did_receive(uint8_t* buffer, size_t length); // 已接收，buffer 表示缓冲区，length 表示长度

    Callback<void, ReadResult> completer_; // 完成回调
    bufptr_t rx_buf_ = {nullptr, nullptr}; // 接收数据缓冲区
};

}

using namespace fibre;

// 发起异步写入，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
void Stm32UartTxStream::start_write(cbufptr_t buffer, TransferHandle* handle, Callback<void, WriteResult> completer) {
    size_t chunk = std::min(buffer.size(), (size_t)UART_TX_BUFFER_SIZE); // 数据块

    completer_ = completer;
    tx_end_ = buffer.begin() + chunk;

    if (handle) {
        *handle = reinterpret_cast<TransferHandle>(this);
    }

    if (HAL_UART_Transmit_DMA(huart_, const_cast<uint8_t*>(buffer.begin()), chunk) != HAL_OK) {
        completer_ = nullptr;
        tx_end_ = nullptr;
        completer.invoke({kStreamError, buffer.begin()});
    }
}

// 取消尚未完成的写入，transfer_handle 表示用于识别或取消本次传输的句柄
void Stm32UartTxStream::cancel_write(TransferHandle transfer_handle) {
    // not implemented
}

// 已完成
void Stm32UartTxStream::did_finish() {
    const uint8_t* tx_end = tx_end_; // 发送区间的尾后位置
    tx_end_ = nullptr;
    completer_.invoke_and_clear({kStreamOk, tx_end});
}

// 发起异步读取，buffer 表示缓冲区，handle 表示句柄，completer 表示完成回调
void Stm32UartRxStream::start_read(bufptr_t buffer, TransferHandle* handle, Callback<void, ReadResult> completer) {
    completer_ = completer;
    rx_buf_ = buffer;
    if (handle) {
        *handle = reinterpret_cast<TransferHandle>(this);
    }
}

// 取消尚未完成的读取，transfer_handle 表示用于识别或取消本次传输的句柄
void Stm32UartRxStream::cancel_read(TransferHandle transfer_handle) {
    // not implemented
}

// 已接收，buffer 表示缓冲区，length 表示长度
void Stm32UartRxStream::did_receive(uint8_t* buffer, size_t length) {
    // This can be called even if there was no RX operation in progress

    bufptr_t rx_buf = rx_buf_; // 接收数据缓冲区

    if (completer_ && rx_buf.begin()) {
        rx_buf_ = {nullptr, nullptr};
        size_t chunk = std::min(length, rx_buf.size()); // 数据块
        memcpy(rx_buf.begin(), buffer, chunk);
        completer_.invoke_and_clear({kStreamOk, rx_buf.begin() + chunk});
    }
}

Stm32UartTxStream uart_tx_stream(huart_); // UART发送数据流
Stm32UartRxStream uart_rx_stream; // UART接收数据流

LegacyProtocolStreamBased fibre_over_uart(&uart_rx_stream, &uart_tx_stream); // Fibre过载UART

fibre::AsyncStreamSinkMultiplexer<2> uart_tx_multiplexer(uart_tx_stream); // UART发送多路选择器
fibre::BufferedStreamSink<64> uart0_stdout_sink(uart_tx_multiplexer); // UART0标准输出接收端 | Used in communication.cpp
AsciiProtocol ascii_over_uart(&uart_rx_stream, &uart_tx_multiplexer); // ASCII过载UART

bool uart0_stdout_pending = false; // UART0标准输出待处理

// UART服务端线程，ctx 表示调用方传递的上下文
static void uart_server_thread(void * ctx) {
    (void) ctx;

    if (odrv.config_.uart0_protocol == ODrive::STREAM_PROTOCOL_TYPE_FIBRE) {
        fibre_over_uart.start({});
    } else if (odrv.config_.uart0_protocol == ODrive::STREAM_PROTOCOL_TYPE_ASCII
            || odrv.config_.uart0_protocol == ODrive::STREAM_PROTOCOL_TYPE_ASCII_AND_STDOUT) {
        ascii_over_uart.start();
    }

    for (;;) {
        osEvent event = osMessageGet(uart_event_queue, osWaitForever); // 事件

        if (event.status != osEventMessage) {
            continue;
        }

        switch (event.value.v) {
            case 1: {
                // This event is triggered by the control loop at 8kHz. This should be
                // enough for most applications.
                // At 1Mbaud/s that corresponds to at most 12.5 bytes which can arrive
                // during the sleep period.

                // Check for UART errors and restart receive DMA transfer if required
                if (huart_->RxState != HAL_UART_STATE_BUSY_RX) {
                    HAL_UART_AbortReceive(huart_);
                    HAL_UART_Receive_DMA(huart_, dma_rx_buffer, sizeof(dma_rx_buffer));
                    dma_last_rcv_idx = 0;
                }
                // Fetch the circular buffer "write pointer", where it would write next
                uint32_t new_rcv_idx = UART_RX_BUFFER_SIZE - huart_->hdmarx->Instance->NDTR; // 新接收索引
                if (new_rcv_idx > UART_RX_BUFFER_SIZE) { // defensive programming
                    continue;
                }

                // Process bytes in one or two chunks (two in case there was a wrap)
                if (new_rcv_idx < dma_last_rcv_idx) {
                    uart_rx_stream.did_receive(dma_rx_buffer + dma_last_rcv_idx,
                            UART_RX_BUFFER_SIZE - dma_last_rcv_idx);
                    dma_last_rcv_idx = 0;
                }
                if (new_rcv_idx > dma_last_rcv_idx) {
                    uart_rx_stream.did_receive(dma_rx_buffer + dma_last_rcv_idx,
                            new_rcv_idx - dma_last_rcv_idx);
                    dma_last_rcv_idx = new_rcv_idx;
                }
            } break;

            case 2: {
                uart_tx_stream.did_finish();
            } break;

            case 3: { // stdout has data
                uart0_stdout_pending = false;
                uart0_stdout_sink.maybe_start_async_write();
            } break;
        }
    }
}

// TODO: allow multiple UART server instances
// 启动UART服务端，huart 为UART外设句柄
void start_uart_server(UART_HandleTypeDef* huart) {
    huart_ = huart;
    uart_tx_stream.huart_ = huart;

    // DMA is set up to receive in a circular buffer forever.
    // We dont use interrupts to fetch the data, instead we periodically read
    // data out of the circular buffer into a parse buffer, controlled by a state machine
    HAL_UART_Receive_DMA(huart_, dma_rx_buffer, sizeof(dma_rx_buffer));
    dma_last_rcv_idx = 0;

    // Start UART communication thread
    osThreadDef(uart_server_thread_def, uart_server_thread, osPriorityNormal, 0, stack_size_uart_thread / sizeof(StackType_t) /* the ascii protocol needs considerable stack space */);
    uart_thread = osThreadCreate(osThread(uart_server_thread_def), NULL);
}

// UART轮询
void uart_poll() {
    if (uart_thread) { // the thread is only started if UART is enabled
        osMessagePut(uart_event_queue, 1, 0);
    }
}

// HALUART发送完成回调函数，huart 为UART外设句柄
void HAL_UART_TxCpltCallback(UART_HandleTypeDef* huart) {
    if (huart == huart_) {
        osMessagePut(uart_event_queue, 2, 0);
    }
}
