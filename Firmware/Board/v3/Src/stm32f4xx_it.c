/**
 ******************************************************************************
 * @file    stm32f4xx_it.c
 * @brief   Interrupt Service Routines.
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
/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"
#include "stm32f4xx.h"
#include "stm32f4xx_it.h"
#include "cmsis_os.h"
#include <stdbool.h>

/* USER CODE BEGIN 0 */
#include <Drivers/STM32/stm32_system.h>
/* USER CODE END 0 */

/* External variables --------------------------------------------------------*/
extern PCD_HandleTypeDef hpcd_USB_OTG_FS; // 全速USB外设控制器句柄
extern ADC_HandleTypeDef hadc1; // ADC1外设句柄
extern ADC_HandleTypeDef hadc2; // ADC2外设句柄
extern ADC_HandleTypeDef hadc3; // ADC3外设句柄
extern CAN_HandleTypeDef hcan1; // CAN1外设句柄
extern DMA_HandleTypeDef hdma_spi3_tx; // DMA句柄SPI3发送
extern DMA_HandleTypeDef hdma_spi3_rx; // DMA句柄SPI3接收
extern SPI_HandleTypeDef hspi3; // SPI3外设句柄
extern TIM_HandleTypeDef htim5; // TIM5外设句柄
extern TIM_HandleTypeDef htim8; // TIM8外设句柄
extern DMA_HandleTypeDef hdma_uart4_rx; // DMA句柄UART4接收
extern DMA_HandleTypeDef hdma_uart4_tx; // DMA句柄UART4发送
extern DMA_HandleTypeDef hdma_usart2_rx; // DMA句柄USART2接收
extern DMA_HandleTypeDef hdma_usart2_tx; // DMA句柄USART2发送
extern UART_HandleTypeDef huart4; // UART4外设句柄
extern UART_HandleTypeDef huart2; // UART2外设句柄

extern TIM_HandleTypeDef htim14; // TIM14外设句柄

/******************************************************************************/
/*            Cortex-M4 Processor Interruption and Exception Handlers         */
/******************************************************************************/

/**
 * @brief This function handles Non maskable interrupt.
 */
// 不可屏蔽中断处理函数
void NMI_Handler(void)
{
    /* USER CODE BEGIN NonMaskableInt_IRQn 0 */
    COUNT_IRQ(NonMaskableInt_IRQn);
    /* USER CODE END NonMaskableInt_IRQn 0 */
    /* USER CODE BEGIN NonMaskableInt_IRQn 1 */

    /* USER CODE END NonMaskableInt_IRQn 1 */
}

__attribute__((used))
// 关闭PWM输出并保留故障现场的寄存器快照，stack_ptr 表示栈指针
void get_regs(void **stack_ptr)
{
    TIM1->BDTR &= ~(TIM_BDTR_AOE_Msk | TIM_BDTR_MOE_Msk); // disable M0 PWM
    TIM8->BDTR &= ~(TIM_BDTR_AOE_Msk | TIM_BDTR_MOE_Msk); // disable M1 PWM

    void *volatile r0 __attribute__((unused)) = stack_ptr[0]; // 异常入栈时的R0寄存器值
    void *volatile r1 __attribute__((unused)) = stack_ptr[1]; // 异常入栈时的R1寄存器值
    void *volatile r2 __attribute__((unused)) = stack_ptr[2]; // 异常入栈时的R2寄存器值
    void *volatile r3 __attribute__((unused)) = stack_ptr[3]; // 异常入栈时的R3寄存器值

    void *volatile r12 __attribute__((unused)) = stack_ptr[4]; // 异常入栈时的R12寄存器值
    // 异常现场保存的链接寄存器值
    void *volatile lr __attribute__((unused)) = stack_ptr[5]; // Link register
    // 程序计数器
    void *volatile pc __attribute__((unused)) = stack_ptr[6]; // Program counter
    // 异常现场保存的程序状态寄存器值
    void *volatile psr __attribute__((unused)) = stack_ptr[7]; // Program status register

    // 可配置故障状态寄存器的快照
    void *volatile cfsr __attribute__((unused)) = (void *)SCB->CFSR; // Configurable fault status register
    void *volatile cpacr __attribute__((unused)) = (void *)SCB->CPACR; // 协处理器访问控制寄存器的快照
    void *volatile fpccr __attribute__((unused)) = (void *)FPU->FPCCR;

    volatile bool preciserr __attribute__((unused)) = (uint32_t)cfsr & 0x200;
    volatile bool ibuserr __attribute__((unused)) = (uint32_t)cfsr & 0x100;

    volatile int stay_looping = 1; // 控制故障处理函数是否停留在调试循环中
    while (stay_looping)
        ;
}

