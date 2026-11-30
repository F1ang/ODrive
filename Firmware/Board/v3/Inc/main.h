/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * This notice applies to any and all portions of this file
  * that are not between comment pairs USER CODE BEGIN and
  * USER CODE END. Other portions of this file, whether 
  * inserted by the user or by software development tools
  * are owned by their respective copyright owners.
  *
  * Copyright (c) 2018 STMicroelectronics International N.V. 
  * All rights reserved.
  *
  * Redistribution and use in source and binary forms, with or without 
  * modification, are permitted, provided that the following conditions are met:
  *
  * 1. Redistribution of source code must retain the above copyright notice, 
  *    this list of conditions and the following disclaimer.
  * 2. Redistributions in binary form must reproduce the above copyright notice,
  *    this list of conditions and the following disclaimer in the documentation
  *    and/or other materials provided with the distribution.
  * 3. Neither the name of STMicroelectronics nor the names of other 
  *    contributors to this software may be used to endorse or promote products 
  *    derived from this software without specific written permission.
  * 4. This software, including modifications and/or derivative works of this 
  *    software, must execute solely and exclusively on microcontroller or
  *    microprocessor devices manufactured by or for STMicroelectronics.
  * 5. Redistribution and use of this software other than as permitted under 
  *    this license is void and will automatically terminate your rights under 
  *    this license. 
  *
  * THIS SOFTWARE IS PROVIDED BY STMICROELECTRONICS AND CONTRIBUTORS "AS IS" 
  * AND ANY EXPRESS, IMPLIED OR STATUTORY WARRANTIES, INCLUDING, BUT NOT 
  * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A 
  * PARTICULAR PURPOSE AND NON-INFRINGEMENT OF THIRD PARTY INTELLECTUAL PROPERTY
  * RIGHTS ARE DISCLAIMED TO THE FULLEST EXTENT PERMITTED BY LAW. IN NO EVENT 
  * SHALL STMICROELECTRONICS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
  * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
  * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, 
  * OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF 
  * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING 
  * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
  * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
  *
  ******************************************************************************
  */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H__
#define __MAIN_H__

/* Includes ------------------------------------------------------------------*/

/* USER CODE BEGIN Includes */
#include "stm32f4xx_hal.h"

#if HW_VERSION_MAJOR == 3 && HW_VERSION_MINOR == 1 \
||  HW_VERSION_MAJOR == 3 && HW_VERSION_MINOR == 2
#include "prev_board_ver/main_V3_2.h"
#elif HW_VERSION_MAJOR == 3 && HW_VERSION_MINOR == 3 \
||  HW_VERSION_MAJOR == 3 && HW_VERSION_MINOR == 4
#include "prev_board_ver/main_V3_4.h"
#else
/* USER CODE END Includes */

/* Private define ------------------------------------------------------------*/
#define TIM_1_8_CLOCK_HZ 168000000  // 定时器18时钟Hz
#define TIM_1_8_PERIOD_CLOCKS 3500  // 定时器18周期时钟周期
#define TIM_1_8_DEADTIME_CLOCKS 20  // 定时器18死区时间时钟周期
#define TIM_APB1_CLOCK_HZ 84000000  // 定时器APB1时钟Hz
#define TIM_APB1_PERIOD_CLOCKS 4096  // 定时器APB1周期时钟周期
#define TIM_APB1_DEADTIME_CLOCKS 40  // 定时器APB1死区时间时钟周期
#define TIM_1_8_RCR 2  // 定时器18重复计数寄存器

