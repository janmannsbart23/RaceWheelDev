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
#define ROT1_DIG4_Pin GPIO_PIN_15
#define ROT1_DIG4_GPIO_Port GPIOC
#define ROT1_DIG1_Pin GPIO_PIN_0
#define ROT1_DIG1_GPIO_Port GPIOF
#define ROT1_DIG8_Pin GPIO_PIN_1
#define ROT1_DIG8_GPIO_Port GPIOF
#define ROT1_DIG2_Pin GPIO_PIN_0
#define ROT1_DIG2_GPIO_Port GPIOC
#define ROT2_DIG4_Pin GPIO_PIN_1
#define ROT2_DIG4_GPIO_Port GPIOC
#define ROT2_DIG1_Pin GPIO_PIN_2
#define ROT2_DIG1_GPIO_Port GPIOC
#define ROT2_DIG8_Pin GPIO_PIN_3
#define ROT2_DIG8_GPIO_Port GPIOC
#define ROT2_DIG2_Pin GPIO_PIN_0
#define ROT2_DIG2_GPIO_Port GPIOA
#define Shifter_L2_Pin GPIO_PIN_1
#define Shifter_L2_GPIO_Port GPIOA
#define Shifter_L1_Pin GPIO_PIN_2
#define Shifter_L1_GPIO_Port GPIOA
#define Shifter_R2_Pin GPIO_PIN_4
#define Shifter_R2_GPIO_Port GPIOC
#define Shifter_R1_Pin GPIO_PIN_5
#define Shifter_R1_GPIO_Port GPIOC
#define BTN5_Pin GPIO_PIN_0
#define BTN5_GPIO_Port GPIOB
#define BTN6_Pin GPIO_PIN_1
#define BTN6_GPIO_Port GPIOB
#define BTN7_Pin GPIO_PIN_2
#define BTN7_GPIO_Port GPIOB
#define BTN8_Pin GPIO_PIN_10
#define BTN8_GPIO_Port GPIOB
#define PB_Up_Pin GPIO_PIN_11
#define PB_Up_GPIO_Port GPIOB
#define PB_Right_Pin GPIO_PIN_12
#define PB_Right_GPIO_Port GPIOB
#define PB_Left_Pin GPIO_PIN_14
#define PB_Left_GPIO_Port GPIOB
#define BTN4_Pin GPIO_PIN_11
#define BTN4_GPIO_Port GPIOA
#define BTN3_Pin GPIO_PIN_12
#define BTN3_GPIO_Port GPIOA
#define BTN2_Pin GPIO_PIN_6
#define BTN2_GPIO_Port GPIOB
#define BTN1_Pin GPIO_PIN_7
#define BTN1_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