/**
 * @brief This function handles Hard fault interrupt.
 */
__attribute__((naked))
// 硬件故障处理函数
void HardFault_Handler(void)
{
    __asm(" tst lr, #4     \n\t"
          " ite eq         \n\t"
          " mrseq r0, msp  \n\t"
          " mrsne r0, psp  \n\t"
          " b get_regs     \n\t");
}

/**
 * @brief This function handles Memory management fault.
 */
// 内存管理处理函数
void MemManage_Handler(void)
{
    /* USER CODE BEGIN MemoryManagement_IRQn 0 */
    COUNT_IRQ(MemoryManagement_IRQn);
    /* USER CODE END MemoryManagement_IRQn 0 */
    while (1) {
        /* USER CODE BEGIN W1_MemoryManagement_IRQn 0 */
        TIM1->BDTR &= ~(TIM_BDTR_AOE_Msk | TIM_BDTR_MOE_Msk); // disable M0 PWM
        TIM8->BDTR &= ~(TIM_BDTR_AOE_Msk | TIM_BDTR_MOE_Msk); // disable M1 PWM
        /* USER CODE END W1_MemoryManagement_IRQn 0 */
    }
    /* USER CODE BEGIN MemoryManagement_IRQn 1 */

    /* USER CODE END MemoryManagement_IRQn 1 */
}

/**
 * @brief This function handles Pre-fetch fault, memory access fault.
 */
// 总线故障处理函数
void BusFault_Handler(void)
{
    /* USER CODE BEGIN BusFault_IRQn 0 */
    COUNT_IRQ(BusFault_IRQn);
    /* USER CODE END BusFault_IRQn 0 */
    while (1) {
        /* USER CODE BEGIN W1_BusFault_IRQn 0 */
        TIM1->BDTR &= ~(TIM_BDTR_AOE_Msk | TIM_BDTR_MOE_Msk); // disable M0 PWM
        TIM8->BDTR &= ~(TIM_BDTR_AOE_Msk | TIM_BDTR_MOE_Msk); // disable M1 PWM
        /* USER CODE END W1_BusFault_IRQn 0 */
    }
    /* USER CODE BEGIN BusFault_IRQn 1 */

    /* USER CODE END BusFault_IRQn 1 */
}

/**
 * @brief This function handles Undefined instruction or illegal state.
 */
// 用量故障处理函数
void UsageFault_Handler(void)
{
    /* USER CODE BEGIN UsageFault_IRQn 0 */
    COUNT_IRQ(UsageFault_IRQn);
    /* USER CODE END UsageFault_IRQn 0 */
    while (1) {
        /* USER CODE BEGIN W1_UsageFault_IRQn 0 */
        TIM1->BDTR &= ~(TIM_BDTR_AOE_Msk | TIM_BDTR_MOE_Msk); // disable M0 PWM
        TIM8->BDTR &= ~(TIM_BDTR_AOE_Msk | TIM_BDTR_MOE_Msk); // disable M1 PWM
        /* USER CODE END W1_UsageFault_IRQn 0 */
    }
    /* USER CODE BEGIN UsageFault_IRQn 1 */

    /* USER CODE END UsageFault_IRQn 1 */
}

/**
 * @brief This function handles Debug monitor.
 */
// 调试Mon处理函数
void DebugMon_Handler(void)
{
    /* USER CODE BEGIN DebugMonitor_IRQn 0 */
    COUNT_IRQ(DebugMonitor_IRQn);
    /* USER CODE END DebugMonitor_IRQn 0 */
    /* USER CODE BEGIN DebugMonitor_IRQn 1 */

    /* USER CODE END DebugMonitor_IRQn 1 */
}

/**
 * @brief This function handles System tick timer.
 */
// 系统节拍处理函数
void SysTick_Handler(void)
{
    /* USER CODE BEGIN SysTick_IRQn 0 */
    COUNT_IRQ(SysTick_IRQn);
    /* USER CODE END SysTick_IRQn 0 */
    osSystickHandler();
    /* USER CODE BEGIN SysTick_IRQn 1 */

    /* USER CODE END SysTick_IRQn 1 */
}

