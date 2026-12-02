/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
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
/*
 * User code sections: Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include "dma.h"
#include "spi.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "CFanatecHandler.hpp"

#include <string>
#include <vector>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = { .name = "deftask", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 2, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

osThreadId_t fanatecComHandlerHandle;
const osThreadAttr_t fanatecComHandlerTask_attributes = { .name = "fanateccom",
		.attr_bits =
		osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL,
		.stack_size = 256 * 2, .priority = (osPriority_t) osPriorityNormal,
		.tz_module = 0, .reserved = 0 };

osThreadId_t gpioHandlerHandle;
const osThreadAttr_t gpioHandlerTask_attributes = { .name = "gpio", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 2, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

osThreadId_t uartComkHandle;
const osThreadAttr_t uartCom_attributes = { .name = "uart", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 4, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

void TASK_GPIOHandler(void *argument);
void TASK_FanatecComHandler(void *argument);
void TASK_UARTComHandler(void *argument);

void StartDefaultTask(void *argument);
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

int cntSucc = 0;
int cntErr = 0;

char uartTxBuffer[202];
int uartREsult = 0;
int msgCounter = 0;
int n = 0;
uint16_t shiftlights = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
enum {
	TRANSFER_WAIT, TRANSFER_COMPLETE, TRANSFER_ERROR
};
__IO uint32_t wTransferState = TRANSFER_WAIT;

uint8_t gpios[50] = { 0 };

namespace eInputs {
enum eInputs {
	BTN1 = 0,
	BTN2 = 1,
	BTN3 = 2,
	BTN4 = 3,
	BTN5 = 4,
	BTN6 = 5,
	BTN7 = 6,
	BTN8 = 7,
	BTN9 = 8,
	BTN10 = 9,
	BTN11 = 10,
	BTN12 = 11,
	ROT1_DIG1 = 12,
	ROT1_DIG2 = 13,
	ROT1_DIG4 = 14,
	ROT1_DIG8 = 15,
	ROT2_DIG1 = 16,
	ROT2_DIG2 = 17,
	ROT2_DIG4 = 18,
	ROT2_DIG8 = 19,
	ROT3_DIG1 = 20,
	ROT3_DIG2 = 21,
	ROT3_DIG4 = 22,
	ROT3_DIG8 = 23,
	ROT4_DIG1 = 24,
	ROT4_DIG2 = 25,
	ROT4_DIG4 = 26,
	ROT4_DIG8 = 27,
	ROT5_DIG1 = 28,
	ROT5_DIG2 = 29,
	ROT5_DIG4 = 30,
	ROT5_DIG8 = 31,
	ROT6_DIG1 = 32,
	ROT6_DIG2 = 33,
	ROT6_DIG4 = 34,
	ROT6_DIG8 = 35,
	JOY1_PUSH = 36,
	JOY1_UP = 37,
	JOY1_RIGHT = 38,
	JOY1_DOWN = 39,
	JOY1_LEFT = 40,
	JOY2_PUSH = 41,
	JOY2_UP = 42,
	JOY2_RIGHT = 43,
	JOY2_DOWN = 44,
	JOY2_LEFT = 45,
	SHIFTER_L1 = 46,
	SHIFTER_L2 = 47,
	SHIFTER_R1 = 48,
	SHIFTER_R2 = 49,
};
}

void ReadGPIOs() {
	//Buttons left
	gpios[eInputs::BTN1] = HAL_GPIO_ReadPin(BTN1_GPIO_Port, BTN1_Pin);
	gpios[eInputs::BTN2] = HAL_GPIO_ReadPin(BTN2_GPIO_Port, BTN2_Pin);
	gpios[eInputs::BTN3] = HAL_GPIO_ReadPin(BTN3_GPIO_Port, BTN3_Pin);
	gpios[eInputs::BTN4] = HAL_GPIO_ReadPin(BTN4_GPIO_Port, BTN4_Pin);
	gpios[eInputs::BTN5] = HAL_GPIO_ReadPin(BTN5_GPIO_Port, BTN5_Pin);
	gpios[eInputs::BTN6] = HAL_GPIO_ReadPin(BTN6_GPIO_Port, BTN6_Pin);
	//Buttons right
	gpios[eInputs::BTN7] = HAL_GPIO_ReadPin(BTN7_GPIO_Port, BTN7_Pin);
	gpios[eInputs::BTN8] = HAL_GPIO_ReadPin(BTN8_GPIO_Port, BTN8_Pin);
	gpios[eInputs::BTN9] = HAL_GPIO_ReadPin(BTN9_GPIO_Port, BTN9_Pin);
	gpios[eInputs::BTN10] = HAL_GPIO_ReadPin(BTN10_GPIO_Port, BTN10_Pin);
	gpios[eInputs::BTN11] = HAL_GPIO_ReadPin(BTN11_GPIO_Port, BTN11_Pin);
	gpios[eInputs::BTN12] = HAL_GPIO_ReadPin(BTN12_GPIO_Port, BTN12_Pin);
	//Rot left up
	gpios[eInputs::ROT1_DIG1] = HAL_GPIO_ReadPin(ROT1_DIG1_GPIO_Port,
	ROT1_DIG1_Pin);
	gpios[eInputs::ROT1_DIG2] = HAL_GPIO_ReadPin(ROT1_DIG2_GPIO_Port,
	ROT1_DIG2_Pin);
	gpios[eInputs::ROT1_DIG4] = HAL_GPIO_ReadPin(ROT1_DIG4_GPIO_Port,
	ROT1_DIG4_Pin);
	gpios[eInputs::ROT1_DIG8] = HAL_GPIO_ReadPin(ROT1_DIG8_GPIO_Port,
	ROT1_DIG8_Pin);
	//Rot right up
	gpios[eInputs::ROT2_DIG1] = HAL_GPIO_ReadPin(ROT2_DIG1_GPIO_Port,
	ROT2_DIG1_Pin);
	gpios[eInputs::ROT2_DIG2] = HAL_GPIO_ReadPin(ROT2_DIG2_GPIO_Port,
	ROT2_DIG2_Pin);
	gpios[eInputs::ROT2_DIG4] = HAL_GPIO_ReadPin(ROT2_DIG4_GPIO_Port,
	ROT2_DIG4_Pin);
	gpios[eInputs::ROT2_DIG8] = HAL_GPIO_ReadPin(ROT2_DIG8_GPIO_Port,
	ROT2_DIG8_Pin);
	//Rot left down
	gpios[eInputs::ROT3_DIG1] = HAL_GPIO_ReadPin(ROT3_DIG1_GPIO_Port,
	ROT3_DIG1_Pin);
	gpios[eInputs::ROT3_DIG2] = HAL_GPIO_ReadPin(ROT3_DIG2_GPIO_Port,
	ROT3_DIG2_Pin);
	gpios[eInputs::ROT3_DIG4] = HAL_GPIO_ReadPin(ROT3_DIG4_GPIO_Port,
	ROT3_DIG4_Pin);
	gpios[eInputs::ROT3_DIG8] = HAL_GPIO_ReadPin(ROT3_DIG8_GPIO_Port,
	ROT3_DIG8_Pin);
	//Rot right down
	gpios[eInputs::ROT4_DIG1] = HAL_GPIO_ReadPin(ROT4_DIG1_GPIO_Port,
	ROT4_DIG1_Pin);
	gpios[eInputs::ROT4_DIG2] = HAL_GPIO_ReadPin(ROT4_DIG2_GPIO_Port,
	ROT4_DIG2_Pin);
	gpios[eInputs::ROT4_DIG4] = HAL_GPIO_ReadPin(ROT4_DIG4_GPIO_Port,
	ROT4_DIG4_Pin);
	gpios[eInputs::ROT4_DIG8] = HAL_GPIO_ReadPin(ROT4_DIG8_GPIO_Port,
	ROT4_DIG8_Pin);
	//Encode Thum L
	gpios[eInputs::ROT5_DIG1] = HAL_GPIO_ReadPin(ROT5_DIG1_GPIO_Port,
	ROT5_DIG1_Pin);
	gpios[eInputs::ROT5_DIG2] = HAL_GPIO_ReadPin(ROT5_DIG2_GPIO_Port,
	ROT5_DIG2_Pin);
	gpios[eInputs::ROT5_DIG4] = HAL_GPIO_ReadPin(ROT5_DIG4_GPIO_Port,
	ROT5_DIG4_Pin);
	gpios[eInputs::ROT5_DIG8] = HAL_GPIO_ReadPin(ROT5_DIG8_GPIO_Port,
	ROT5_DIG8_Pin);

	//Encode Thum R
	gpios[eInputs::ROT6_DIG1] = HAL_GPIO_ReadPin(ROT6_DIG1_GPIO_Port,
	ROT6_DIG1_Pin);
	gpios[eInputs::ROT6_DIG2] = HAL_GPIO_ReadPin(ROT6_DIG2_GPIO_Port,
	ROT6_DIG2_Pin);
	gpios[eInputs::ROT6_DIG4] = HAL_GPIO_ReadPin(ROT6_DIG4_GPIO_Port,
	ROT6_DIG4_Pin);
	gpios[eInputs::ROT6_DIG8] = HAL_GPIO_ReadPin(ROT6_DIG8_GPIO_Port,
	ROT6_DIG8_Pin);
	//MPS left
	gpios[eInputs::JOY1_PUSH] = HAL_GPIO_ReadPin(JOY1_PUSH_GPIO_Port,
	JOY1_PUSH_Pin);
	gpios[eInputs::JOY1_UP] = HAL_GPIO_ReadPin(JOY1_A_GPIO_Port, JOY1_A_Pin);
	gpios[eInputs::JOY1_LEFT] = HAL_GPIO_ReadPin(JOY1_B_GPIO_Port, JOY1_B_Pin);
	gpios[eInputs::JOY1_DOWN] = HAL_GPIO_ReadPin(JOY1_C_GPIO_Port, JOY1_C_Pin);
	gpios[eInputs::JOY1_RIGHT] = HAL_GPIO_ReadPin(JOY1_D_GPIO_Port, JOY1_D_Pin);

	//MPS right
	gpios[eInputs::JOY2_PUSH] = HAL_GPIO_ReadPin(JOY2_PUSH_GPIO_Port,
	JOY2_PUSH_Pin);
	gpios[eInputs::JOY2_UP] = HAL_GPIO_ReadPin(JOY2_A_GPIO_Port, JOY2_A_Pin);
	gpios[eInputs::JOY2_LEFT] = HAL_GPIO_ReadPin(JOY2_B_GPIO_Port, JOY2_B_Pin);
	gpios[eInputs::JOY2_DOWN] = HAL_GPIO_ReadPin(JOY2_C_GPIO_Port, JOY2_C_Pin);
	gpios[eInputs::JOY2_RIGHT] = HAL_GPIO_ReadPin(JOY2_D_GPIO_Port, JOY2_D_Pin);

	//shifter
	gpios[eInputs::SHIFTER_L1] = HAL_GPIO_ReadPin(ShifterL_1_GPIO_Port,
	ShifterL_1_Pin);
	gpios[eInputs::SHIFTER_L2] = HAL_GPIO_ReadPin(ShifterL_2_GPIO_Port,
	ShifterL_2_Pin);
	gpios[eInputs::SHIFTER_R1] = HAL_GPIO_ReadPin(ShifterR_1_GPIO_Port,
	ShifterR_1_Pin);
	gpios[eInputs::SHIFTER_R2] = HAL_GPIO_ReadPin(ShifterR_2_GPIO_Port,
	ShifterR_2_Pin);

}

void AssembleButtonBits(CFanatecHandler *fanatecHandler) {
	uint8_t buttonByte0 = (gpios[eInputs::BTN11] << 4)/*a*/
	| (gpios[eInputs::BTN7] << 5)/*RSB*/
	| (gpios[eInputs::BTN9] << 6)/*rt*/
	| (gpios[eInputs::BTN8] << 7);/*rb*/

	uint8_t buttonByte1 = (gpios[eInputs::SHIFTER_L1] << 3)/*shift l*/
	| (gpios[eInputs::SHIFTER_R1] << 0)/*shift r*/
	| (gpios[eInputs::BTN1] << 1)/*lsb*/
	| (gpios[eInputs::BTN12] << 2)/*option 3 stripes*/
	| (gpios[eInputs::BTN3] << 4)/*lt*/
	| (gpios[eInputs::BTN2] << 5)/*lb*/
	| (gpios[eInputs::BTN6] << 6)/*2 square*/
	| (gpios[eInputs::BTN4] << 7)/*y*/;

	uint8_t buttonByte2 = (gpios[eInputs::BTN10] << 2)/*B*/
	| (gpios[eInputs::BTN5] << 3);/*x*/

	if (gpios[eInputs::JOY2_UP] == 1 || gpios[eInputs::JOY2_RIGHT] == 1
			|| gpios[eInputs::JOY2_LEFT] == 1
			|| gpios[eInputs::JOY2_DOWN] == 1) {

		buttonByte0 |= (gpios[eInputs::JOY2_UP] << 0)/*d-pad up*/
		| (gpios[eInputs::JOY2_LEFT] << 1)/*d-pad left*/
		| (gpios[eInputs::JOY2_RIGHT] << 2)/*d-pad right*/
		| (gpios[eInputs::JOY2_DOWN] << 3)/*d-pad down*/;

	} else if (gpios[eInputs::JOY2_PUSH] == 1) {
		buttonByte2 |= (gpios[eInputs::JOY2_PUSH] << 1) /*DPAD push*/;
	} else {
//no D-PAD press
	}

	if (gpios[eInputs::JOY1_UP] && gpios[eInputs::JOY1_RIGHT]) {
		fanatecHandler->fanatecDataOut.axisX = 0x7F;
		fanatecHandler->fanatecDataOut.axisY = 0x7F;
	} else if (gpios[eInputs::JOY1_RIGHT] && gpios[eInputs::JOY1_DOWN]) {
		fanatecHandler->fanatecDataOut.axisX = 0x7F;
		fanatecHandler->fanatecDataOut.axisY = 0x80;
	} else if (gpios[eInputs::JOY1_DOWN] && gpios[eInputs::JOY1_LEFT]) {
		fanatecHandler->fanatecDataOut.axisX = 0x80;
		fanatecHandler->fanatecDataOut.axisY = 0x80;
	} else if (gpios[eInputs::JOY1_LEFT] && gpios[eInputs::JOY1_UP]) {
		fanatecHandler->fanatecDataOut.axisX = 0x80;
		fanatecHandler->fanatecDataOut.axisY = 0x7F;
	} else if (gpios[eInputs::JOY1_UP]) {
		fanatecHandler->fanatecDataOut.axisX = 0x00;
		fanatecHandler->fanatecDataOut.axisY = 0x7F;
	} else if (gpios[eInputs::JOY1_RIGHT]) {
		fanatecHandler->fanatecDataOut.axisX = 0x7F;
		fanatecHandler->fanatecDataOut.axisY = 0x00;
	} else if (gpios[eInputs::JOY1_DOWN]) {
		fanatecHandler->fanatecDataOut.axisX = 0x00;
		fanatecHandler->fanatecDataOut.axisY = 0x80;
	} else if (gpios[eInputs::JOY1_LEFT]) {
		fanatecHandler->fanatecDataOut.axisX = 0x80;
		fanatecHandler->fanatecDataOut.axisY = 0x00;
	} else {
		fanatecHandler->fanatecDataOut.axisX = 0x00;
		fanatecHandler->fanatecDataOut.axisY = 0x00;
	}

	fanatecHandler->fanatecDataOut.buttons[0] = buttonByte0;
	fanatecHandler->fanatecDataOut.buttons[1] = buttonByte1;
	fanatecHandler->fanatecDataOut.buttons[2] = buttonByte2;
}

