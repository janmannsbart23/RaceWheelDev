/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2024 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32g4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define ROT_0_DIG1_Pin GPIO_PIN_2
#define ROT_0_DIG1_GPIO_Port GPIOE
#define ROT_0_DIG2_Pin GPIO_PIN_3
#define ROT_0_DIG2_GPIO_Port GPIOE
#define ROT_0_DIG4_Pin GPIO_PIN_4
#define ROT_0_DIG4_GPIO_Port GPIOE
#define ROT_0_DIG8_Pin GPIO_PIN_5
#define ROT_0_DIG8_GPIO_Port GPIOE
#define ROT_1_DIG1_Pin GPIO_PIN_6
#define ROT_1_DIG1_GPIO_Port GPIOE
#define ROT_1_DIG2_Pin GPIO_PIN_13
#define ROT_1_DIG2_GPIO_Port GPIOC
#define ROT_1_DIG4_Pin GPIO_PIN_14
#define ROT_1_DIG4_GPIO_Port GPIOC
#define ROT_1_DIG8_Pin GPIO_PIN_15
#define ROT_1_DIG8_GPIO_Port GPIOC
#define ROT_2_DIG1_Pin GPIO_PIN_9
#define ROT_2_DIG1_GPIO_Port GPIOF
#define ROT_2_DIG2_Pin GPIO_PIN_10
#define ROT_2_DIG2_GPIO_Port GPIOF
#define ROT_2_DIG4_Pin GPIO_PIN_0
#define ROT_2_DIG4_GPIO_Port GPIOF
#define ROT_2_DIG8_Pin GPIO_PIN_1
#define ROT_2_DIG8_GPIO_Port GPIOF
#define NRST_Pin GPIO_PIN_10
#define NRST_GPIO_Port GPIOG
#define ROT_3_DIG1_Pin GPIO_PIN_0
#define ROT_3_DIG1_GPIO_Port GPIOC
#define ROT_3_DIG2_Pin GPIO_PIN_1
#define ROT_3_DIG2_GPIO_Port GPIOC
#define ROT_3_DIG4_Pin GPIO_PIN_2
#define ROT_3_DIG4_GPIO_Port GPIOC
#define ROT_3_DIG8_Pin GPIO_PIN_3
#define ROT_3_DIG8_GPIO_Port GPIOC
#define ROT_4_DIG1_Pin GPIO_PIN_2
#define ROT_4_DIG1_GPIO_Port GPIOF
#define ROT_4_DIG2_Pin GPIO_PIN_0
#define ROT_4_DIG2_GPIO_Port GPIOA
#define ROT_4_DIG4_Pin GPIO_PIN_1
#define ROT_4_DIG4_GPIO_Port GPIOA
#define ROT_4_DIG8_Pin GPIO_PIN_2
#define ROT_4_DIG8_GPIO_Port GPIOA
#define JOY_PUSH_Pin GPIO_PIN_4
#define JOY_PUSH_GPIO_Port GPIOC
#define JOY2_D_Pin GPIO_PIN_5
#define JOY2_D_GPIO_Port GPIOC
#define JOY2_C_Pin GPIO_PIN_0
#define JOY2_C_GPIO_Port GPIOB
#define JOY2_B_Pin GPIO_PIN_1
#define JOY2_B_GPIO_Port GPIOB
#define JOY2_A_Pin GPIO_PIN_2
#define JOY2_A_GPIO_Port GPIOB
#define ROT_6_DIG8_Pin GPIO_PIN_7
#define ROT_6_DIG8_GPIO_Port GPIOE
#define ROT_6_DIG4_Pin GPIO_PIN_8
#define ROT_6_DIG4_GPIO_Port GPIOE
#define ROT_6_DIG2_Pin GPIO_PIN_9
#define ROT_6_DIG2_GPIO_Port GPIOE
#define ROT_6_DIG1_Pin GPIO_PIN_10
#define ROT_6_DIG1_GPIO_Port GPIOE
#define BTN_4_Pin GPIO_PIN_11
#define BTN_4_GPIO_Port GPIOE
#define BTN_5_Pin GPIO_PIN_15
#define BTN_5_GPIO_Port GPIOE
#define BTN_6_Pin GPIO_PIN_10
#define BTN_6_GPIO_Port GPIOB
#define SHIFTER_R1_Pin GPIO_PIN_14
#define SHIFTER_R1_GPIO_Port GPIOB
#define SHIFTER_R2_Pin GPIO_PIN_15
#define SHIFTER_R2_GPIO_Port GPIOB
#define BTN_LED4_Pin GPIO_PIN_9
#define BTN_LED4_GPIO_Port GPIOD
#define BTN_LED5_Pin GPIO_PIN_10
#define BTN_LED5_GPIO_Port GPIOD
#define BTN_LED6_Pin GPIO_PIN_11
#define BTN_LED6_GPIO_Port GPIOD
#define BTN_LED_1_Pin GPIO_PIN_12
#define BTN_LED_1_GPIO_Port GPIOD
#define BTN_LED2_Pin GPIO_PIN_13
#define BTN_LED2_GPIO_Port GPIOD
#define BTN_LED3_Pin GPIO_PIN_14
#define BTN_LED3_GPIO_Port GPIOD
#define SHIFTER_L2_Pin GPIO_PIN_8
#define SHIFTER_L2_GPIO_Port GPIOA
#define SHIFTER_L1_Pin GPIO_PIN_9
#define SHIFTER_L1_GPIO_Port GPIOA
#define FDCAN1_SBY_Pin GPIO_PIN_10
#define FDCAN1_SBY_GPIO_Port GPIOA
#define STATUS_LED_Pin GPIO_PIN_1
#define STATUS_LED_GPIO_Port GPIOD
#define BTN_1_Pin GPIO_PIN_4
#define BTN_1_GPIO_Port GPIOD
#define BTN_2_Pin GPIO_PIN_5
#define BTN_2_GPIO_Port GPIOD
#define BTN_3_Pin GPIO_PIN_6
#define BTN_3_GPIO_Port GPIOD
#define ROT_5_DIG1_Pin GPIO_PIN_7
#define ROT_5_DIG1_GPIO_Port GPIOD
#define ROT_5_DIG2_Pin GPIO_PIN_3
#define ROT_5_DIG2_GPIO_Port GPIOB
#define ROT_5_DIG4_Pin GPIO_PIN_4
#define ROT_5_DIG4_GPIO_Port GPIOB
#define ROT_5_DIG8_Pin GPIO_PIN_5
#define ROT_5_DIG8_GPIO_Port GPIOB
#define JOY1_A_Pin GPIO_PIN_6
#define JOY1_A_GPIO_Port GPIOB
#define JOY1_B_Pin GPIO_PIN_7
#define JOY1_B_GPIO_Port GPIOB
#define BOOT0_Pin GPIO_PIN_8
#define BOOT0_GPIO_Port GPIOB
#define JOY1_C_Pin GPIO_PIN_9
#define JOY1_C_GPIO_Port GPIOB
#define JOY1_D_Pin GPIO_PIN_0
#define JOY1_D_GPIO_Port GPIOE
#define JOY1_PUSH_Pin GPIO_PIN_1
#define JOY1_PUSH_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
