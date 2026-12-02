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
 *
 *idle:	3.17k
 right paddle 1k
 left paddle: 0.33k
 both: 0.27k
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
#include "adc.h"
#include "dma.h"
#include "fdcan.h"
#include "i2c.h"
#include "spi.h"
#include "usart.h"
#include "usb_device.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "CCANTask.hpp"
#include <Lib/System/CEEPROMManager.hpp>
#include <Lib/Peripheral/CButton.hpp>
#include <Lib/Utils/CUtils.hpp>
#include <string>
#include <vector>
#include <string.h>
#include "CFanatecHandler.hpp"
#include "CLIN.hpp"
#include <functional>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
uint16_t adc_values1[3];
uint16_t adc_values5[2];

uint16_t in1Raw = 0;
uint16_t in2Raw = 0;

float in1 = 0;
float in1Smooth = 0;
float in2 = 0;
float in2Smooth = 0;

int cntSucc = 0;
int cntErr = 0;
int adcCallBackCnt = 0;

#define FILTER_SIZE 8  // number of values for the average

typedef struct {
	float buffer[FILTER_SIZE];
	uint8_t index;
	uint8_t count;
} MovingAverage_t;

MovingAverage_t my_filter;

bool isTelActive;
bool isSpeakActive;
bool isMinusActive;
bool isPlusActive;
bool isModeActive;
bool isRaendPressActive;

bool isTempomatActive;
bool isResActive;

bool isUp1Active;
bool isUp2Active;
bool isDown1Active;
bool isDown2Active;
bool isSetActive;

bool isM1_1_Active;
bool isM1_2_Active;

bool isIdle;
bool isReandUp;
bool isReandDown;
bool isShiftUp;
bool isShiftDown;

int byte4 = 0;
int byte7 = 0;
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
enum {
	TRANSFER_WAIT, TRANSFER_COMPLETE, TRANSFER_ERROR
};
__IO uint32_t wTransferState = TRANSFER_WAIT;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */
void CanCom(void *argument);

