/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2023 STMicroelectronics.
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
#define JOY1_B_Pin GPIO_PIN_2
#define JOY1_B_GPIO_Port GPIOE
#define ROT1_DIG4_Pin GPIO_PIN_3
#define ROT1_DIG4_GPIO_Port GPIOE
#define ROT1_DIG2_Pin GPIO_PIN_4
#define ROT1_DIG2_GPIO_Port GPIOE
#define ROT1_DIG8_Pin GPIO_PIN_5
#define ROT1_DIG8_GPIO_Port GPIOE
#define ROT1_DIG1_Pin GPIO_PIN_6
#define ROT1_DIG1_GPIO_Port GPIOE
#define BTN6_LED_Pin GPIO_PIN_13
#define BTN6_LED_GPIO_Port GPIOC
#define BTN6_Pin GPIO_PIN_9
#define BTN6_GPIO_Port GPIOF
#define BTN5_LED_Pin GPIO_PIN_10
#define BTN5_LED_GPIO_Port GPIOF
#define BTN5_Pin GPIO_PIN_0
#define BTN5_GPIO_Port GPIOC
#define BTN4_LED_Pin GPIO_PIN_1
#define BTN4_LED_GPIO_Port GPIOC
#define BTN4_Pin GPIO_PIN_2
#define BTN4_GPIO_Port GPIOC
#define BTN3_LED_Pin GPIO_PIN_3
#define BTN3_LED_GPIO_Port GPIOC
#define BTN3_Pin GPIO_PIN_2
#define BTN3_GPIO_Port GPIOF
#define BTN2_LED_Pin GPIO_PIN_0
#define BTN2_LED_GPIO_Port GPIOA
#define BTN2_Pin GPIO_PIN_1
#define BTN2_GPIO_Port GPIOA
#define BTN1_LED_Pin GPIO_PIN_2
#define BTN1_LED_GPIO_Port GPIOA
#define BTN1_Pin GPIO_PIN_3
#define BTN1_GPIO_Port GPIOA
#define ROT5_DIG8_Pin GPIO_PIN_4
#define ROT5_DIG8_GPIO_Port GPIOC
#define ROT5_DIG4_Pin GPIO_PIN_5
#define ROT5_DIG4_GPIO_Port GPIOC
#define ROT5_DIG2_Pin GPIO_PIN_0
#define ROT5_DIG2_GPIO_Port GPIOB
#define ROT5_DIG1_Pin GPIO_PIN_1
#define ROT5_DIG1_GPIO_Port GPIOB
#define ShifterL_1_Pin GPIO_PIN_10
#define ShifterL_1_GPIO_Port GPIOE
#define ShifterL_2_Pin GPIO_PIN_11
#define ShifterL_2_GPIO_Port GPIOE
#define ShifterR_2_Pin GPIO_PIN_12
#define ShifterR_2_GPIO_Port GPIOE
#define ShifterR_1_Pin GPIO_PIN_13
#define ShifterR_1_GPIO_Port GPIOE
#define ROT6_DIG8_Pin GPIO_PIN_14
#define ROT6_DIG8_GPIO_Port GPIOE
#define ROT6_DIG4_Pin GPIO_PIN_15
#define ROT6_DIG4_GPIO_Port GPIOE
#define ROT6_DIG2_Pin GPIO_PIN_10
#define ROT6_DIG2_GPIO_Port GPIOB
#define ROT6_DIG1_Pin GPIO_PIN_11
#define ROT6_DIG1_GPIO_Port GPIOB
#define STATUS_LED_Pin GPIO_PIN_12
#define STATUS_LED_GPIO_Port GPIOB
#define BTN7_Pin GPIO_PIN_9
#define BTN7_GPIO_Port GPIOD
#define BTN7_LED_Pin GPIO_PIN_10
#define BTN7_LED_GPIO_Port GPIOD
#define BTN8_Pin GPIO_PIN_11
#define BTN8_GPIO_Port GPIOD
#define BTN8_LED_Pin GPIO_PIN_12
#define BTN8_LED_GPIO_Port GPIOD
#define BTN9_Pin GPIO_PIN_13
#define BTN9_GPIO_Port GPIOD
#define BTN9_LED_Pin GPIO_PIN_14
#define BTN9_LED_GPIO_Port GPIOD
#define BTN10_Pin GPIO_PIN_15
#define BTN10_GPIO_Port GPIOD
#define BTN10_LED_Pin GPIO_PIN_6
#define BTN10_LED_GPIO_Port GPIOC
#define BTN11_Pin GPIO_PIN_7
#define BTN11_GPIO_Port GPIOC
#define BTN11_LED_Pin GPIO_PIN_8
#define BTN11_LED_GPIO_Port GPIOC
#define BTN12_Pin GPIO_PIN_9
#define BTN12_GPIO_Port GPIOC
#define BTN12_LED_Pin GPIO_PIN_8
#define BTN12_LED_GPIO_Port GPIOA
#define ROT2_DIG8_Pin GPIO_PIN_9
#define ROT2_DIG8_GPIO_Port GPIOA
#define ROT2_DIG1_Pin GPIO_PIN_10
#define ROT2_DIG1_GPIO_Port GPIOA
#define ROT2_DIG4_Pin GPIO_PIN_11
#define ROT2_DIG4_GPIO_Port GPIOA
#define ROT2_DIG2_Pin GPIO_PIN_12
#define ROT2_DIG2_GPIO_Port GPIOA
#define JOY2_D_Pin GPIO_PIN_12
#define JOY2_D_GPIO_Port GPIOC
#define JOY2_C_Pin GPIO_PIN_0
#define JOY2_C_GPIO_Port GPIOD
#define JOY2_A_Pin GPIO_PIN_1
#define JOY2_A_GPIO_Port GPIOD
#define JOY2_B_Pin GPIO_PIN_2
#define JOY2_B_GPIO_Port GPIOD
#define JOY2_PUSH_Pin GPIO_PIN_3
#define JOY2_PUSH_GPIO_Port GPIOD
#define ROT4_DIG2_Pin GPIO_PIN_4
#define ROT4_DIG2_GPIO_Port GPIOD
#define ROT4_DIG8_Pin GPIO_PIN_5
#define ROT4_DIG8_GPIO_Port GPIOD
#define ROT4_DIG1_Pin GPIO_PIN_6
#define ROT4_DIG1_GPIO_Port GPIOD
#define ROT4_DIG4_Pin GPIO_PIN_7
#define ROT4_DIG4_GPIO_Port GPIOD
#define ROT3_DIG2_Pin GPIO_PIN_3
#define ROT3_DIG2_GPIO_Port GPIOB
#define ROT3_DIG8_Pin GPIO_PIN_4
#define ROT3_DIG8_GPIO_Port GPIOB
#define ROT3_DIG1_Pin GPIO_PIN_5
#define ROT3_DIG1_GPIO_Port GPIOB
#define ROT3_DIG4_Pin GPIO_PIN_6
#define ROT3_DIG4_GPIO_Port GPIOB
#define JOY1_D_Pin GPIO_PIN_7
#define JOY1_D_GPIO_Port GPIOB
#define JOY1_PUSH_Pin GPIO_PIN_9
#define JOY1_PUSH_GPIO_Port GPIOB
#define JOY1_A_Pin GPIO_PIN_0
#define JOY1_A_GPIO_Port GPIOE
#define JOY1_C_Pin GPIO_PIN_1
#define JOY1_C_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