/******************************************************************************/
/* STM32F4xx Peripheral Interrupt Handlers                                    */
/* Add here the Interrupt Handlers for the used peripherals.                  */
/* For the available peripheral interrupt handler names,                      */
/* please refer to the startup file (startup_stm32f4xx.s).                    */
/******************************************************************************/

/**
 * @brief This function handles DMA1 stream0 global interrupt.
 */
// 处理DMA1_Stream0中断
void DMA1_Stream0_IRQHandler(void)
{
    /* USER CODE BEGIN DMA1_Stream0_IRQn 0 */
    COUNT_IRQ(DMA1_Stream0_IRQn);
    /* USER CODE END DMA1_Stream0_IRQn 0 */
    HAL_DMA_IRQHandler(&hdma_spi3_rx);
    /* USER CODE BEGIN DMA1_Stream0_IRQn 1 */

    /* USER CODE END DMA1_Stream0_IRQn 1 */
}

/**
 * @brief This function handles DMA1 stream2 global interrupt.
 */
// 处理DMA1_Stream2中断
void DMA1_Stream2_IRQHandler(void)
{
    /* USER CODE BEGIN DMA1_Stream2_IRQn 0 */
    COUNT_IRQ(DMA1_Stream2_IRQn);
    /* USER CODE END DMA1_Stream2_IRQn 0 */
    HAL_DMA_IRQHandler(&hdma_uart4_rx);
    /* USER CODE BEGIN DMA1_Stream2_IRQn 1 */

    /* USER CODE END DMA1_Stream2_IRQn 1 */
}

/**
 * @brief This function handles DMA1 stream4 global interrupt.
 */
// 处理DMA1_Stream4中断
void DMA1_Stream4_IRQHandler(void)
{
    /* USER CODE BEGIN DMA1_Stream4_IRQn 0 */
    COUNT_IRQ(DMA1_Stream4_IRQn);
    /* USER CODE END DMA1_Stream4_IRQn 0 */
    HAL_DMA_IRQHandler(&hdma_uart4_tx);
    /* USER CODE BEGIN DMA1_Stream4_IRQn 1 */

    /* USER CODE END DMA1_Stream4_IRQn 1 */
}

/**
 * @brief This function handles DMA1 stream5 global interrupt.
 */
// 处理DMA1_Stream5中断
void DMA1_Stream5_IRQHandler(void)
{
    /* USER CODE BEGIN DMA1_Stream5_IRQn 0 */
    COUNT_IRQ(DMA1_Stream5_IRQn);
    /* USER CODE END DMA1_Stream5_IRQn 0 */
    HAL_DMA_IRQHandler(&hdma_usart2_rx);
    /* USER CODE BEGIN DMA1_Stream5_IRQn 1 */

    /* USER CODE END DMA1_Stream5_IRQn 1 */
}

/**
 * @brief This function handles DMA1 stream6 global interrupt.
 */
// 处理DMA1_Stream6中断
void DMA1_Stream6_IRQHandler(void)
{
    /* USER CODE BEGIN DMA1_Stream6_IRQn 0 */
    COUNT_IRQ(DMA1_Stream6_IRQn);
    /* USER CODE END DMA1_Stream6_IRQn 0 */
    HAL_DMA_IRQHandler(&hdma_usart2_tx);
    /* USER CODE BEGIN DMA1_Stream6_IRQn 1 */

    /* USER CODE END DMA1_Stream6_IRQn 1 */
}

/**
 * @brief This function handles DMA1 stream7 global interrupt.
 */
// 处理DMA1_Stream7中断
void DMA1_Stream7_IRQHandler(void)
{
    /* USER CODE BEGIN DMA1_Stream7_IRQn 0 */
    COUNT_IRQ(DMA1_Stream7_IRQn);
    /* USER CODE END DMA1_Stream7_IRQn 0 */
    HAL_DMA_IRQHandler(&hdma_spi3_tx);
    /* USER CODE BEGIN DMA1_Stream7_IRQn 1 */

    /* USER CODE END DMA1_Stream7_IRQn 1 */
}

/**
 * @brief This function handles CAN1 TX interrupts.
 */
