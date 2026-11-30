/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __FREERTOS_H
#define __FREERTOS_H

// TODO: this header is weird. Move these declarations to somewhere else.

// List of semaphores
extern osSemaphoreId sem_usb_irq; // 信号量USB中断
extern osMessageQId uart_event_queue; // UART事件队列
extern osMessageQId usb_event_queue; // USB事件队列
extern osSemaphoreId sem_can; // 信号量CAN

extern osThreadId defaultTaskHandle; // 默认任务句柄
extern const uint32_t stack_size_default_task; // 栈大小默认任务

#endif /* __FREERTOS_H */