void UART_SendLR() {
	HAL_UART_Transmit(&huart4, (uint8_t*) "\r\n", 2, 1000);
}

void UART_SendString(const char *req) {

	char uartTxBuffer[128];

	int size = sprintf(uartTxBuffer, "%s", req);
	HAL_UART_Transmit(&huart4, (uint8_t*) uartTxBuffer, size, 1000);
}

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void) {
	/* USER CODE BEGIN 1 */

	/* USER CODE END 1 */

	/* MCU Configuration--------------------------------------------------------*/

	/* Reset of all peripherals, Initializes the Flash interface and the Systick. */

	HAL_Init();

	/* USER CODE BEGIN Init */

	/* USER CODE END Init */

	/* Configure the system clock */
	SystemClock_Config();

	/* USER CODE BEGIN SysInit */

	/* USER CODE END SysInit */

	/* Initialize all configured peripherals */
	MX_GPIO_Init();
	MX_DMA_Init();
	MX_SPI1_Init();
	MX_SPI2_Init();
	MX_UART4_Init();
	/* USER CODE BEGIN 2 */
//	HAL_UART_Receive_IT(&huart4, Rx_data, 1);
	/* USER CODE END 2 */

	/* Init scheduler */
	osKernelInitialize();

	/* Call init function for freertos objects (in freertos.c) */
	defaultTaskHandle = osThreadNew(StartDefaultTask, NULL,
			&defaultTask_attributes);

	/* Call init function for freertos objects (in freertos.c) */
	fanatecComHandlerHandle = osThreadNew(TASK_FanatecComHandler, NULL,
			&fanatecComHandlerTask_attributes);

	gpioHandlerHandle = osThreadNew(TASK_GPIOHandler, NULL,
			&gpioHandlerTask_attributes);

	uartComkHandle = osThreadNew(TASK_UARTComHandler, NULL,
			&uartCom_attributes);
	/* Start scheduler */
	osKernelStart();

	/* We should never get here as control is now taken by the scheduler */
	/* Infinite loop */
	/* USER CODE BEGIN WHILE */

	/* USER CODE END WHILE */

	/* USER CODE BEGIN 3 */
//	}
	/* USER CODE END 3 */
}

