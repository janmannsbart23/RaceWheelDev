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
#include "fdcan.h"
#include "spi.h"
#include "gpio.h"
#include "dma.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <Lib/Peripheral/Light/CVirtualLedStrip.hpp>
#include <Lib/Peripheral/Light/CWS2812BLEDStrip.hpp>
#include "Lib/Peripheral/Light/CRainbowAnimation.hpp"
#include "Lib/Peripheral/Light/CSolidAnimation.hpp"
#include "Lib/Peripheral/Light/CColorWipeAnimation.hpp"
#include <Lib/Bussystems/CAN/CCANSTM32G4.hpp>
#include <Lib/Protocols/CFanatecHandler.hpp>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
osThreadId_t fanatecComHandlerHandle;
const osThreadAttr_t fanatecComHandlerTask_attributes = { .name = "fanateccom",
		.attr_bits =
		osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL,
		.stack_size = 256 * 4, .priority = (osPriority_t) osPriorityNormal,
		.tz_module = 0, .reserved = 0 };

osThreadId_t interboardComHandlerHandle;
const osThreadAttr_t interboardComHandlerTask_attributes = { .name =
		"interboard", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 4, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

osThreadId_t gpioHandlerHandle;
const osThreadAttr_t gpioHandlerTask_attributes = { .name = "gpio", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 4, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

osThreadId_t canrxHandlerHandle;
const osThreadAttr_t canrxHandlerTask_attributes = { .name = "canrx",
		.attr_bits =
		osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL,
		.stack_size = 256 * 4, .priority = (osPriority_t) osPriorityNormal,
		.tz_module = 0, .reserved = 0 };
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
enum {
	TRANSFER_WAIT, TRANSFER_COMPLETE, TRANSFER_ERROR
};
__IO uint32_t wTransferState = TRANSFER_WAIT;

uint64_t cntSucc = 0;
uint64_t cntErr = 0;
uint64_t cntTxSucc = 0;

namespace eSwitchRotaryColor {
enum eSwitchRotaryColor {
	OFF = 0,
	RED = 1,
	GREEN = 2,
	ORANGE = 3,
	YELLOW = 4,
	PINK = 5,
	MAGENTA = 6,
	BLUE = 7,
	WHITE = 8,
};
}
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

uint8_t gpios[48] = { 0 };

namespace eInputs {
enum eInputs {
	BTN1 = 0,
	BTN2 = 1,
	BTN3 = 2,
	BTN4 = 3,
	BTN5 = 4,
	BTN6 = 5,
	ROT_0_DIG1 = 6,
	ROT_0_DIG2 = 7,
	ROT_0_DIG4 = 8,
	ROT_0_DIG8 = 9,
	ROT_1_DIG1 = 10,
	ROT_1_DIG2 = 11,
	ROT_1_DIG4 = 12,
	ROT_1_DIG8 = 13,
	ROT_2_DIG1 = 14,
	ROT_2_DIG2 = 15,
	ROT_2_DIG4 = 16,
	ROT_2_DIG8 = 17,
	ROT_3_DIG1 = 18,
	ROT_3_DIG2 = 19,
	ROT_3_DIG4 = 20,
	ROT_3_DIG8 = 21,
	ROT_4_DIG1 = 22,
	ROT_4_DIG2 = 23,
	ROT_4_DIG4 = 24,
	ROT_4_DIG8 = 25,
	ROT_5_DIG1 = 26,
	ROT_5_DIG2 = 27,
	ROT_5_DIG4 = 28,
	ROT_5_DIG8 = 29,
	ROT_6_DIG1 = 30,
	ROT_6_DIG2 = 31,
	ROT_6_DIG4 = 32,
	ROT_6_DIG8 = 33,
	JOY1_PUSH = 34,
	JOY1_UP = 35,
	JOY1_RIGHT = 36,
	JOY1_DOWN = 37,
	JOY1_LEFT = 38,
	JOY2_PUSH = 39,
	JOY2_UP = 40,
	JOY2_RIGHT = 41,
	JOY2_DOWN = 42,
	JOY2_LEFT = 43,
	SHIFTER_L1 = 44,
	SHIFTER_L2 = 45,
	SHIFTER_R1 = 46,
	SHIFTER_R2 = 47,
};
}

void ReadGPIOs() {
	//Buttons left
	gpios[eInputs::BTN1] = HAL_GPIO_ReadPin(BTN_1_GPIO_Port, BTN_1_Pin);
	gpios[eInputs::BTN2] = HAL_GPIO_ReadPin(BTN_2_GPIO_Port, BTN_2_Pin);
	gpios[eInputs::BTN3] = HAL_GPIO_ReadPin(BTN_3_GPIO_Port, BTN_3_Pin);
	gpios[eInputs::BTN4] = HAL_GPIO_ReadPin(BTN_4_GPIO_Port, BTN_4_Pin);
	gpios[eInputs::BTN5] = HAL_GPIO_ReadPin(BTN_5_GPIO_Port, BTN_5_Pin);
	gpios[eInputs::BTN6] = HAL_GPIO_ReadPin(BTN_6_GPIO_Port, BTN_6_Pin);

	//Rot left up
	gpios[eInputs::ROT_0_DIG1] = HAL_GPIO_ReadPin(ROT_0_DIG1_GPIO_Port,
	ROT_0_DIG1_Pin);
	gpios[eInputs::ROT_0_DIG2] = HAL_GPIO_ReadPin(ROT_0_DIG2_GPIO_Port,
	ROT_0_DIG2_Pin);
	gpios[eInputs::ROT_0_DIG4] = HAL_GPIO_ReadPin(ROT_0_DIG4_GPIO_Port,
	ROT_0_DIG4_Pin);
	gpios[eInputs::ROT_0_DIG8] = HAL_GPIO_ReadPin(ROT_0_DIG8_GPIO_Port,
	ROT_0_DIG8_Pin);
	//Rot left up
	gpios[eInputs::ROT_1_DIG1] = HAL_GPIO_ReadPin(ROT_1_DIG1_GPIO_Port,
	ROT_1_DIG1_Pin);
	gpios[eInputs::ROT_1_DIG2] = HAL_GPIO_ReadPin(ROT_1_DIG2_GPIO_Port,
	ROT_1_DIG2_Pin);
	gpios[eInputs::ROT_1_DIG4] = HAL_GPIO_ReadPin(ROT_1_DIG4_GPIO_Port,
	ROT_1_DIG4_Pin);
	gpios[eInputs::ROT_1_DIG8] = HAL_GPIO_ReadPin(ROT_1_DIG8_GPIO_Port,
	ROT_1_DIG8_Pin);
	//Rot right up
	gpios[eInputs::ROT_2_DIG1] = HAL_GPIO_ReadPin(ROT_2_DIG1_GPIO_Port,
	ROT_2_DIG1_Pin);
	gpios[eInputs::ROT_2_DIG2] = HAL_GPIO_ReadPin(ROT_2_DIG2_GPIO_Port,
	ROT_2_DIG2_Pin);
	gpios[eInputs::ROT_2_DIG4] = HAL_GPIO_ReadPin(ROT_2_DIG4_GPIO_Port,
	ROT_2_DIG4_Pin);
	gpios[eInputs::ROT_2_DIG8] = HAL_GPIO_ReadPin(ROT_2_DIG8_GPIO_Port,
	ROT_2_DIG8_Pin);
	//Rot left down
	gpios[eInputs::ROT_3_DIG1] = HAL_GPIO_ReadPin(ROT_3_DIG1_GPIO_Port,
	ROT_3_DIG1_Pin);
	gpios[eInputs::ROT_3_DIG2] = HAL_GPIO_ReadPin(ROT_3_DIG2_GPIO_Port,
	ROT_3_DIG2_Pin);
	gpios[eInputs::ROT_3_DIG4] = HAL_GPIO_ReadPin(ROT_3_DIG4_GPIO_Port,
	ROT_3_DIG4_Pin);
	gpios[eInputs::ROT_3_DIG8] = HAL_GPIO_ReadPin(ROT_3_DIG8_GPIO_Port,
	ROT_3_DIG8_Pin);
	//Rot right down
	gpios[eInputs::ROT_4_DIG1] = HAL_GPIO_ReadPin(ROT_4_DIG1_GPIO_Port,
	ROT_4_DIG1_Pin);
	gpios[eInputs::ROT_4_DIG2] = HAL_GPIO_ReadPin(ROT_4_DIG2_GPIO_Port,
	ROT_4_DIG2_Pin);
	gpios[eInputs::ROT_4_DIG4] = HAL_GPIO_ReadPin(ROT_4_DIG4_GPIO_Port,
	ROT_4_DIG4_Pin);
	gpios[eInputs::ROT_4_DIG8] = HAL_GPIO_ReadPin(ROT_4_DIG8_GPIO_Port,
	ROT_4_DIG8_Pin);
	//Encode Thum L
	gpios[eInputs::ROT_5_DIG1] = HAL_GPIO_ReadPin(ROT_5_DIG1_GPIO_Port,
	ROT_5_DIG1_Pin);
	gpios[eInputs::ROT_5_DIG2] = HAL_GPIO_ReadPin(ROT_5_DIG2_GPIO_Port,
	ROT_5_DIG2_Pin);
	gpios[eInputs::ROT_5_DIG4] = HAL_GPIO_ReadPin(ROT_5_DIG4_GPIO_Port,
	ROT_5_DIG4_Pin);
	gpios[eInputs::ROT_5_DIG8] = HAL_GPIO_ReadPin(ROT_5_DIG8_GPIO_Port,
	ROT_5_DIG8_Pin);

	//Encode Thum R
	gpios[eInputs::ROT_6_DIG1] = HAL_GPIO_ReadPin(ROT_6_DIG1_GPIO_Port,
	ROT_6_DIG1_Pin);
	gpios[eInputs::ROT_6_DIG2] = HAL_GPIO_ReadPin(ROT_6_DIG2_GPIO_Port,
	ROT_6_DIG2_Pin);
	gpios[eInputs::ROT_6_DIG4] = HAL_GPIO_ReadPin(ROT_6_DIG4_GPIO_Port,
	ROT_6_DIG4_Pin);
	gpios[eInputs::ROT_6_DIG8] = HAL_GPIO_ReadPin(ROT_6_DIG8_GPIO_Port,
	ROT_6_DIG8_Pin);
	//MPS left
	gpios[eInputs::JOY1_PUSH] = HAL_GPIO_ReadPin(JOY1_PUSH_GPIO_Port,
	JOY1_PUSH_Pin);
	gpios[eInputs::JOY1_UP] = HAL_GPIO_ReadPin(JOY1_A_GPIO_Port, JOY1_A_Pin);
	gpios[eInputs::JOY1_LEFT] = HAL_GPIO_ReadPin(JOY1_B_GPIO_Port, JOY1_B_Pin);
	gpios[eInputs::JOY1_DOWN] = HAL_GPIO_ReadPin(JOY1_C_GPIO_Port, JOY1_C_Pin);
	gpios[eInputs::JOY1_RIGHT] = HAL_GPIO_ReadPin(JOY1_D_GPIO_Port, JOY1_D_Pin);

	//MPS right
	gpios[eInputs::JOY2_PUSH] = HAL_GPIO_ReadPin(JOY_PUSH_GPIO_Port,
	JOY_PUSH_Pin);
	gpios[eInputs::JOY2_UP] = HAL_GPIO_ReadPin(JOY2_A_GPIO_Port, JOY2_A_Pin);
	gpios[eInputs::JOY2_LEFT] = HAL_GPIO_ReadPin(JOY2_B_GPIO_Port, JOY2_B_Pin);
	gpios[eInputs::JOY2_DOWN] = HAL_GPIO_ReadPin(JOY2_C_GPIO_Port, JOY2_C_Pin);
	gpios[eInputs::JOY2_RIGHT] = HAL_GPIO_ReadPin(JOY2_D_GPIO_Port, JOY2_D_Pin);

	//shifter
	gpios[eInputs::SHIFTER_L1] = HAL_GPIO_ReadPin(SHIFTER_L1_GPIO_Port,
	SHIFTER_L1_Pin);
	gpios[eInputs::SHIFTER_L2] = HAL_GPIO_ReadPin(SHIFTER_L2_GPIO_Port,
	SHIFTER_L2_Pin);
	gpios[eInputs::SHIFTER_R1] = HAL_GPIO_ReadPin(SHIFTER_R1_GPIO_Port,
	SHIFTER_R1_Pin);
	gpios[eInputs::SHIFTER_R2] = HAL_GPIO_ReadPin(SHIFTER_R2_GPIO_Port,
	SHIFTER_R2_Pin);

}

void AssembleButtonBits(CFanatecHandler *fanatecHandler) {
	uint8_t buttonByte0 = 0x00;

	uint8_t buttonByte1 = (gpios[eInputs::SHIFTER_L2] << 3)/*shift l*/
	| (gpios[eInputs::SHIFTER_R1] << 0)/*shift r*/
	| (gpios[eInputs::BTN1] << 1)/*lsb*/

	| (gpios[eInputs::BTN3] << 4)/*lt*/
	| (gpios[eInputs::BTN2] << 5)/*lb*/
	| (gpios[eInputs::BTN6] << 6)/*2 square*/
	| (gpios[eInputs::BTN4] << 7)/*y*/;

	uint8_t buttonByte2 = (gpios[eInputs::BTN5] << 3);/*x*/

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
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
void TASK_GPIOHandler(void *argument);
void TASK_BoardIntercom(void *argument);
void TASK_FanatecComHandler(void *argument);
void TASK_CanRXHandler(void *argument);
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
	MX_FDCAN1_Init();
	MX_SPI1_Init();
	MX_SPI4_Init();
	/* USER CODE BEGIN 2 */
	fanatecComHandlerHandle = osThreadNew(TASK_FanatecComHandler, NULL,
			&fanatecComHandlerTask_attributes);

	interboardComHandlerHandle = osThreadNew(TASK_BoardIntercom, NULL,
			&interboardComHandlerTask_attributes);

	gpioHandlerHandle = osThreadNew(TASK_GPIOHandler, NULL,
			&gpioHandlerTask_attributes);

	canrxHandlerHandle = osThreadNew(TASK_CanRXHandler, NULL,
			&canrxHandlerTask_attributes);
	/* USER CODE END 2 */

	/* Init scheduler */
	osKernelInitialize();

	/* Start scheduler */
	osKernelStart();

	/* We should never get here as control is now taken by the scheduler */

	/* Infinite loop */
	/* USER CODE BEGIN WHILE */
	while (1) {
		/* USER CODE END WHILE */

		/* USER CODE BEGIN 3 */
	}
	/* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
  RCC_OscInitStruct.PLL.PLLN = 20;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
CCANSTM32G4 *_can1Controller;
static uint8_t ledsToShow = 0;
CColor *rotaryColors[7];
bool isCanInitialized = false;

void TASK_CanRXHandler(void *argument) {

	SCANMessage rcvMsg;

	while (1) {
		if (isCanInitialized) {
			if (_can1Controller->TryGetMessage(&rcvMsg)
					== eCanError::NO_ERROR) {
				if (rcvMsg.id == 0x201) {
					ledsToShow = rcvMsg.data[7];

					for (int i = 0; i < 7; i++) {
						switch (rcvMsg.data[i]) {
						case eSwitchRotaryColor::OFF:
							rotaryColors[i]->_r = 0;
							rotaryColors[i]->_g = 0;
							rotaryColors[i]->_b = 0;
							break;
						case eSwitchRotaryColor::RED:
							rotaryColors[i]->_r = 128;
							rotaryColors[i]->_g = 0;
							rotaryColors[i]->_b = 0;
							break;
						case eSwitchRotaryColor::GREEN:
							rotaryColors[i]->_r = 0;
							rotaryColors[i]->_g = 128;
							rotaryColors[i]->_b = 0;
							break;
						case eSwitchRotaryColor::ORANGE:
							rotaryColors[i]->_r = 128;
							rotaryColors[i]->_g = 82;
							rotaryColors[i]->_b = 0;
							break;
						case eSwitchRotaryColor::YELLOW:
							rotaryColors[i]->_r = 128;
							rotaryColors[i]->_g = 128;
							rotaryColors[i]->_b = 0;
							break;
						case eSwitchRotaryColor::PINK:
							rotaryColors[i]->_r = 128;
							rotaryColors[i]->_g = 10;
							rotaryColors[i]->_b = 73;
							break;
						case eSwitchRotaryColor::MAGENTA:
							rotaryColors[i]->_r = 128;
							rotaryColors[i]->_g = 0;
							rotaryColors[i]->_b = 128;
							break;
						case eSwitchRotaryColor::BLUE:
							rotaryColors[i]->_r = 0;
							rotaryColors[i]->_g = 0;
							rotaryColors[i]->_b = 128;
							break;
						case eSwitchRotaryColor::WHITE:
							rotaryColors[i]->_r = 128;
							rotaryColors[i]->_g = 128;
							rotaryColors[i]->_b = 128;
							break;
						}
					}
				}
			}
		}
		osDelay(30);
	}
}

void TASK_GPIOHandler(void *argument) {

	CWS2812BLEDStrip *strip = new CWS2812BLEDStrip(&hspi4, eColorType::RGB,
			52, false);
	strip->SetAllLeds(0,0,0);
	strip->Show();

	osDelay(3000);



	strip->SetBrightness(255);

	for (int i = 0; i < 32; i++) {
		strip->SetAllLeds(i, i, i);
		strip->Show();
		osDelay(30);
	}

	strip->SetAllLeds(32, 32, 32);
	strip->Show();

	for (int i = 0; i < 7; i++) {
		rotaryColors[i] = new CColor(0, 0, 0);
	}
	osDelay(333);
	HAL_GPIO_WritePin(BTN_LED_1_GPIO_Port, BTN_LED_1_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN_LED6_GPIO_Port, BTN_LED6_Pin, GPIO_PIN_SET);
	osDelay(333);
	HAL_GPIO_WritePin(BTN_LED2_GPIO_Port, BTN_LED2_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN_LED5_GPIO_Port, BTN_LED5_Pin, GPIO_PIN_SET);

	osDelay(333);
	HAL_GPIO_WritePin(BTN_LED4_GPIO_Port, BTN_LED4_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(BTN_LED3_GPIO_Port, BTN_LED3_Pin, GPIO_PIN_SET);
	osDelay(333);
	while (1) {

		ReadGPIOs();

		for (int i = 0; i < 9; i++) {
			if (ledsToShow > i) {
				strip->SetLed(i, 16, 0, 0);
			} else {
				strip->SetLed(i, 0, 0, 0);
			}
		}

		for (int i = 0; i < 7; i++) {
			for (int j = 0; j < 6; j++) {
				strip->SetLed(9 + (i * 6) + j, rotaryColors[i]->_r,
						rotaryColors[i]->_g, rotaryColors[i]->_b);
			}
		}
		strip->Show();

		osDelay(30);
	}
}

void TASK_BoardIntercom(void *argument) {

	_can1Controller = new CCANSTM32G4(&hfdcan1);
	isCanInitialized = true;
	SCANMessage btnMsg;
	btnMsg.brs = false;
	btnMsg.isFD = false;
	btnMsg.id = 0x101;
	btnMsg.dlc = 8;
	btnMsg.extendedID = false;

	while (1) {

		btnMsg.data[0] = gpios[0] << 0 | gpios[1] << 1 | gpios[2] << 2
				| gpios[3] << 3 | gpios[4] << 4 | gpios[5] << 5 | gpios[6] << 6
				| gpios[7] << 7;
		btnMsg.data[1] = gpios[8] << 0 | gpios[9] << 1 | gpios[10] << 2
				| gpios[11] << 3 | gpios[12] << 4 | gpios[13] << 5
				| gpios[14] << 6 | gpios[15] << 7;
		btnMsg.data[2] = gpios[16] << 0 | gpios[17] << 1 | gpios[18] << 2
				| gpios[19] << 3 | gpios[20] << 4 | gpios[21] << 5
				| gpios[22] << 6 | gpios[23] << 7;
		btnMsg.data[3] = gpios[24] << 0 | gpios[25] << 1 | gpios[26] << 2
				| gpios[27] << 3 | gpios[28] << 4 | gpios[29] << 5
				| gpios[30] << 6 | gpios[31] << 7;
		btnMsg.data[4] = gpios[32] << 0 | gpios[33] << 1 | gpios[34] << 2
				| gpios[35] << 3 | gpios[36] << 4 | gpios[37] << 5
				| gpios[38] << 6 | gpios[39] << 7;
		btnMsg.data[5] = gpios[40] << 0 | gpios[41] << 1 | gpios[42] << 2
				| gpios[43] << 3 | gpios[44] << 4 | gpios[45] << 5
				| gpios[46] << 6 | gpios[47] << 7;
		_can1Controller->SendMessage(&btnMsg);

		osDelay(25);
	}
}

void TASK_FanatecComHandler(void *argument) {

	CFanatecHandler *fanatecHandler = new CFanatecHandler(0xa5, 0x06);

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

void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
	cntTxSucc++;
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
