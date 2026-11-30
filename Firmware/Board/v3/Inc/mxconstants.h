/**
  ******************************************************************************
  * File Name          : mxconstants.h
  * Description        : This file contains the common defines of the application
  ******************************************************************************
  *
  * COPYRIGHT(c) 2016 STMicroelectronics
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

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private define ------------------------------------------------------------*/

#define M0_nCS_Pin GPIO_PIN_13  // 电机0片选引脚
#define M0_nCS_GPIO_Port GPIOC  // 电机0片选引脚所在的GPIO端口
#define M1_nCS_Pin GPIO_PIN_14  // 电机1片选引脚
#define M1_nCS_GPIO_Port GPIOC  // 电机1片选引脚所在的GPIO端口
#define M1_DC_CAL_Pin GPIO_PIN_15  // 电机1直流校准引脚
#define M1_DC_CAL_GPIO_Port GPIOC  // 电机1直流校准引脚所在的GPIO端口
#define M0_IB_Pin GPIO_PIN_0  // 电机0B相电流采样引脚
#define M0_IB_GPIO_Port GPIOC  // 电机0B相电流采样引脚所在的GPIO端口
#define M0_IC_Pin GPIO_PIN_1  // 电机0C相电流采样引脚
#define M0_IC_GPIO_Port GPIOC  // 电机0C相电流采样引脚所在的GPIO端口
#define M1_IC_Pin GPIO_PIN_2  // 电机1C相电流采样引脚
#define M1_IC_GPIO_Port GPIOC  // 电机1C相电流采样引脚所在的GPIO端口
#define M1_IB_Pin GPIO_PIN_3  // 电机1B相电流采样引脚
#define M1_IB_GPIO_Port GPIOC  // 电机1B相电流采样引脚所在的GPIO端口
#define VBUS_S_Pin GPIO_PIN_0  // 母线S引脚
#define VBUS_S_GPIO_Port GPIOA  // 母线S引脚所在的GPIO端口
#define M1_TEMP_Pin GPIO_PIN_1  // 电机1温度采样引脚
#define M1_TEMP_GPIO_Port GPIOA  // 电机1温度采样引脚所在的GPIO端口
#define AUX_I_Pin GPIO_PIN_2  // 辅助I引脚
#define AUX_I_GPIO_Port GPIOA  // 辅助I引脚所在的GPIO端口
#define GPIO_4_Pin GPIO_PIN_3  // GPIO4引脚
#define GPIO_4_GPIO_Port GPIOA  // GPIO4引脚所在的GPIO端口
#define GPIO_3_Pin GPIO_PIN_4  // GPIO3引脚
#define GPIO_3_GPIO_Port GPIOA  // GPIO3引脚所在的GPIO端口
#define GPIO_2_Pin GPIO_PIN_5  // GPIO2引脚
#define GPIO_2_GPIO_Port GPIOA  // GPIO2引脚所在的GPIO端口
#define AUX_V_Pin GPIO_PIN_6  // 辅助V引脚
#define AUX_V_GPIO_Port GPIOA  // 辅助V引脚所在的GPIO端口
#define M1_AL_Pin GPIO_PIN_7  // 电机1A相下桥臂引脚
#define M1_AL_GPIO_Port GPIOA  // 电机1A相下桥臂引脚所在的GPIO端口
#define AUX_TEMP_Pin GPIO_PIN_4  // 辅助温度引脚
#define AUX_TEMP_GPIO_Port GPIOC  // 辅助温度引脚所在的GPIO端口
#define M0_TEMP_Pin GPIO_PIN_5  // 电机0温度采样引脚
#define M0_TEMP_GPIO_Port GPIOC  // 电机0温度采样引脚所在的GPIO端口
#define M1_BL_Pin GPIO_PIN_0  // 电机1B相下桥臂引脚
#define M1_BL_GPIO_Port GPIOB  // 电机1B相下桥臂引脚所在的GPIO端口
#define M1_CL_Pin GPIO_PIN_1  // 电机1C相下桥臂引脚
#define M1_CL_GPIO_Port GPIOB  // 电机1C相下桥臂引脚所在的GPIO端口
#define GPIO_1_Pin GPIO_PIN_2  // GPIO1引脚
#define GPIO_1_GPIO_Port GPIOB  // GPIO1引脚所在的GPIO端口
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
#define M0_DC_CAL_Pin GPIO_PIN_9  // 电机0直流校准引脚
#define M0_DC_CAL_GPIO_Port GPIOC  // 电机0直流校准引脚所在的GPIO端口
#define M0_AH_Pin GPIO_PIN_8  // 电机0A相上桥臂引脚
#define M0_AH_GPIO_Port GPIOA  // 电机0A相上桥臂引脚所在的GPIO端口
#define M0_BH_Pin GPIO_PIN_9  // 电机0B相上桥臂引脚
#define M0_BH_GPIO_Port GPIOA  // 电机0B相上桥臂引脚所在的GPIO端口
#define M0_CH_Pin GPIO_PIN_10  // 电机0C相上桥臂引脚
#define M0_CH_GPIO_Port GPIOA  // 电机0C相上桥臂引脚所在的GPIO端口
#define M0_ENC_Z_Pin GPIO_PIN_15  // 电机0编码器Z引脚
#define M0_ENC_Z_GPIO_Port GPIOA  // 电机0编码器Z引脚所在的GPIO端口
#define nFAULT_Pin GPIO_PIN_2  // n故障引脚
#define nFAULT_GPIO_Port GPIOD  // n故障引脚所在的GPIO端口
#define M1_ENC_Z_Pin GPIO_PIN_3  // 电机1编码器Z引脚
#define M1_ENC_Z_GPIO_Port GPIOB  // 电机1编码器Z引脚所在的GPIO端口
#define M0_ENC_A_Pin GPIO_PIN_4  // 电机0编码器A引脚
#define M0_ENC_A_GPIO_Port GPIOB  // 电机0编码器A引脚所在的GPIO端口
#define M0_ENC_B_Pin GPIO_PIN_5  // 电机0编码器B引脚
#define M0_ENC_B_GPIO_Port GPIOB  // 电机0编码器B引脚所在的GPIO端口
#define M1_ENC_A_Pin GPIO_PIN_6  // 电机1编码器A引脚
#define M1_ENC_A_GPIO_Port GPIOB  // 电机1编码器A引脚所在的GPIO端口
#define M1_ENC_B_Pin GPIO_PIN_7  // 电机1编码器B引脚
#define M1_ENC_B_GPIO_Port GPIOB  // 电机1编码器B引脚所在的GPIO端口
/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

/**
  * @}
  */ 

/**
  * @}
*/ 

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
