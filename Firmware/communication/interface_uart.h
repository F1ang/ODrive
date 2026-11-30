#ifndef __INTERFACE_UART_HPP
#define __INTERFACE_UART_HPP


#ifdef __cplusplus
extern "C" {
#endif

#include <cmsis_os.h>
#include "usart.h"

extern osThreadId uart_thread; // UART线程
extern const uint32_t stack_size_uart_thread; // 栈大小UART线程

void start_uart_server(UART_HandleTypeDef* huart); // 启动UART服务端，huart 为UART外设句柄
void uart_poll(void); // UART轮询

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
#include <fibre/../../stream_utils.hpp>
extern fibre::BufferedStreamSink<64> uart0_stdout_sink; // UART0标准输出接收端
extern bool uart0_stdout_pending; // UART0标准输出待处理
#endif

#endif // __INTERFACE_UART_HPP