void WakeupAnimation() {
	HAL_GPIO_WritePin(BTN1_LED_GPIO_Port, BTN1_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN2_LED_GPIO_Port, BTN2_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN3_LED_GPIO_Port, BTN3_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN4_LED_GPIO_Port, BTN4_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN5_LED_GPIO_Port, BTN5_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN6_LED_GPIO_Port, BTN6_LED_Pin, GPIO_PIN_RESET);

	HAL_GPIO_WritePin(BTN7_LED_GPIO_Port, BTN7_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN8_LED_GPIO_Port, BTN8_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN9_LED_GPIO_Port, BTN9_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN10_LED_GPIO_Port, BTN10_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN11_LED_GPIO_Port, BTN11_LED_Pin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(BTN12_LED_GPIO_Port, BTN12_LED_Pin, GPIO_PIN_RESET);

	osDelay(10);

	HAL_GPIO_WritePin(BTN1_LED_GPIO_Port, BTN1_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN2_LED_GPIO_Port, BTN2_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN3_LED_GPIO_Port, BTN3_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN4_LED_GPIO_Port, BTN4_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN5_LED_GPIO_Port, BTN5_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN6_LED_GPIO_Port, BTN6_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN12_LED_GPIO_Port, BTN12_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN11_LED_GPIO_Port, BTN11_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN10_LED_GPIO_Port, BTN10_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN9_LED_GPIO_Port, BTN9_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN8_LED_GPIO_Port, BTN8_LED_Pin, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN7_LED_GPIO_Port, BTN7_LED_Pin, GPIO_PIN_SET);
	osDelay(500);
	HAL_GPIO_WritePin(BTN7_LED_GPIO_Port, BTN7_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN8_LED_GPIO_Port, BTN8_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN9_LED_GPIO_Port, BTN9_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN10_LED_GPIO_Port, BTN10_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN11_LED_GPIO_Port, BTN11_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN12_LED_GPIO_Port, BTN12_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN6_LED_GPIO_Port, BTN6_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN5_LED_GPIO_Port, BTN5_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN4_LED_GPIO_Port, BTN4_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN3_LED_GPIO_Port, BTN3_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN2_LED_GPIO_Port, BTN2_LED_Pin, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(BTN1_LED_GPIO_Port, BTN1_LED_Pin, GPIO_PIN_RESET);
	osDelay(1000);

	HAL_GPIO_WritePin(BTN6_LED_GPIO_Port, BTN6_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN12_LED_GPIO_Port, BTN12_LED_Pin, GPIO_PIN_SET);

	osDelay(100);

	HAL_GPIO_WritePin(BTN5_LED_GPIO_Port, BTN5_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN11_LED_GPIO_Port, BTN11_LED_Pin, GPIO_PIN_SET);

	osDelay(100);

	HAL_GPIO_WritePin(BTN4_LED_GPIO_Port, BTN4_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN10_LED_GPIO_Port, BTN10_LED_Pin, GPIO_PIN_SET);

	osDelay(100);

	HAL_GPIO_WritePin(BTN3_LED_GPIO_Port, BTN3_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN9_LED_GPIO_Port, BTN9_LED_Pin, GPIO_PIN_SET);

	osDelay(100);

	HAL_GPIO_WritePin(BTN2_LED_GPIO_Port, BTN2_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN8_LED_GPIO_Port, BTN8_LED_Pin, GPIO_PIN_SET);

	osDelay(100);

	HAL_GPIO_WritePin(BTN1_LED_GPIO_Port, BTN1_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN7_LED_GPIO_Port, BTN7_LED_Pin, GPIO_PIN_SET);

}

void TASK_GPIOHandler(void *argument) {
	while (1) {
		ReadGPIOs();
		osDelay(5);
	}
}

void TASK_UARTComHandler(void *argument) {
	while (1) {

		n =
				sprintf(uartTxBuffer,
						"{%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d}",
						gpios[0], gpios[1], gpios[2], gpios[3], gpios[4],
						gpios[5], gpios[6], gpios[7], gpios[8], gpios[9],
						gpios[10], gpios[11], gpios[12], gpios[13], gpios[14],
						gpios[15], gpios[16], gpios[17], gpios[18], gpios[19],
						gpios[20], gpios[21], gpios[22], gpios[23], gpios[24],
						gpios[25], gpios[26], gpios[27], gpios[28], gpios[29],
						gpios[30], gpios[31], gpios[32], gpios[33], gpios[34],
						gpios[35], gpios[36], gpios[37], gpios[38], gpios[39],
						gpios[40], gpios[41], gpios[42], gpios[43], gpios[44],
						gpios[45], gpios[46], gpios[47], gpios[48], gpios[49]);

		uartREsult = HAL_UART_Transmit(&huart4, (uint8_t*) uartTxBuffer, n,
				1000);
		UART_SendLR();
		osDelay(100);
	}

}

void TASK_FanatecComHandler(void *argument) {

	CFanatecHandler *fanatecHandler = new CFanatecHandler(0xa5, 0x04);

	while (1) {
		AssembleButtonBits(fanatecHandler);
		fanatecHandler->CalcOutgoingCRC();
		wTransferState = TRANSFER_WAIT;
		if (HAL_SPI_TransmitReceive_DMA(&hspi1,
				(uint8_t*) fanatecHandler->fanatecDataOut.raw,
				(uint8_t*) fanatecHandler->fanatecDataIn.raw,
				fanatecHandler->GetBufferSize()) != HAL_OK) {
		}
		while (wTransferState == TRANSFER_WAIT) {
		}
	}
}

void StartDefaultTask(void *argument) {
	/* USER CODE BEGIN 5 */

	WakeupAnimation();

	HAL_GPIO_WritePin(BTN1_LED_GPIO_Port, BTN1_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN2_LED_GPIO_Port, BTN2_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN3_LED_GPIO_Port, BTN3_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN4_LED_GPIO_Port, BTN4_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN5_LED_GPIO_Port, BTN5_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN6_LED_GPIO_Port, BTN6_LED_Pin, GPIO_PIN_SET);

	HAL_GPIO_WritePin(BTN7_LED_GPIO_Port, BTN7_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN8_LED_GPIO_Port, BTN8_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN9_LED_GPIO_Port, BTN9_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN10_LED_GPIO_Port, BTN10_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN11_LED_GPIO_Port, BTN11_LED_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN12_LED_GPIO_Port, BTN12_LED_Pin, GPIO_PIN_SET);
	/* Infinite loop */

	while (1) {

		osDelay(1000);

	}
	/* USER CODE END 5 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void) {
	RCC_OscInitTypeDef RCC_OscInitStruct = { 0 };
	RCC_ClkInitTypeDef RCC_ClkInitStruct = { 0 };

	/** Configure the main internal regulator output voltage
	 */
	HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
	RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
	RCC_OscInitStruct.PLL.PLLN = 10;
	RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
	RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
	RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
			| RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) {
		Error_Handler();
	}
}
extern "C" {
/* USER CODE BEGIN 4 */

void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi) {
	/* Turn LED3 on: Transfer in transmission/reception process is complete */
	//BSP_LED_On(LED3);
	wTransferState = TRANSFER_COMPLETE;
	cntSucc++;
}

/**
 * @brief  SPI error callbacks.
 * @param  hspi: SPI handle
 * @note   This example shows a simple way to report transfer error, and you can
 *         add your own implementation.
 * @retval None
 */
void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi) {
	wTransferState = TRANSFER_ERROR;
	cntErr++;
}
}
/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void) {
	/* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1) {
	}
	/* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
