/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    gpio.c
  * @brief   This file provides code for the configuration
  *          of all used GPIO pins.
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

/* Includes ------------------------------------------------------------------*/
#include "gpio.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/*----------------------------------------------------------------------------*/
/* Configure GPIO                                                             */
/*----------------------------------------------------------------------------*/
/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

/** Configure pins as
        * Analog
        * Input
        * Output
        * EVENT_OUT
        * EXTI
*/
void MX_GPIO_Init(void)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(STATUS_LED_GPIO_Port, STATUS_LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(FCAN1_S_GPIO_Port, FCAN1_S_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : JOY_LEFT_PUSH_Pin JOY_LEFT_A_Pin JOY_LEFT_B_Pin JOY_LEFT_C_Pin
                           JOY_LEFT_D_Pin Shifter_L1_Pin Shifter_L2_Pin Shifter_R2_Pin
                           Shifter_R1_Pin */
  GPIO_InitStruct.Pin = JOY_LEFT_PUSH_Pin|JOY_LEFT_A_Pin|JOY_LEFT_B_Pin|JOY_LEFT_C_Pin
                          |JOY_LEFT_D_Pin|Shifter_L1_Pin|Shifter_L2_Pin|Shifter_R2_Pin
                          |Shifter_R1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : ENV_LEFT_SIDE_PUSH_Pin BTN_1_Pin JOY_LEFT_ENC_A_Pin BTN_10_Pin
                           BTN_9_Pin BTN_8_Pin BTN_7_Pin ENC_RIGHT_PUSHC12_Pin */
  GPIO_InitStruct.Pin = ENV_LEFT_SIDE_PUSH_Pin|BTN_1_Pin|JOY_LEFT_ENC_A_Pin|BTN_10_Pin
                          |BTN_9_Pin|BTN_8_Pin|BTN_7_Pin|ENC_RIGHT_PUSHC12_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : ENC_LEFT_SITE_A_Pin ENC_LEFT_SITE_B_Pin ENC_LEFT_THUMB_A_Pin ENC_LEFT_THUMB_B_Pin
                           ENC_RIGHT_B_Pin ENC_RIGHT_A_Pin */
  GPIO_InitStruct.Pin = ENC_LEFT_SITE_A_Pin|ENC_LEFT_SITE_B_Pin|ENC_LEFT_THUMB_A_Pin|ENC_LEFT_THUMB_B_Pin
                          |ENC_RIGHT_B_Pin|ENC_RIGHT_A_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : BTN_5_Pin BTN_4_Pin BTN_3_Pin BTN_2_Pin
                           JOY_LEFT_ENC_B_Pin */
  GPIO_InitStruct.Pin = BTN_5_Pin|BTN_4_Pin|BTN_3_Pin|BTN_2_Pin
                          |JOY_LEFT_ENC_B_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

  /*Configure GPIO pin : NRST_Pin */
  GPIO_InitStruct.Pin = NRST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(NRST_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : ENC_LEFT_THUMB_PUSH_Pin BTN_6_Pin JOY_RIGHT_D_Pin JOY_RIGHT_C_Pin
                           JOY_RIGHT_B_Pin JOY_RIGHT_A_Pin JOY_RIGHT_PUSH_Pin */
  GPIO_InitStruct.Pin = ENC_LEFT_THUMB_PUSH_Pin|BTN_6_Pin|JOY_RIGHT_D_Pin|JOY_RIGHT_C_Pin
                          |JOY_RIGHT_B_Pin|JOY_RIGHT_A_Pin|JOY_RIGHT_PUSH_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : Shifter_L_AUX_Pin SHIFTER_R_AUX_Pin */
  GPIO_InitStruct.Pin = Shifter_L_AUX_Pin|SHIFTER_R_AUX_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : STATUS_LED_Pin */
  GPIO_InitStruct.Pin = STATUS_LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(STATUS_LED_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : ENC_RIGHT_THUMB_B_Pin ENC_RIGHT_THUMB_A_Pin ENC_RIGHT_SITE_B_Pin ENC_RIGHT_SITE_A_Pin
                           ENC_MID_B_Pin ENC_MID_A_Pin */
  GPIO_InitStruct.Pin = ENC_RIGHT_THUMB_B_Pin|ENC_RIGHT_THUMB_A_Pin|ENC_RIGHT_SITE_B_Pin|ENC_RIGHT_SITE_A_Pin
                          |ENC_MID_B_Pin|ENC_MID_A_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pins : ENC_RIGHT_THUMB_PUSH_Pin ENC_RIGHT_PUSH_Pin JOY_RIGHT_ENC_B_Pin JOY_RIGHT_ENC_A_Pin */
  GPIO_InitStruct.Pin = ENC_RIGHT_THUMB_PUSH_Pin|ENC_RIGHT_PUSH_Pin|JOY_RIGHT_ENC_B_Pin|JOY_RIGHT_ENC_A_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pin : FCAN1_S_Pin */
  GPIO_InitStruct.Pin = FCAN1_S_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(FCAN1_S_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : ENC_LEFT_B_Pin ENC_LEFT_A_Pin */
  GPIO_InitStruct.Pin = ENC_LEFT_B_Pin|ENC_LEFT_A_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : ENC_LEFT_PUSH_Pin */
  GPIO_InitStruct.Pin = ENC_LEFT_PUSH_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(ENC_LEFT_PUSH_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : BOOT0_Pin */
  GPIO_InitStruct.Pin = BOOT0_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOOT0_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI1_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI1_IRQn);

  HAL_NVIC_SetPriority(EXTI2_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI2_IRQn);

  HAL_NVIC_SetPriority(EXTI3_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI3_IRQn);

  HAL_NVIC_SetPriority(EXTI4_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI4_IRQn);

  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

}

/* USER CODE BEGIN 2 */

/* USER CODE END 2 */
