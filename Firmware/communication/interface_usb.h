#ifndef __INTERFACE_USB_HPP
#define __INTERFACE_USB_HPP

#ifdef __cplusplus
extern "C" {
#endif

#include <cmsis_os.h>
#include <stdint.h>

extern osThreadId usb_thread; // USB线程
extern const uint32_t stack_size_usb_thread; // 栈大小USB线程

typedef struct {
    uint32_t rx_cnt; // 接收计数
    uint32_t tx_cnt; // 发送计数
    uint32_t tx_overrun_cnt; // 发送溢出计数
} USBStats_t;

extern USBStats_t usb_stats_; // USB统计

void usb_rx_process_packet(uint8_t *buf, uint32_t len,
                           uint8_t endpoint_pair); // USB接收处理数据包，buf 表示缓冲区，len 表示长度，endpoint_pair 表示端点对
void start_usb_server(void); // 启动USB服务端

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
#include <fibre/../../stream_utils.hpp>
extern fibre::BufferedStreamSink<64> usb_cdc_stdout_sink; // USBCDC标准输出接收端
extern bool usb_cdc_stdout_pending; // USBCDC标准输出待处理
#endif

#endif // __INTERFACE_USB_HPP
