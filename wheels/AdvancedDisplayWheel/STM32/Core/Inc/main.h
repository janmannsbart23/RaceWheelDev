/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#define JOY_LEFT_PUSH_Pin GPIO_PIN_2
#define JOY_LEFT_PUSH_GPIO_Port GPIOE
#define JOY_LEFT_A_Pin GPIO_PIN_3
#define JOY_LEFT_A_GPIO_Port GPIOE
#define JOY_LEFT_B_Pin GPIO_PIN_4
#define JOY_LEFT_B_GPIO_Port GPIOE
#define JOY_LEFT_C_Pin GPIO_PIN_5
#define JOY_LEFT_C_GPIO_Port GPIOE
#define JOY_LEFT_D_Pin GPIO_PIN_6
#define JOY_LEFT_D_GPIO_Port GPIOE
#define ENV_LEFT_SIDE_PUSH_Pin GPIO_PIN_13
#define ENV_LEFT_SIDE_PUSH_GPIO_Port GPIOC
#define ENC_LEFT_SITE_A_Pin GPIO_PIN_14
#define ENC_LEFT_SITE_A_GPIO_Port GPIOC
#define ENC_LEFT_SITE_A_EXTI_IRQn EXTI15_10_IRQn
#define ENC_LEFT_SITE_B_Pin GPIO_PIN_15
#define ENC_LEFT_SITE_B_GPIO_Port GPIOC
#define ENC_LEFT_SITE_B_EXTI_IRQn EXTI15_10_IRQn
#define BTN_5_Pin GPIO_PIN_9
#define BTN_5_GPIO_Port GPIOF
#define BTN_4_Pin GPIO_PIN_10
#define BTN_4_GPIO_Port GPIOF
#define BTN_3_Pin GPIO_PIN_0
#define BTN_3_GPIO_Port GPIOF
#define BTN_2_Pin GPIO_PIN_1
#define BTN_2_GPIO_Port GPIOF
#define NRST_Pin GPIO_PIN_10
#define NRST_GPIO_Port GPIOG
#define BTN_1_Pin GPIO_PIN_0
#define BTN_1_GPIO_Port GPIOC
#define ENC_LEFT_THUMB_A_Pin GPIO_PIN_1
#define ENC_LEFT_THUMB_A_GPIO_Port GPIOC
#define ENC_LEFT_THUMB_A_EXTI_IRQn EXTI1_IRQn
#define ENC_LEFT_THUMB_B_Pin GPIO_PIN_2
#define ENC_LEFT_THUMB_B_GPIO_Port GPIOC
#define ENC_LEFT_THUMB_B_EXTI_IRQn EXTI2_IRQn
#define JOY_LEFT_ENC_A_Pin GPIO_PIN_3
#define JOY_LEFT_ENC_A_GPIO_Port GPIOC
#define JOY_LEFT_ENC_B_Pin GPIO_PIN_2
#define JOY_LEFT_ENC_B_GPIO_Port GPIOF
#define ENC_LEFT_THUMB_PUSH_Pin GPIO_PIN_0
#define ENC_LEFT_THUMB_PUSH_GPIO_Port GPIOA
#define Shifter_L_AUX_Pin GPIO_PIN_9
#define Shifter_L_AUX_GPIO_Port GPIOE
#define Shifter_L1_Pin GPIO_PIN_10
#define Shifter_L1_GPIO_Port GPIOE
#define Shifter_L2_Pin GPIO_PIN_11
#define Shifter_L2_GPIO_Port GPIOE
#define Shifter_R2_Pin GPIO_PIN_12
#define Shifter_R2_GPIO_Port GPIOE
#define Shifter_R1_Pin GPIO_PIN_13
#define Shifter_R1_GPIO_Port GPIOE
#define SHIFTER_R_AUX_Pin GPIO_PIN_14
#define SHIFTER_R_AUX_GPIO_Port GPIOE
#define STATUS_LED_Pin GPIO_PIN_12
#define STATUS_LED_GPIO_Port GPIOB
#define ENC_RIGHT_THUMB_B_Pin GPIO_PIN_8
#define ENC_RIGHT_THUMB_B_GPIO_Port GPIOD
#define ENC_RIGHT_THUMB_B_EXTI_IRQn EXTI9_5_IRQn
#define ENC_RIGHT_THUMB_A_Pin GPIO_PIN_9
#define ENC_RIGHT_THUMB_A_GPIO_Port GPIOD
#define ENC_RIGHT_THUMB_A_EXTI_IRQn EXTI9_5_IRQn
#define ENC_RIGHT_THUMB_PUSH_Pin GPIO_PIN_10
#define ENC_RIGHT_THUMB_PUSH_GPIO_Port GPIOD
#define ENC_RIGHT_PUSH_Pin GPIO_PIN_11
#define ENC_RIGHT_PUSH_GPIO_Port GPIOD
#define ENC_RIGHT_SITE_B_Pin GPIO_PIN_12
#define ENC_RIGHT_SITE_B_GPIO_Port GPIOD
#define ENC_RIGHT_SITE_B_EXTI_IRQn EXTI15_10_IRQn
#define ENC_RIGHT_SITE_A_Pin GPIO_PIN_13
#define ENC_RIGHT_SITE_A_GPIO_Port GPIOD
#define ENC_RIGHT_SITE_A_EXTI_IRQn EXTI15_10_IRQn
#define JOY_RIGHT_ENC_B_Pin GPIO_PIN_14
#define JOY_RIGHT_ENC_B_GPIO_Port GPIOD
#define JOY_RIGHT_ENC_A_Pin GPIO_PIN_15
#define JOY_RIGHT_ENC_A_GPIO_Port GPIOD
#define BTN_10_Pin GPIO_PIN_6
#define BTN_10_GPIO_Port GPIOC
#define BTN_9_Pin GPIO_PIN_7
#define BTN_9_GPIO_Port GPIOC
#define BTN_8_Pin GPIO_PIN_8
#define BTN_8_GPIO_Port GPIOC
#define BTN_7_Pin GPIO_PIN_9
#define BTN_7_GPIO_Port GPIOC
#define BTN_6_Pin GPIO_PIN_8
#define BTN_6_GPIO_Port GPIOA
#define JOY_RIGHT_D_Pin GPIO_PIN_9
#define JOY_RIGHT_D_GPIO_Port GPIOA
#define JOY_RIGHT_C_Pin GPIO_PIN_10
#define JOY_RIGHT_C_GPIO_Port GPIOA
#define JOY_RIGHT_B_Pin GPIO_PIN_11
#define JOY_RIGHT_B_GPIO_Port GPIOA
#define JOY_RIGHT_A_Pin GPIO_PIN_12
#define JOY_RIGHT_A_GPIO_Port GPIOA
#define JOY_RIGHT_PUSH_Pin GPIO_PIN_15
#define JOY_RIGHT_PUSH_GPIO_Port GPIOA
#define ENC_RIGHT_B_Pin GPIO_PIN_10
#define ENC_RIGHT_B_GPIO_Port GPIOC
#define ENC_RIGHT_B_EXTI_IRQn EXTI15_10_IRQn
#define ENC_RIGHT_A_Pin GPIO_PIN_11
#define ENC_RIGHT_A_GPIO_Port GPIOC
#define ENC_RIGHT_A_EXTI_IRQn EXTI15_10_IRQn
#define ENC_RIGHT_PUSHC12_Pin GPIO_PIN_12
#define ENC_RIGHT_PUSHC12_GPIO_Port GPIOC
#define FCAN1_S_Pin GPIO_PIN_2
#define FCAN1_S_GPIO_Port GPIOD
#define ENC_MID_B_Pin GPIO_PIN_6
#define ENC_MID_B_GPIO_Port GPIOD
#define ENC_MID_B_EXTI_IRQn EXTI9_5_IRQn
#define ENC_MID_A_Pin GPIO_PIN_7
#define ENC_MID_A_GPIO_Port GPIOD
#define ENC_MID_A_EXTI_IRQn EXTI9_5_IRQn
#define ENC_LEFT_B_Pin GPIO_PIN_3
#define ENC_LEFT_B_GPIO_Port GPIOB
#define ENC_LEFT_B_EXTI_IRQn EXTI3_IRQn
#define ENC_LEFT_A_Pin GPIO_PIN_4
#define ENC_LEFT_A_GPIO_Port GPIOB
#define ENC_LEFT_A_EXTI_IRQn EXTI4_IRQn
#define ENC_LEFT_PUSH_Pin GPIO_PIN_5
#define ENC_LEFT_PUSH_GPIO_Port GPIOB
#define BOOT0_Pin GPIO_PIN_8
#define BOOT0_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
