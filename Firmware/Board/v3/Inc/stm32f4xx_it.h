/**
  ******************************************************************************
  * @file    stm32f4xx_it.h
  * @brief   This file contains the headers of the interrupt handlers.
  ******************************************************************************
  *
  * COPYRIGHT(c) 2018 STMicroelectronics
  *
  * Redistribution and use in source and binary forms, with or without modification,
  * are permitted provided that the following conditions are met:
  *   1. Redistributions of source code must retain the above copyright notice,
  *      this list of conditions and the following disclaimer.
  *   2. Redistributions in binary form must reproduce the above copyright notice,
  *      this list of conditions and the following disclaimer in the documentation
  *      and/or other materials provided with the distribution.
  *   3. Neither the name of STMicroelectronics nor the names of its contributors
  *      may be used to endorse or promote products derived from this software
  *      without specific prior written permission.
  *
  * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
  * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
  * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
  * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
  * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
  * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
  * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
  * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
  * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
  *
  ******************************************************************************
  */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __STM32F4xx_IT_H
#define __STM32F4xx_IT_H

#ifdef __cplusplus
 extern "C" {
#endif 

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"
#include "main.h"
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */

void NMI_Handler(void); // 不可屏蔽中断处理函数
void HardFault_Handler(void); // 硬件故障处理函数
void MemManage_Handler(void); // 内存管理处理函数
void BusFault_Handler(void); // 总线故障处理函数
void UsageFault_Handler(void); // 用量故障处理函数
void DebugMon_Handler(void); // 调试Mon处理函数
void SysTick_Handler(void); // 系统节拍处理函数
void DMA1_Stream0_IRQHandler(void); // 处理DMA1_Stream0中断
void DMA1_Stream2_IRQHandler(void); // 处理DMA1_Stream2中断
void DMA1_Stream4_IRQHandler(void); // 处理DMA1_Stream4中断
void DMA1_Stream5_IRQHandler(void); // 处理DMA1_Stream5中断
void DMA1_Stream6_IRQHandler(void); // 处理DMA1_Stream6中断
void DMA1_Stream7_IRQHandler(void); // 处理DMA1_Stream7中断
//void ADC_IRQHandler(void);
// 处理CAN1_TX中断
void CAN1_TX_IRQHandler(void);
void CAN1_RX0_IRQHandler(void); // 处理CAN1_RX0中断
void CAN1_RX1_IRQHandler(void); // 处理CAN1_RX1中断
void CAN1_SCE_IRQHandler(void); // 处理CAN1_SCE中断
void USART2_IRQHandler(void); // 处理USART2中断
void TIM8_TRG_COM_TIM14_IRQHandler(void); // 处理TIM8_TRG_COM_TIM14中断
void TIM5_IRQHandler(void); // 处理TIM5中断
void SPI3_IRQHandler(void); // 处理SPI3中断
void UART4_IRQHandler(void); // 处理UART4中断
void OTG_FS_IRQHandler(void); // 处理OTG_FS中断

#ifdef __cplusplus
}
#endif

#endif /* __STM32F4xx_IT_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