osThreadId_t canComHandle;
const osThreadAttr_t canCom_attributes = { .name = "canCom", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 4, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

void StatusLedTask(void *argument);

osThreadId_t StatusLedHandle;
const osThreadAttr_t StatusLed_attributes = { .name = "status led", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 4, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

void IOTask(void *argument);

osThreadId_t IOHandle;
const osThreadAttr_t IO_attributes = { .name = "io", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 4, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

void TASK_FanatecComHandler(void *argument);

osThreadId_t fanatecComHandlerHandle;
const osThreadAttr_t fanatecComHandlerTask_attributes = { .name = "fanateccom",
		.attr_bits =
		osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL,
		.stack_size = 256 * 4, .priority = (osPriority_t) osPriorityNormal,
		.tz_module = 0, .reserved = 0 };

void TASK_BMWWheelCom(void *argument);

osThreadId_t bmwWheelComHandle;
const osThreadAttr_t bmwWheelComTask_attributes = { .name = "bmwwheellin",
		.attr_bits =
		osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL,
		.stack_size = 256 * 4, .priority = (osPriority_t) osPriorityNormal,
		.tz_module = 0, .reserved = 0 };
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
// initialise the filter
void moving_average_init(MovingAverage_t *filter) {
	for (int i = 0; i < FILTER_SIZE; i++) {
		filter->buffer[i] = 0.0f;
	}
	filter->index = 0;
	filter->count = 0;
}

float adc_to_voltage(uint16_t adc_value) {
	const float VREF = 3.3f;   // Referenzspannung
	return ((float) adc_value / 0xFFF) * VREF;
}

// add a new value and compute the average
float moving_average_update(MovingAverage_t *filter, float new_sample) {
	filter->buffer[filter->index] = new_sample;
	filter->index = (filter->index + 1) % FILTER_SIZE;

	if (filter->count < FILTER_SIZE) {
		filter->count++;
	}

	float sum = 0.0f;
	for (int i = 0; i < filter->count; i++) {
		sum += filter->buffer[i];
	}

	return sum / (float) filter->count;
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
	MX_ADC5_Init();
	MX_FDCAN1_Init();
	MX_FDCAN2_Init();
	MX_FDCAN3_Init();
	MX_I2C3_Init();
	MX_I2C4_Init();
	MX_SPI1_Init();
	MX_SPI2_Init();
	MX_USART1_UART_Init();
	MX_USART3_UART_Init();
	MX_ADC1_Init();
	/* USER CODE BEGIN 2 */
	//moving_average_init(&my_filter);
	HAL_ADC_Start_DMA(&hadc5, (uint32_t*) adc_values5, 2);
	//MX_USB_Device_Init();
	//	HAL_ADC_Start_DMA(&hadc5, (uint32_t*) adc_values5, 2);
	/* USER CODE END 2 */

	/* Init scheduler */
	osKernelInitialize();

	/* Call init function for freertos objects (in cmsis_os2.c) */

	//canComHandle = osThreadNew(CanCom, NULL, &canCom_attributes);
	StatusLedHandle = osThreadNew(StatusLedTask, NULL, &StatusLed_attributes);
	IOHandle = osThreadNew(IOTask, NULL, &IO_attributes);
	fanatecComHandlerHandle = osThreadNew(TASK_FanatecComHandler, NULL,
			&fanatecComHandlerTask_attributes);

	bmwWheelComHandle = osThreadNew(TASK_BMWWheelCom, NULL,
			&bmwWheelComTask_attributes);

	/* Start scheduler */
	osKernelStart();

	/* USER CODE END 3 */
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
	RCC_OscInitStruct.PLL.PLLN = 12;
	RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
	RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV4;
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

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK) {
		Error_Handler();
	}
}

void CanCom(void *argument) {

	CCANTask *_canTask = new CCANTask(&hfdcan1, &hfdcan2, &hspi1,
	SPI1_CS_1_GPIO_Port, SPI1_CS_1_Pin,
	SPI1_CS_2_GPIO_Port, SPI1_CS_2_Pin);

	while (1) {
		_canTask->Task();
	}

}

void StatusLedTask(void *argument) {

	while (1) {
		HAL_GPIO_WritePin(STATUS_LED_GPIO_Port, STATUS_LED_Pin, GPIO_PIN_SET);
		osDelay(500);
		HAL_GPIO_WritePin(STATUS_LED_GPIO_Port, STATUS_LED_Pin, GPIO_PIN_RESET);
		osDelay(500);

	}

}

void IOTask(void *argument) {

	while (1) {
		HAL_GPIO_WritePin(SS_OUT_1_GPIO_Port, SS_OUT_1_Pin, GPIO_PIN_SET);
		HAL_GPIO_WritePin(SS_OUT_2_GPIO_Port, SS_OUT_2_Pin, GPIO_PIN_SET);
		HAL_GPIO_WritePin(SS_OUT_3_GPIO_Port, SS_OUT_3_Pin, GPIO_PIN_SET);
		HAL_GPIO_WritePin(SS_OUT_4_GPIO_Port, SS_OUT_4_Pin, GPIO_PIN_SET);

		osDelay(1500);

		//HAL_GPIO_WritePin(SS_OUT_1_GPIO_Port, SS_OUT_1_Pin, GPIO_PIN_RESET);
		//HAL_GPIO_WritePin(SS_OUT_2_GPIO_Port, SS_OUT_2_Pin, GPIO_PIN_RESET);
		//HAL_GPIO_WritePin(SS_OUT_3_GPIO_Port, SS_OUT_3_Pin, GPIO_PIN_RESET);
		//HAL_GPIO_WritePin(SS_OUT_4_GPIO_Port, SS_OUT_4_Pin, GPIO_PIN_RESET);

		osDelay(1500);

	}

}
uint32_t btn = 0;
unsigned long startTime = 0;
int cnt = 0;

void AssembleButtonBits(CFanatecHandler *fanatecHandler) {

	uint8_t buttonByte0 = (isM1_1_Active << 4)/*a*/
	| (isM1_2_Active << 5)/*RSB*/
	| (isMinusActive << 6)/*rt*/
	| (isPlusActive << 7);/*rb*/

	uint8_t buttonByte1 = (isShiftDown << 3)/*shift l*/
	| (isShiftUp << 0)/*shift r*/
	| (isSetActive << 1)/*lsb*/
	| (isTempomatActive << 2)/*option 3 stripes*/
	| (isUp2Active << 4)/*lt*/
	| (isDown2Active << 5)/*lb*/
	| (isModeActive << 6)/*2 square*/
	| (isSpeakActive << 7)/*y*/;

	uint8_t buttonByte2 = (isResActive << 2)/*B*/
	| (isTelActive << 3);/*x*/

	buttonByte0 |= (isReandUp << 0)/*d-pad up*/
	| (isUp1Active << 1)/*d-pad left*/
	| (isDown1Active << 2)/*d-pad right*/
	| (isReandDown << 3)/*d-pad down*/;

	buttonByte2 |= (isRaendPressActive << 1) /*DPAD push*/;

//	if (gpios[eInputs::JOY1_UP] && gpios[eInputs::JOY1_RIGHT]) {
//		fanatecHandler->fanatecDataOut.axisX = 0x7F;
//		fanatecHandler->fanatecDataOut.axisY = 0x7F;
//	} else if (gpios[eInputs::JOY1_RIGHT] && gpios[eInputs::JOY1_DOWN]) {
//		fanatecHandler->fanatecDataOut.axisX = 0x7F;
//		fanatecHandler->fanatecDataOut.axisY = 0x80;
//	} else if (gpios[eInputs::JOY1_DOWN] && gpios[eInputs::JOY1_LEFT]) {
//		fanatecHandler->fanatecDataOut.axisX = 0x80;
//		fanatecHandler->fanatecDataOut.axisY = 0x80;
//	} else if (gpios[eInputs::JOY1_LEFT] && gpios[eInputs::JOY1_UP]) {
//		fanatecHandler->fanatecDataOut.axisX = 0x80;
//		fanatecHandler->fanatecDataOut.axisY = 0x7F;
//	} else if (gpios[eInputs::JOY1_UP]) {
//		fanatecHandler->fanatecDataOut.axisX = 0x00;
//		fanatecHandler->fanatecDataOut.axisY = 0x7F;
//	} else if (gpios[eInputs::JOY1_RIGHT]) {
//		fanatecHandler->fanatecDataOut.axisX = 0x7F;
//		fanatecHandler->fanatecDataOut.axisY = 0x00;
//	} else if (gpios[eInputs::JOY1_DOWN]) {
//		fanatecHandler->fanatecDataOut.axisX = 0x00;
//		fanatecHandler->fanatecDataOut.axisY = 0x80;
//	} else if (gpios[eInputs::JOY1_LEFT]) {
//		fanatecHandler->fanatecDataOut.axisX = 0x80;
//		fanatecHandler->fanatecDataOut.axisY = 0x00;
//	} else {
//		fanatecHandler->fanatecDataOut.axisX = 0x00;
//		fanatecHandler->fanatecDataOut.axisY = 0x00;
//	}

	fanatecHandler->fanatecDataOut.axisX = 128;
	fanatecHandler->fanatecDataOut.axisY = 255;

	fanatecHandler->fanatecDataOut.buttons[0] = buttonByte0;
	fanatecHandler->fanatecDataOut.buttons[1] = buttonByte1;
	fanatecHandler->fanatecDataOut.buttons[2] = buttonByte2;

}

void TASK_FanatecComHandler(void *argument) {

	CFanatecHandler *fanatecHandler = new CFanatecHandler(0xa5, 0x06);

	while (1) {
		AssembleButtonBits(fanatecHandler);

		fanatecHandler->CalcOutgoingCRC();
		wTransferState = TRANSFER_WAIT;
		if (HAL_SPI_TransmitReceive_DMA(&hspi2,
				(uint8_t*) fanatecHandler->fanatecDataOut.raw,
				(uint8_t*) fanatecHandler->fanatecDataIn.raw,
				fanatecHandler->GetBufferSize()) != HAL_OK) {
		}
		while (wTransferState == TRANSFER_WAIT) {
			osDelay(1);
		}
	}
}

eLINError::eLINError linError;

SLINMessage buttonMsg;
uint32_t callbackcnt = 0;
unsigned char lastID = 0;

void TASK_BMWWheelCom(void *argument) {

	HAL_GPIO_WritePin(SLP_N_LIN1_GPIO_Port, SLP_N_LIN1_Pin, GPIO_PIN_SET);

	SLINMessage msg1;

	CLIN *_lin = new CLIN(&huart1, [](SLINMessage *msg) {
		callbackcnt++;
		lastID = msg->id;

		if (msg->id == 0x01) {
			isTelActive = (msg->data[1] >> 0) & 0x01;

			isSpeakActive = (msg->data[2] >> 0) & 0x01;
			isMinusActive = (msg->data[2] >> 2) & 0x01;
			isPlusActive = (msg->data[2] >> 3) & 0x01;
			isModeActive = (msg->data[2] >> 4) & 0x01;
			isRaendPressActive = (msg->data[2] >> 6) & 0x01;

			isTempomatActive = (msg->data[3] >> 0) & 0x01;
			isResActive = (msg->data[3] >> 4) & 0x01;

			isUp1Active = (msg->data[4] == 0x01) ? true : false;
			isUp2Active = (msg->data[4] == 0x02) ? true : false;
			isDown1Active = (msg->data[4] == 0x05) ? true : false;
			isDown2Active = (msg->data[4] == 0x06) ? true : false;
			isSetActive = (msg->data[4] >> 4) & 0x01;

			isM1_1_Active = (msg->data[5] >> 0) & 0x01;
			isM1_2_Active = (msg->data[5] >> 4) & 0x01;

			if (msg->data[7] == 0xC0) {
				isIdle = true;
				isReandUp = false;
				isReandDown = false;
			} else if ((msg->data[7] >= 209) && (msg->data[7] <= 212)) {
				isIdle = false;
				isReandUp = true;
				isReandDown = false;
			} else if ((msg->data[7] >= 225) && (msg->data[7] <= 228)) {
				isIdle = false;
				isReandUp = false;
				isReandDown = true;
			}
//			isIdle = (msg->data[7] == 0xC0);
//			isReandUp = (msg->data[7] == 0xD1);
//			isReandDown = (msg->data[7] == 0xE1);

			byte4 = msg->data[4];
			byte7 = msg->data[7];
		}
	});
	_lin->InitLINMessage(&msg1, 0x2B, 4, true);
	_lin->InitLINMessage(&buttonMsg, 0x01, 8, true);
	msg1.data[1] = 0xFE;
	msg1.dlc = 4;

	while (1) {
		_lin->sendLinMessage(&msg1);
		osDelay(30);
		linError = _lin->sendLINRequest(&buttonMsg);
		osDelay(30);
	}
}

extern "C" {
/* USER CODE BEGIN 4 */

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) {
	adcCallBackCnt++;

	in1Raw = adc_values5[0];

	if ((in1Raw >= 430) && (in1Raw <= 470)) {
		isShiftUp = false;
		isShiftDown = false;
	} else if ((in1Raw >= 260) && (in1Raw <= 300)) {
		isShiftUp = true;
		isShiftDown = false;
	} else if ((in1Raw >= 110) && (in1Raw <= 140)) {
		isShiftUp = false;
		isShiftDown = true;
	} else if ((in1Raw >= 90) && (in1Raw <= 110)) {
		isShiftUp = true;
		isShiftDown = true;
	}

//	in1 = adc_to_voltage(adc_values5[0]);
//	in1Smooth = moving_average_update(&my_filter, adc_to_voltage(adc_values5[0]));

	//in2 = adc_to_voltage(adc_values5[1]);
}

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