#define M0_nCS_Pin GPIO_PIN_13  // 电机0片选引脚
#define M0_nCS_GPIO_Port GPIOC  // 电机0片选引脚所在的GPIO端口
#define M1_nCS_Pin GPIO_PIN_14  // 电机1片选引脚
#define M1_nCS_GPIO_Port GPIOC  // 电机1片选引脚所在的GPIO端口
#define M1_ENC_Z_Pin GPIO_PIN_15  // 电机1编码器Z引脚
#define M1_ENC_Z_GPIO_Port GPIOC  // 电机1编码器Z引脚所在的GPIO端口
#define M0_IB_Pin GPIO_PIN_0  // 电机0B相电流采样引脚
#define M0_IB_GPIO_Port GPIOC  // 电机0B相电流采样引脚所在的GPIO端口
#define M0_IC_Pin GPIO_PIN_1  // 电机0C相电流采样引脚
#define M0_IC_GPIO_Port GPIOC  // 电机0C相电流采样引脚所在的GPIO端口
#define M1_IC_Pin GPIO_PIN_2  // 电机1C相电流采样引脚
#define M1_IC_GPIO_Port GPIOC  // 电机1C相电流采样引脚所在的GPIO端口
#define M1_IB_Pin GPIO_PIN_3  // 电机1B相电流采样引脚
#define M1_IB_GPIO_Port GPIOC  // 电机1B相电流采样引脚所在的GPIO端口
#define GPIO_1_Pin GPIO_PIN_0  // GPIO1引脚
#define GPIO_1_GPIO_Port GPIOA  // GPIO1引脚所在的GPIO端口
#define GPIO_2_Pin GPIO_PIN_1  // GPIO2引脚
#define GPIO_2_GPIO_Port GPIOA  // GPIO2引脚所在的GPIO端口
#define GPIO_3_Pin GPIO_PIN_2  // GPIO3引脚
#define GPIO_3_GPIO_Port GPIOA  // GPIO3引脚所在的GPIO端口
#define GPIO_4_Pin GPIO_PIN_3  // GPIO4引脚
#define GPIO_4_GPIO_Port GPIOA  // GPIO4引脚所在的GPIO端口
#define M1_TEMP_Pin GPIO_PIN_4  // 电机1温度采样引脚
#define M1_TEMP_GPIO_Port GPIOA  // 电机1温度采样引脚所在的GPIO端口
#define AUX_TEMP_Pin GPIO_PIN_5  // 辅助温度引脚
#define AUX_TEMP_GPIO_Port GPIOA  // 辅助温度引脚所在的GPIO端口
#define VBUS_S_Pin GPIO_PIN_6  // 母线S引脚
#define VBUS_S_GPIO_Port GPIOA  // 母线S引脚所在的GPIO端口
#define M1_AL_Pin GPIO_PIN_7  // 电机1A相下桥臂引脚
#define M1_AL_GPIO_Port GPIOA  // 电机1A相下桥臂引脚所在的GPIO端口
#define GPIO_5_Pin GPIO_PIN_4  // GPIO5引脚
#define GPIO_5_GPIO_Port GPIOC  // GPIO5引脚所在的GPIO端口
#define M0_TEMP_Pin GPIO_PIN_5  // 电机0温度采样引脚
#define M0_TEMP_GPIO_Port GPIOC  // 电机0温度采样引脚所在的GPIO端口
#define M1_BL_Pin GPIO_PIN_0  // 电机1B相下桥臂引脚
#define M1_BL_GPIO_Port GPIOB  // 电机1B相下桥臂引脚所在的GPIO端口
#define M1_CL_Pin GPIO_PIN_1  // 电机1C相下桥臂引脚
#define M1_CL_GPIO_Port GPIOB  // 电机1C相下桥臂引脚所在的GPIO端口
#define GPIO_6_Pin GPIO_PIN_2  // GPIO6引脚
#define GPIO_6_GPIO_Port GPIOB  // GPIO6引脚所在的GPIO端口
#define AUX_L_Pin GPIO_PIN_10  // 辅助L引脚
#define AUX_L_GPIO_Port GPIOB  // 辅助L引脚所在的GPIO端口
#define AUX_H_Pin GPIO_PIN_11  // 辅助H引脚
#define AUX_H_GPIO_Port GPIOB  // 辅助H引脚所在的GPIO端口
#define EN_GATE_Pin GPIO_PIN_12  // 使能栅极引脚
#define EN_GATE_GPIO_Port GPIOB  // 使能栅极引脚所在的GPIO端口
#define M0_AL_Pin GPIO_PIN_13  // 电机0A相下桥臂引脚
#define M0_AL_GPIO_Port GPIOB  // 电机0A相下桥臂引脚所在的GPIO端口
#define M0_BL_Pin GPIO_PIN_14  // 电机0B相下桥臂引脚
#define M0_BL_GPIO_Port GPIOB  // 电机0B相下桥臂引脚所在的GPIO端口
#define M0_CL_Pin GPIO_PIN_15  // 电机0C相下桥臂引脚
#define M0_CL_GPIO_Port GPIOB  // 电机0C相下桥臂引脚所在的GPIO端口
#define M1_AH_Pin GPIO_PIN_6  // 电机1A相上桥臂引脚
#define M1_AH_GPIO_Port GPIOC  // 电机1A相上桥臂引脚所在的GPIO端口
#define M1_BH_Pin GPIO_PIN_7  // 电机1B相上桥臂引脚
#define M1_BH_GPIO_Port GPIOC  // 电机1B相上桥臂引脚所在的GPIO端口
#define M1_CH_Pin GPIO_PIN_8  // 电机1C相上桥臂引脚
#define M1_CH_GPIO_Port GPIOC  // 电机1C相上桥臂引脚所在的GPIO端口
#define M0_ENC_Z_Pin GPIO_PIN_9  // 电机0编码器Z引脚
#define M0_ENC_Z_GPIO_Port GPIOC  // 电机0编码器Z引脚所在的GPIO端口
#define M0_AH_Pin GPIO_PIN_8  // 电机0A相上桥臂引脚
#define M0_AH_GPIO_Port GPIOA  // 电机0A相上桥臂引脚所在的GPIO端口
#define M0_BH_Pin GPIO_PIN_9  // 电机0B相上桥臂引脚
#define M0_BH_GPIO_Port GPIOA  // 电机0B相上桥臂引脚所在的GPIO端口
#define M0_CH_Pin GPIO_PIN_10  // 电机0C相上桥臂引脚
#define M0_CH_GPIO_Port GPIOA  // 电机0C相上桥臂引脚所在的GPIO端口
#define GPIO_7_Pin GPIO_PIN_15  // GPIO7引脚
#define GPIO_7_GPIO_Port GPIOA  // GPIO7引脚所在的GPIO端口
#define nFAULT_Pin GPIO_PIN_2  // n故障引脚
#define nFAULT_GPIO_Port GPIOD  // n故障引脚所在的GPIO端口
#define GPIO_8_Pin GPIO_PIN_3  // GPIO8引脚
#define GPIO_8_GPIO_Port GPIOB  // GPIO8引脚所在的GPIO端口
#define M0_ENC_A_Pin GPIO_PIN_4  // 电机0编码器A引脚
#define M0_ENC_A_GPIO_Port GPIOB  // 电机0编码器A引脚所在的GPIO端口
#define M0_ENC_B_Pin GPIO_PIN_5  // 电机0编码器B引脚
#define M0_ENC_B_GPIO_Port GPIOB  // 电机0编码器B引脚所在的GPIO端口
#define M1_ENC_A_Pin GPIO_PIN_6  // 电机1编码器A引脚
#define M1_ENC_A_GPIO_Port GPIOB  // 电机1编码器A引脚所在的GPIO端口
#define M1_ENC_B_Pin GPIO_PIN_7  // 电机1编码器B引脚
#define M1_ENC_B_GPIO_Port GPIOB  // 电机1编码器B引脚所在的GPIO端口

/* ########################## Assert Selection ############################## */
/**
  * @brief Uncomment the line below to expanse the "assert_param" macro in the 
  *        HAL drivers code
  */
/* #define USE_FULL_ASSERT    1U */

/* USER CODE BEGIN Private defines */
#endif
/* USER CODE END Private defines */

#ifdef __cplusplus
 extern "C" {
#endif
void _Error_Handler(char *, int);  // 处理初始化或运行错误

#define Error_Handler() _Error_Handler(__FILE__, __LINE__)  // 处理初始化或运行错误
#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H__ */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