// 处理CAN1_TX中断
void CAN1_TX_IRQHandler(void)
{
    /* USER CODE BEGIN CAN1_TX_IRQn 0 */
    COUNT_IRQ(CAN1_TX_IRQn);
    /* USER CODE END CAN1_TX_IRQn 0 */
    HAL_CAN_IRQHandler(&hcan1);
    /* USER CODE BEGIN CAN1_TX_IRQn 1 */

    /* USER CODE END CAN1_TX_IRQn 1 */
}

/**
 * @brief This function handles CAN1 RX0 interrupts.
 */
// 处理CAN1_RX0中断
void CAN1_RX0_IRQHandler(void)
{
    /* USER CODE BEGIN CAN1_RX0_IRQn 0 */
    COUNT_IRQ(CAN1_RX0_IRQn);
    /* USER CODE END CAN1_RX0_IRQn 0 */
    HAL_CAN_IRQHandler(&hcan1);
    /* USER CODE BEGIN CAN1_RX0_IRQn 1 */

    /* USER CODE END CAN1_RX0_IRQn 1 */
}

/**
 * @brief This function handles CAN1 RX1 interrupt.
 */
// 处理CAN1_RX1中断
void CAN1_RX1_IRQHandler(void)
{
    /* USER CODE BEGIN CAN1_RX1_IRQn 0 */
    COUNT_IRQ(CAN1_RX1_IRQn);
    /* USER CODE END CAN1_RX1_IRQn 0 */
    HAL_CAN_IRQHandler(&hcan1);
    /* USER CODE BEGIN CAN1_RX1_IRQn 1 */

    /* USER CODE END CAN1_RX1_IRQn 1 */
}

/**
 * @brief This function handles CAN1 SCE interrupt.
 */
// 处理CAN1_SCE中断
void CAN1_SCE_IRQHandler(void)
{
    /* USER CODE BEGIN CAN1_SCE_IRQn 0 */
    COUNT_IRQ(CAN1_SCE_IRQn);
    /* USER CODE END CAN1_SCE_IRQn 0 */
    HAL_CAN_IRQHandler(&hcan1);
    /* USER CODE BEGIN CAN1_SCE_IRQn 1 */

    /* USER CODE END CAN1_SCE_IRQn 1 */
}

/**
 * @brief This function handles USART2 global interrupt.
 */
// 处理USART2中断
void USART2_IRQHandler(void)
{
    /* USER CODE BEGIN USART2_IRQn 0 */

    /* USER CODE END USART2_IRQn 0 */
    HAL_UART_IRQHandler(&huart2);
    /* USER CODE BEGIN USART2_IRQn 1 */

    /* USER CODE END USART2_IRQn 1 */
}

/**
 * @brief This function handles TIM8 trigger and commutation interrupts and TIM14 global interrupt.
 */
// 处理TIM8_TRG_COM_TIM14中断
void TIM8_TRG_COM_TIM14_IRQHandler(void)
{
    /* USER CODE BEGIN TIM8_TRG_COM_TIM14_IRQn 0 */
    COUNT_IRQ(TIM8_TRG_COM_TIM14_IRQn);
    /* USER CODE END TIM8_TRG_COM_TIM14_IRQn 0 */
    HAL_TIM_IRQHandler(&htim8);
    HAL_TIM_IRQHandler(&htim14);
    /* USER CODE BEGIN TIM8_TRG_COM_TIM14_IRQn 1 */

    /* USER CODE END TIM8_TRG_COM_TIM14_IRQn 1 */
}

/**
 * @brief This function handles SPI3 global interrupt.
 */
// 处理SPI3中断
void SPI3_IRQHandler(void)
{
    /* USER CODE BEGIN SPI3_IRQn 0 */
    COUNT_IRQ(SPI3_IRQn);
    /* USER CODE END SPI3_IRQn 0 */
    HAL_SPI_IRQHandler(&hspi3);
    /* USER CODE BEGIN SPI3_IRQn 1 */

    /* USER CODE END SPI3_IRQn 1 */
}

/**
 * @brief This function handles UART4 global interrupt.
 */
// 处理UART4中断
void UART4_IRQHandler(void)
{
    /* USER CODE BEGIN UART4_IRQn 0 */
    COUNT_IRQ(UART4_IRQn);
    /* USER CODE END UART4_IRQn 0 */
    HAL_UART_IRQHandler(&huart4);
    /* USER CODE BEGIN UART4_IRQn 1 */

    /* USER CODE END UART4_IRQn 1 */
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
