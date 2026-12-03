/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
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
#include "spi.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <Lib/Wheel/CWheelSystem.hpp>
#include <Lib/System/CSystemInformation.hpp>
#include <Lib/System/CWatchdog.hpp>
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>
#include <Lib/Peripheral/Light/CVirtualLedStrip.hpp>
#include <Lib/Peripheral/Light/CWS2812BLEDStrip.hpp>
#include "Lib/Peripheral/Light/CRainbowAnimation.hpp"
#include "Lib/Peripheral/Light/CSolidAnimation.hpp"
#include "Lib/Peripheral/Light/CFadeAnimation.hpp"
#include "Lib/Peripheral/Light/CColorWipeAnimation.hpp"
#include <Lib/Bussystems/CAN/CCANSTM32G4.hpp>
#include <Lib/Protocols/CFanatecHandler.hpp>
#include <Lib/Peripheral/IO/NewEncoder.h>
#include <Lib/Peripheral/IO/CAnalogInput.hpp>
#include <Lib/Peripheral/IO/CAnalogButtons.hpp>
#include "SideLeds.hpp"
#include "ClutchCal.hpp"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
void TASK_GPIOHandler(void *argument);
void TASK_CANHandler(void *argument);
void TASK_LOGICHandler(void *argument);
void TASK_FanatecComHandler(void *argument);
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
// Firmware version of the STM32 app (UDS DID 0x0002, heartbeat), increment on every release
#define APP_VERSION_MAJOR 1
#define APP_VERSION_MINOR 5
#define APP_VERSION_BUGFIX 0

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
namespace eMultiSwitch {
enum eMultiSwitch {
	DRIVE_SEETINGS = 0,  //TC ABS
	ENGINE_SETTINGS = 1,			//BBAL MAP
	VIEW_SETTINGS = 2,		//Dashboard Racelogic
	EXT_SETTINGS = 3, //WIPER Lights
	TBD1 = 4,          //FUN1 FUN2
	// display wheels (wheel ESP 1.6.0, display 1.7.0): FUN3/FUN4 dropped, everything moved up by one
	PAGE = 5,          //page and bite point (wheel ESP)
	CLUTCH_SETUP = 6,  //clutch setup page on the display
	SETTINGS = 7,      //settings page on the display
};
}

namespace eButton {
enum eButton {
	BTN_1,
	BTN_2,
	BTN_3,
	BTN_4,
	BTN_5,
	BTN_6,
	BTN_7,
	BTN_8,
	BTN_9,
	BTN_10,
	JOY_LEFT_A,
	JOY_LEFT_B,
	JOY_LEFT_C,
	JOY_LEFT_D,
	JOY_LEFT_PUSH,
	JOY_LEFT_ENC_A,
	JOY_LEFT_ENC_B,
	JOY_RIGHT_A,
	JOY_RIGHT_B,
	JOY_RIGHT_C,
	JOY_RIGHT_D,
	JOY_RIGHT_PUSH,
	JOY_RIGHT_ENC_A,
	JOY_RIGHT_ENC_B,
	SHIFTER_L_1,
	SHIFTER_L_2,
	SHIFTER_R_1,
	SHIFTER_R_2,
	AUX_L,
	AUX_R,
	ENC_LEFT_PUSH,
	ENC_MID_PUSH,
	ENC_RIGHT_PUSH

};
}

bool secondaryRightShiftActive = false;
bool secondaryLeftShiftActive = false;

bool gpios[33] = { false };
uint32_t adcValues[4] = { 0 };
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

CAnalogInput *_analogInputs[2] = { new CAnalogInput(true, 30, 20, 40, 2100,
		2900), new CAnalogInput(true, 20, 15, 35, 2100, 2900) };

CAnalogButtons *_analogButtons[2] = { new CAnalogButtons(30, 20,10),
		new CAnalogButtons(30, 20,10) };

int _isEspNowConnected = 0;
int _isBTConnected = 0;
int _tcLevel = 0;
int _absLevel = 0;
int _tcActive = 0;
int _absActive = 0;
int _limiter = 0;
int _isInPitLane = 0;
int _engineMap = 0;
int _f_black = 0;
int _f_blue = 0;
int _f_checkered = 0;
int _f_green = 0;
int _f_white = 0;
int _f_yellow = 0;
int _rpm = 0;

// Make variables readable via UDS (UDS tool: read DIDs / DID directory), one line per variable.
// UDS_EXPOSE_RW(...) = also writable (after SecurityAccess). Project DIDs from 0x1100.
UDS_EXPOSE(0x1100, _isEspNowConnected);
UDS_EXPOSE(0x1101, _tcLevel);
UDS_EXPOSE(0x1102, _absLevel);
UDS_EXPOSE(0x1103, _engineMap);
UDS_EXPOSE(0x1104, _rpm);

eMultiSwitch::eMultiSwitch _mainState = eMultiSwitch::DRIVE_SEETINGS;

NewEncoder encoderLeft(ENC_LEFT_A_GPIO_Port,
ENC_LEFT_A_Pin, ENC_LEFT_B_GPIO_Port, ENC_LEFT_B_Pin, 0, 255, 127,
		eEncoderType::HALF_PULSE, true);

NewEncoder encoderRight(ENC_RIGHT_A_GPIO_Port,
ENC_RIGHT_A_Pin, ENC_RIGHT_B_GPIO_Port, ENC_RIGHT_B_Pin, 0, 255, 127,
		eEncoderType::HALF_PULSE, true);

NewEncoder encoderMid(ENC_MID_A_GPIO_Port,
ENC_MID_A_Pin, ENC_MID_B_GPIO_Port, ENC_MID_B_Pin, 0, 7, 0,
		eEncoderType::HALF_PULSE, true);

NewEncoder encoderLeftSide(ENC_LEFT_SITE_A_GPIO_Port,
ENC_LEFT_SITE_A_Pin, ENC_LEFT_SITE_B_GPIO_Port, ENC_LEFT_SITE_B_Pin, 0, 255,
		127, eEncoderType::SINGLE_SIDE_PULSE, false);

NewEncoder encoderLeftTop(ENC_LEFT_THUMB_A_GPIO_Port,
ENC_LEFT_THUMB_A_Pin, ENC_LEFT_THUMB_B_GPIO_Port, ENC_LEFT_THUMB_B_Pin, 0, 255,
		127, eEncoderType::SINGLE_SIDE_PULSE, false);

NewEncoder encoderRightSide(ENC_RIGHT_SITE_A_GPIO_Port,
ENC_RIGHT_SITE_A_Pin, ENC_RIGHT_SITE_B_GPIO_Port, ENC_RIGHT_SITE_B_Pin, 0, 255,
		127, eEncoderType::SINGLE_SIDE_PULSE, true);

NewEncoder encoderRightTop(ENC_RIGHT_THUMB_A_GPIO_Port,
ENC_RIGHT_THUMB_A_Pin, ENC_RIGHT_THUMB_B_GPIO_Port, ENC_RIGHT_THUMB_B_Pin, 0,
		255, 127, eEncoderType::SINGLE_SIDE_PULSE, true);

NewEncoder encoderJoyLeft(JOY_LEFT_ENC_A_GPIO_Port,
JOY_LEFT_ENC_A_Pin, JOY_LEFT_ENC_B_GPIO_Port, JOY_LEFT_ENC_B_Pin, 0, 255, 127,
		eEncoderType::HALF_PULSE, false);

NewEncoder encoderJoyRight(JOY_RIGHT_ENC_A_GPIO_Port,
JOY_RIGHT_ENC_A_Pin, JOY_RIGHT_ENC_B_GPIO_Port, JOY_RIGHT_ENC_B_Pin, 0, 255,
		127, eEncoderType::HALF_PULSE, false);

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void OnCanStatus(const SCANMessage &rcvMsg, void*);
long map(long x, long in_min, long in_max, long out_min, long out_max) {
	const long run = in_max - in_min;
	if (run == 0) {

		return -1; // AVR returns -1, SAM returns 0
	}
	const long rise = out_max - out_min;
	const long delta = x - in_min;
	return (delta * rise) / run + out_min;
}
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
osThreadId_t gpioHandlerHandle;
const osThreadAttr_t gpioHandlerTask_attributes = { .name = "gpio", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 4, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

osThreadId_t canHandlerHandle;
const osThreadAttr_t canHandlerTask_attributes = { .name = "can", .attr_bits =
osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL, .stack_size =
		256 * 4, .priority = (osPriority_t) osPriorityNormal, .tz_module = 0,
		.reserved = 0 };

osThreadId_t logicHandlerHandle;
const osThreadAttr_t logicHandlerTask_attributes = { .name = "logic",
		.attr_bits =
		osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL,
		.stack_size = 256 * 4, .priority = (osPriority_t) osPriorityNormal,
		.tz_module = 0, .reserved = 0 };

osThreadId_t fanatecComHandlerHandle;
const osThreadAttr_t fanatecComHandlerTask_attributes = { .name = "fanateccom",
		.attr_bits =
		osThreadDetached, .cb_mem = NULL, .cb_size = 0, .stack_mem = NULL,
		.stack_size = 256 * 4, .priority = (osPriority_t) osPriorityNormal,
		.tz_module = 0, .reserved = 0 };
/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void) {

	/* USER CODE BEGIN 1 */
	// The app sits behind the UDS bootloader (0x08008000): activate its own vector table
	CWheelSystem::Instance().EarlyInit();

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
	MX_SPI2_Init();
	MX_ADC3_Init();
	/* USER CODE BEGIN 2 */
	// System part from the FlexHub library: CAN 1, UDS, heartbeat, error memory, watchdog
	// (STM32_Library/Lib/Wheel/CWheelSystem.hpp). Register own CAN IDs beforehand.
	CWheelSystem &wheel = CWheelSystem::Instance();
	wheel.CanRx().On(0x201, OnCanStatus, nullptr);
	wheel.CanRx().On(0x19B, ClutchCalOnCmd, nullptr);   // clutch calibration from the display page
	SWheelConfig wheelCfg;
	wheelCfg.hfdcan = &hfdcan1;
	wheelCfg.standbyPort = FCAN1_S_GPIO_Port;
	wheelCfg.standbyPin = FCAN1_S_Pin;
	// own variant (STM32_Library 1.1.3), up to 1.1.0 wrongly ADVANCED_GT3 -> web flasher could not tell
	// it apart from the AdvancedDisplayWheel without clutch
	wheelCfg.variant = eWheelVariant::ADVANCED_DISPLAY_CLUTCH;
	wheelCfg.versionMajor = APP_VERSION_MAJOR;
	wheelCfg.versionMinor = APP_VERSION_MINOR;
	wheelCfg.versionBugfix = APP_VERSION_BUGFIX;
	wheel.Init(wheelCfg);
	SideLedsInit();   // Colours of the side encoders/buttons from flash (UDS 0x1110..0x111F)
	ClutchCalInit();  // clutch lever end points from flash (display page CLUTCH)
	HAL_GPIO_WritePin(STATUS_LED_GPIO_Port, STATUS_LED_Pin, GPIO_PIN_SET);

	HAL_ADCEx_Calibration_Start(&hadc3, ADC_SINGLE_ENDED);
	HAL_ADC_Start_DMA(&hadc3, (uint32_t*) adcValues, 4);

	/* USER CODE END 2 */

	/* Init scheduler */
	osKernelInitialize();

	/* Call init function for freertos objects (in cmsis_os2.c) */
	gpioHandlerHandle = osThreadNew(TASK_GPIOHandler, NULL,
			&gpioHandlerTask_attributes);

	canHandlerHandle = osThreadNew(TASK_CANHandler, NULL,
			&canHandlerTask_attributes);
//
	fanatecComHandlerHandle = osThreadNew(TASK_FanatecComHandler, NULL,
			&fanatecComHandlerTask_attributes);
//
	logicHandlerHandle = osThreadNew(TASK_LOGICHandler, NULL,
			&logicHandlerTask_attributes);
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
void SystemClock_Config(void) {
	RCC_OscInitTypeDef RCC_OscInitStruct = { 0 };
	RCC_ClkInitTypeDef RCC_ClkInitStruct = { 0 };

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

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK) {
		Error_Handler();
	}
}
//void SystemClock_Config(void) {
//	RCC_OscInitTypeDef RCC_OscInitStruct = { 0 };
//	RCC_ClkInitTypeDef RCC_ClkInitStruct = { 0 };
//
//	/** Configure the main internal regulator output voltage
//	 */
//	HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);
//
//	/** Initializes the RCC Oscillators according to the specified parameters
//	 * in the RCC_OscInitTypeDef structure.
//	 */
//	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
//	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
//	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
//	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
//	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
//	RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
//	RCC_OscInitStruct.PLL.PLLN = 20;
//	RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
//	RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
//	RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
//	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
//		Error_Handler();
//	}
//
//	/** Initializes the CPU, AHB and APB buses clocks
//	 */
//	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
//			| RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
//	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
//	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
//	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
//	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
//
//	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK) {
//		Error_Handler();
//	}
//}

/* USER CODE BEGIN 4 */

int intPin = 0;
int val = 0;
int val2 = 0;
int valMid = 0;
int valLeft = 0;
int valRight = 0;
int valLeftSide = 0;
int valRightSide = 0;
int valLeftTop = 0;
int valRightTop = 0;
int valJoyLeft = 0;
int valJoyRight = 0;

int interruptCnt = 0;

int cntSucc = 0;
int cntErr = 0;
int cntTxSucc = 0;
int cntSuccSpi2 = 0;

enum {
	TRANSFER_WAIT, TRANSFER_COMPLETE, TRANSFER_ERROR
};
__IO uint32_t wTransferState = TRANSFER_WAIT;

extern "C" {
/* USER CODE BEGIN 4 */

void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi) {
	/* Turn LED3 on: Transfer in transmission/reception process is complete */
	//BSP_LED_On(LED3);
	if (hspi->Instance == SPI1) {
		wTransferState = TRANSFER_COMPLETE;
		cntSucc++;
	}
	if (hspi->Instance == SPI2) {
		wTransferState = TRANSFER_COMPLETE;
		cntSuccSpi2++;
	}
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi) {
	wTransferState = TRANSFER_ERROR;
	cntErr++;
}

void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi) {
	if (hspi->Instance == SPI2) {
		cntTxSucc++;
	}
}
}

uint32_t leftTick = 0;
uint32_t rightTick = 0;

extern "C" void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
	__disable_irq();

	intPin = GPIO_Pin;

//### enc left side
	if (GPIO_Pin == GPIO_PIN_14) {
		encoderLeftSide.aPinChange();
	}
	if (GPIO_Pin == GPIO_PIN_15) {
		encoderLeftSide.bPinChange();
	}
	valLeftSide = encoderLeftSide.getValue();

	//### enc left top
	if (GPIO_Pin == GPIO_PIN_1) {
		encoderLeftTop.aPinChange();
	}
	if (GPIO_Pin == GPIO_PIN_2) {
		encoderLeftTop.bPinChange();
	}
	valLeftTop = encoderLeftTop.getValue();

	//### enc right side
	if (GPIO_Pin == GPIO_PIN_13) {
		encoderRightSide.aPinChange();
	}
	if (GPIO_Pin == GPIO_PIN_12) {
		encoderRightSide.bPinChange();
	}
	valRightSide = encoderRightSide.getValue();

	//### enc right top
	if (GPIO_Pin == GPIO_PIN_9) {
		encoderRightTop.aPinChange();
	}
	if (GPIO_Pin == GPIO_PIN_8) {
		encoderRightTop.bPinChange();
	}
	valRightTop = encoderRightTop.getValue();

//### enc mid
	if (GPIO_Pin == GPIO_PIN_7) {
		encoderMid.aPinChange();
	}
	if (GPIO_Pin == GPIO_PIN_6) {
		encoderMid.bPinChange();
	}
	valMid = encoderMid.getValue();

	//### enc left
	if (GPIO_Pin == GPIO_PIN_4) {
		encoderLeft.aPinChange();
	}
	if (GPIO_Pin == GPIO_PIN_3) {
		encoderLeft.bPinChange();
	}
	valLeft = encoderLeft.getValue();

	//### enc right
	if (GPIO_Pin == GPIO_PIN_11) {
		encoderRight.aPinChange();
	}
	if (GPIO_Pin == GPIO_PIN_10) {
		encoderRight.bPinChange();
	}
	valRight = encoderRight.getValue();

	__enable_irq();
}

void TASK_GPIOHandler(void *argument) {

	unsigned long timePitLimWarningSwitched = 0;
	bool isPitLimWarningActive = false;
	bool wasLimiterActiveBefore = false;
	unsigned long lastTimeLimiterWasACtive = 0;
	encoderLeft.aPinChange();
	encoderMid.aPinChange();
	encoderRight.aPinChange();

	CWS2812BLEDStrip *strip = new CWS2812BLEDStrip(&hspi2, eColorType::RGB, 74,
			false);

	CVirtualLedStrip *d5LEDS = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 0, 19);
	CVirtualLedStrip *shiftlights = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 0, 13);
	CVirtualLedStrip *flagLights = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 13, 6);
	CVirtualLedStrip *leftThumbEncoder = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 19, 3);
	CVirtualLedStrip *leftButtonsTop = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 22, 3);
	CVirtualLedStrip *leftSideEncoder = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 25, 3);
	CVirtualLedStrip *leftButtonsBot = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 28, 2);

	CVirtualLedStrip *leftTitle = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 30, 3);
	CVirtualLedStrip *leftEncoder = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 33, 8);

	CVirtualLedStrip *middleTitle = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 41, 3);
	CVirtualLedStrip *midEnc = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 44, 8);

	CVirtualLedStrip *midEnc0seg = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 44, 1);
	CVirtualLedStrip *midEnc1seg = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 45, 1);
	CVirtualLedStrip *midEnc2seg = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 46, 1);
	CVirtualLedStrip *midEnc3seg = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 47, 1);
	CVirtualLedStrip *midEnc4seg = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 48, 1);
	CVirtualLedStrip *midEnc5seg = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 49, 1);
	CVirtualLedStrip *midEnc6seg = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 50, 1);
	CVirtualLedStrip *midEnc7seg = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 51, 1);

	CVirtualLedStrip *rightTitle = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 52, 3);
	CVirtualLedStrip *rightEncoder = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 55, 8);

	CVirtualLedStrip *rightButtonsBot = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 63, 2);

	CVirtualLedStrip *rightSideEncoder = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 65, 3);

	CVirtualLedStrip *rightButtonsTop = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 68, 3);
	CVirtualLedStrip *rightThumbEncoder = new CVirtualLedStrip(strip,
			eAdressingMode::BY_LED_COUNT, 71, 3);

	// side encoders and buttons: colours settable via UDS (SideLeds.hpp)
	const SSideLedStrips sideLeds = { leftThumbEncoder, leftSideEncoder, rightThumbEncoder,
			rightSideEncoder, leftButtonsTop, leftButtonsBot, rightButtonsTop, rightButtonsBot };

	CRainbowAnimation *d5LEDSRainbow = new CRainbowAnimation(d5LEDS, false, 1);
	CRainbowAnimation *leftEncoderRainbow = new CRainbowAnimation(leftEncoder,
			false, 1);
	CRainbowAnimation *rightEncoderRainbow = new CRainbowAnimation(rightEncoder,
			false, 1);

	leftEncoderRainbow->Reset();
	rightEncoderRainbow->Reset();
	d5LEDSRainbow->Reset();

	strip->SetBrightness(128);
	strip->SetAllLeds(0, 0, 0);
	strip->Show();

	for (int i = 0; i < 3; i++) {
		leftButtonsTop->SetLed(i, 0, 0, 255);
		rightButtonsTop->SetLed(4 - i, 0, 0, 255);
		strip->Show();
		osDelay(100);
	}

	leftButtonsTop->SetAllLeds(0, 0, 0);
	rightButtonsTop->SetAllLeds(0, 0, 0);
	leftButtonsBot->SetAllLeds(0, 0, 0);
	rightButtonsBot->SetAllLeds(0, 0, 0);
	strip->Show();
	osDelay(1000);

	//flash red
	leftButtonsTop->SetAllLeds(255, 0, 0);
	rightButtonsTop->SetAllLeds(255, 0, 0);
	leftButtonsBot->SetAllLeds(255, 0, 0);
	rightButtonsBot->SetAllLeds(255, 0, 0);
	strip->Show();
	osDelay(100);
	leftButtonsTop->SetAllLeds(0, 0, 0);
	rightButtonsTop->SetAllLeds(0, 0, 0);
	leftButtonsBot->SetAllLeds(0, 0, 0);
	rightButtonsBot->SetAllLeds(0, 0, 0);
	strip->Show();
	osDelay(50);
	leftButtonsTop->SetAllLeds(255, 0, 0);
	rightButtonsTop->SetAllLeds(255, 0, 0);
	leftButtonsBot->SetAllLeds(255, 0, 0);
	rightButtonsBot->SetAllLeds(255, 0, 0);
	strip->Show();
	osDelay(100);
	leftButtonsTop->SetAllLeds(0, 0, 0);
	rightButtonsTop->SetAllLeds(0, 0, 0);
	leftButtonsBot->SetAllLeds(0, 0, 0);
	rightButtonsBot->SetAllLeds(0, 0, 0);
	strip->Show();
	osDelay(200);

	//flash green
	leftButtonsTop->SetAllLeds(0, 255, 0);
	rightButtonsTop->SetAllLeds(0, 255, 0);
	leftButtonsBot->SetAllLeds(0, 255, 0);
	rightButtonsBot->SetAllLeds(0, 255, 0);
	strip->Show();
	osDelay(100);
	leftButtonsTop->SetAllLeds(0, 0, 0);
	rightButtonsTop->SetAllLeds(0, 0, 0);
	leftButtonsBot->SetAllLeds(0, 0, 0);
	rightButtonsBot->SetAllLeds(0, 0, 0);
	strip->Show();
	osDelay(50);
	leftButtonsTop->SetAllLeds(0, 255, 0);
	rightButtonsTop->SetAllLeds(0, 255, 0);
	leftButtonsBot->SetAllLeds(0, 255, 0);
	rightButtonsBot->SetAllLeds(0, 255, 0);
	strip->Show();
	osDelay(100);
	leftButtonsTop->SetAllLeds(0, 0, 0);
	rightButtonsTop->SetAllLeds(0, 0, 0);
	leftButtonsBot->SetAllLeds(0, 0, 0);
	rightButtonsBot->SetAllLeds(0, 0, 0);
	strip->Show();
	osDelay(200);

	//flash blue
	leftButtonsTop->SetAllLeds(0, 0, 255);
	rightButtonsTop->SetAllLeds(0, 0, 255);
	leftButtonsBot->SetAllLeds(0, 0, 255);
	rightButtonsBot->SetAllLeds(0, 0, 255);
	strip->Show();
	osDelay(100);
	leftButtonsTop->SetAllLeds(0, 0, 0);
	rightButtonsTop->SetAllLeds(0, 0, 0);
	leftButtonsBot->SetAllLeds(0, 0, 0);
	rightButtonsBot->SetAllLeds(0, 0, 0);
	strip->Show();
	osDelay(50);
	leftButtonsTop->SetAllLeds(0, 0, 255);
	rightButtonsTop->SetAllLeds(0, 0, 255);
	leftButtonsBot->SetAllLeds(0, 0, 255);
	rightButtonsBot->SetAllLeds(0, 0, 255);
	strip->Show();
	osDelay(100);
	leftButtonsTop->SetAllLeds(0, 0, 0);
	rightButtonsTop->SetAllLeds(0, 0, 0);
	leftButtonsBot->SetAllLeds(0, 0, 0);
	rightButtonsBot->SetAllLeds(0, 0, 0);
	strip->Show();

	osDelay(1000);

	for (int i = 0; i < (3000 / 2); i++) {
		leftEncoderRainbow->Loop();
		rightEncoderRainbow->Loop();
		d5LEDSRainbow->Loop();

		strip->Show();
		osDelay(2);
	}

	for (int i = 0; i < 256; i++) {
		strip->SetBrightness(255 - i);
		strip->Show();
		osDelay(5);
	}

	osDelay(1000);

	strip->SetBrightness(0);
	strip->Show();

	d5LEDS->SetAllLeds(0, 0, 0);

	SideLedsApply(sideLeds);

	for (int i = 0; i < 128; i++) {
		strip->SetBrightness(i);
		strip->Show();
		osDelay(5);
	}
	strip->SetBrightness(255);
	SideLedsApply(sideLeds);
	leftTitle->SetAllLeds(32, 32, 32);
	middleTitle->SetAllLeds(32, 32, 32);
	rightTitle->SetAllLeds(32, 32, 32);
	strip->Show();
	while (1) {
		// Base colours of the side LEDs (changeable via UDS); special indicators overwrite them afterwards
		SideLedsApply(sideLeds);

		_mainState = (eMultiSwitch::eMultiSwitch) encoderMid.getValue();

		if (_isBTConnected) {
			midEnc->SetAllLeds(42, 0, 42);

			switch (encoderMid.getValue()) {
			case 0:
				midEnc0seg->SetAllLeds(0, 0, 42);
				break;
			case 1:
				midEnc7seg->SetAllLeds(0, 0, 42);
				break;
			case 2:
				midEnc6seg->SetAllLeds(0, 0, 42);
				break;
			case 3:
				midEnc5seg->SetAllLeds(0, 0, 42);
				break;
			case 4:
				midEnc4seg->SetAllLeds(0, 0, 42);
				break;
			case 5:
				midEnc3seg->SetAllLeds(0, 0, 42);
				break;
			case 6:
				midEnc2seg->SetAllLeds(0, 0, 42);
				break;
			case 7:
				midEnc1seg->SetAllLeds(0, 0, 42);
				break;
			default:
				midEnc->SetAllLeds(42, 0, 42);
				break;
			}

			if (_isEspNowConnected) {
				if (_limiter && _isInPitLane) {
					rightButtonsTop->SetLed(0, 0, 0, 0);
				} else if (!_limiter && _isInPitLane) {

					if ((osKernelGetTickCount() - lastTimeLimiterWasACtive)
							>= 1000) {
						wasLimiterActiveBefore = false;
					}

					if (wasLimiterActiveBefore) {
						rightButtonsTop->SetLed(0, 0, 85, 0);
					} else {
						if ((osKernelGetTickCount() - timePitLimWarningSwitched)
								> 250) {
							isPitLimWarningActive = !isPitLimWarningActive;
						}

						if (isPitLimWarningActive) {
							rightButtonsTop->SetLed(0, 85, 85, 0);
						} else {
							rightButtonsTop->SetLed(0, 0, 0, 0);
						}
					}

				} else if (_limiter && !_isInPitLane) {
					rightButtonsTop->SetLed(0, 0, 0, 0);
				} else {
					rightButtonsTop->SetLed(0, 0, 85, 0);
				}

				if (_limiter) {
					wasLimiterActiveBefore = true;
					lastTimeLimiterWasACtive = osKernelGetTickCount();
				}

				if (_limiter) {
					flagLights->SetLed(0, 0, 0, 32);
					flagLights->SetLed(1, 32, 0, 0);
					flagLights->SetLed(2, 0, 0, 32);
					flagLights->SetLed(3, 0, 0, 32);
					flagLights->SetLed(4, 32, 0, 0);
					flagLights->SetLed(5, 0, 0, 32);
				} else if (_f_yellow) {
					for (int i = 0; i < 6; i++) {
						flagLights->SetLed(i, 32, 32, 0);
					}
				} else if (_f_blue) {
					for (int i = 0; i < 6; i++) {
						flagLights->SetLed(i, 0, 0, 32);
					}
				} else if (_f_green) {
					for (int i = 0; i < 6; i++) {
						flagLights->SetLed(i, 32, 0, 0);
					}
				} else if (_f_white) {
					for (int i = 0; i < 6; i++) {
						flagLights->SetLed(i, 32, 32, 32);
					}
				} else if (_f_black) {
					for (int i = 0; i < 6; i++) {
						flagLights->SetLed(i, 32, 32, 32);
					}
				} else if (_f_checkered) {
					flagLights->SetLed(0, 32, 32, 32);
					flagLights->SetLed(1, 0, 0, 0);
					flagLights->SetLed(2, 32, 32, 32);
					flagLights->SetLed(3, 32, 32, 32);
					flagLights->SetLed(4, 0, 0, 0);
					flagLights->SetLed(5, 32, 32, 32);
				} else if (_tcActive) {
					flagLights->SetLed(0, 0, 0, 32);
					flagLights->SetLed(1, 0, 0, 0);
					flagLights->SetLed(2, 0, 0, 32);
					flagLights->SetLed(3, 0, 0, 32);
					flagLights->SetLed(4, 0, 0, 0);
					flagLights->SetLed(5, 0, 0, 32);
				} else if (_absActive) {
					flagLights->SetLed(0, 32, 0, 0);
					flagLights->SetLed(1, 0, 0, 0);
					flagLights->SetLed(2, 32, 0, 0);
					flagLights->SetLed(3, 32, 0, 0);
					flagLights->SetLed(4, 0, 0, 0);
					flagLights->SetLed(5, 32, 0, 0);
				} else {
					for (int i = 0; i < 6; i++) {
						flagLights->SetLed(i, 0, 0, 0);
					}
				}

				if (_rpm >= 70) {
					int _ledsToShow = map(_rpm, 70, 100, 0, 13);

					for (int i = 0; i < 13; i++) {
						if (i < _ledsToShow) {
							shiftlights->SetLed(i, 0, 0, 32);
						} else {
							shiftlights->SetLed(i, 0, 0, 0);
						}
					}
				} else {
					for (int i = 0; i < 13; i++) {
						shiftlights->SetLed(i, 0, 0, 0);
					}
				}
			} else {
				shiftlights->SetAllLeds(0, 0, 0);
				flagLights->SetAllLeds(0, 0, 0);
			}

			switch (_mainState) {
			case eMultiSwitch::DRIVE_SEETINGS:
				leftEncoder->SetAllLeds(0, 0, 11);
				rightEncoder->SetAllLeds(0, 11, 0);

				if (_isEspNowConnected) {
					for (int i = 0; i <= _tcLevel; i++) {
						if (i == 1) {
							leftEncoder->SetLed(i - 1, 0, 0, 85);
						} else if (i >= 2) {
							leftEncoder->SetLed(9 - i, 0, 0, 85);
						}
					}
					for (int i = 0; i <= _absLevel; i++) {
						if (i == 1) {
							rightEncoder->SetLed(i - 1, 0, 85, 0);
						} else if (i >= 2) {
							rightEncoder->SetLed(9 - i, 0, 85, 0);
						}
					}

				} else {
					leftEncoder->SetAllLeds(0, 0, 85);
					rightEncoder->SetAllLeds(0, 85, 0);
				}

				break;
			case eMultiSwitch::ENGINE_SETTINGS:
				leftEncoder->SetAllLeds(11, 0, 0);
				rightEncoder->SetAllLeds(0, 0, 0);

				if (_isEspNowConnected) {
					for (int i = 0; i <= _engineMap; i++) {
						if (i == 1) {
							leftEncoder->SetLed(i - 1, 85, 0, 0);
						} else if (i >= 2) {
							leftEncoder->SetLed(9 - i, 85, 0, 0);
						}
					}

				} else {
					leftEncoder->SetAllLeds(85, 0, 0);
				}

				rightEncoder->SetAllLeds(85, 85, 0);
				break;

			case eMultiSwitch::VIEW_SETTINGS:
				leftEncoder->SetAllLeds(0, 85, 85);
				rightEncoder->SetAllLeds(85, 42, 0);
				break;
			case eMultiSwitch::EXT_SETTINGS:
				leftEncoder->SetAllLeds(0, 51, 0);
				rightEncoder->SetAllLeds(51, 0, 25);
				break;

			case eMultiSwitch::TBD1:   // FUN1 / FUN2
				leftEncoder->SetAllLeds(85, 0, 85);
				rightEncoder->SetAllLeds(0, 0, 51);
				break;
			case eMultiSwitch::PAGE:   // page and bite point (since 1.6.0 of the display wheels: position 5)
				leftEncoder->SetAllLeds(32, 32, 32);
				rightEncoder->SetAllLeds(14, 20, 32);
				break;
			case eMultiSwitch::CLUTCH_SETUP:   // clutch setup page on the display: operated with the left encoder only
				leftEncoder->SetAllLeds(0, 51, 68);
				rightEncoder->SetAllLeds(0, 0, 0);
				break;
			case eMultiSwitch::SETTINGS:   // settings page on the display: left encoder only
				leftEncoder->SetAllLeds(51, 34, 0);
				rightEncoder->SetAllLeds(0, 0, 0);
				break;
			default:
				leftEncoder->SetAllLeds(0, 0, 0);
				rightEncoder->SetAllLeds(0, 0, 0);
				break;
			}

		} else {
			leftEncoder->SetAllLeds(0, 0, 0);
			midEnc->SetAllLeds(0, 0, 0);
			rightEncoder->SetAllLeds(0, 0, 0);
		}
		strip->Show();
		osDelay(50);
	}

}

bool isCanInitialized = false;

SCANMessage encoderStatusMsg;
SCANMessage analogInStatusMsg;

void BuildEncoderMessage() {

	encoderStatusMsg.data[0] = encoderLeftTop.getValue();
	encoderStatusMsg.data[1] = encoderRightTop.getValue();
	encoderStatusMsg.data[2] = encoderLeftSide.getValue();
	encoderStatusMsg.data[3] = encoderRightSide.getValue();
	encoderStatusMsg.data[4] = encoderLeft.getValue();
	encoderStatusMsg.data[5] = encoderMid.getValue();
	encoderStatusMsg.data[6] = encoderRight.getValue();
	encoderStatusMsg.data[7] = gpios[eButton::ENC_LEFT_PUSH] << 2
			| gpios[eButton::ENC_MID_PUSH] << 1
			| gpios[eButton::ENC_RIGHT_PUSH];

	encoderLeftTop.setValue(127);
	encoderLeftTop.setValue(127);
	encoderRightTop.setValue(127);
	encoderLeftSide.setValue(127);
	encoderRightSide.setValue(127);
	encoderLeft.setValue(127);
	encoderRight.setValue(127);
}

/* Button state for the button test of the display (0x19D, RaceWheelCan.h RW_CAN_BUTTONS):
 * bit n = gpios[n] (eButton order), on change and every 100 ms */
SCANMessage buttonStateMsg;

void SendButtonState(CCANSTM32G4 *can, uint32_t nowMs) {
	static uint64_t lastMask = 0;
	static uint32_t lastMs = 0;
	static bool sentOnce = false;
	uint64_t mask = 0;
	for (unsigned i = 0; i < sizeof(gpios) / sizeof(gpios[0]) && i < 40; i++) {
		if (gpios[i]) {
			mask |= (uint64_t) 1 << i;
		}
	}
	if (sentOnce && mask == lastMask && nowMs - lastMs < 100) {
		return;
	}
	buttonStateMsg.brs = false;
	buttonStateMsg.isFD = false;
	buttonStateMsg.id = 0x19D;
	buttonStateMsg.dlc = 5;
	for (int i = 0; i < 5; i++) {
		buttonStateMsg.data[i] = (uint8_t) (mask >> (8 * i));
	}
	can->SendMessage(&buttonStateMsg);
	lastMask = mask;
	lastMs = nowMs;
	sentOnce = true;
}

/* Telemetry from the ESP or SimHub (0x201): runs in the CAN task of the system part (CWheelSystem) */
void OnCanStatus(const SCANMessage &rcvMsg, void*) {
	_isEspNowConnected = rcvMsg.data[0] & 0x01;
	_isBTConnected = (rcvMsg.data[0] >> 1) & 0x01;
	_tcLevel = rcvMsg.data[1];
	_absLevel = rcvMsg.data[2];
	_tcActive = rcvMsg.data[3] & 0x01;
	_absActive = (rcvMsg.data[3] >> 1) & 0x01;
	_limiter = rcvMsg.data[4] & 0x01;
	_isInPitLane = (rcvMsg.data[4] >> 1) & 0x01;
	_engineMap = rcvMsg.data[5];
	_f_black = rcvMsg.data[6] & 0x01;
	_f_blue = (rcvMsg.data[6] >> 1) & 0x01;
	_f_checkered = (rcvMsg.data[6] >> 2) & 0x01;
	_f_green = (rcvMsg.data[6] >> 3) & 0x01;
	_f_white = (rcvMsg.data[6] >> 4) & 0x01;
	_f_yellow = (rcvMsg.data[6] >> 5) & 0x01;
	_rpm = rcvMsg.data[7];
}

void TASK_CANHandler(void *argument) {
	encoderStatusMsg.brs = false;
	encoderStatusMsg.isFD = false;
	encoderStatusMsg.id = 0x200;
	encoderStatusMsg.dlc = 8;

	analogInStatusMsg.brs = false;
	analogInStatusMsg.isFD = false;
	analogInStatusMsg.id = 0x199;
	analogInStatusMsg.dlc = 8;

	// CAN 1, receive (0x201 …, UDS) and heartbeat run in the system part (CWheelSystem),
	// this task only sends its own cyclic messages
	CWheelSystem &wheel = CWheelSystem::Instance();
	wheel.WaitCanReady();
	CCANSTM32G4 *_can1Controller = wheel.Can();
	const int8_t wd = CWatchdog::Instance().Register("canapp", 1000);

	while (1) {
		CWatchdog::Instance().Kick(wd);
		// UDS silent mode (tool broadcast while flashing): no cyclic messages
		const bool silent = wheel.SysInfo()->IsUDSSilentModeActive();
		if (!silent) {
			BuildEncoderMessage();
			_can1Controller->SendMessage(&encoderStatusMsg);
			osDelay(5);
			_can1Controller->SendMessage(&analogInStatusMsg);
			SendButtonState(_can1Controller, osKernelGetTickCount());   // 0x19D for the button test of the display
			ClutchCalCyclic(_can1Controller, osKernelGetTickCount());   // 0x19A/0x19C during calibration, save
			osDelay(5);
		} else {
			osDelay(10);
		}
	}
}

uint8_t encoder_plus = 0b00000001;
uint8_t encoder_less = 0b11111111;

void AssembleButtonBits(CFanatecHandler *fanatecHandler) {

	bool shifterL1 = false;
	bool shifterR1 = false;
	//check if both buttons are pressed as both will trigger a fanatec mode base switch
	if (gpios[eButton::SHIFTER_L_1] && gpios[eButton::SHIFTER_R_1]) {
		shifterL1 = true;
		shifterR1 = false;
	} else {
		shifterL1 = gpios[eButton::SHIFTER_L_1];
		shifterR1 = gpios[eButton::SHIFTER_R_1];
	}

	uint8_t buttonByte0 = (gpios[eButton::BTN_9] << 4)/*a*/
	| (gpios[eButton::BTN_6] << 5)/*RSB*/
	| (gpios[eButton::BTN_7] << 6)/*rt*/
	| (shifterL1 << 7);/*rb*/

	uint8_t buttonByte1 = (gpios[eButton::SHIFTER_L_2] << 3)/*shift l*/
	| (gpios[eButton::SHIFTER_R_2] << 0)/*shift r*/
	| (gpios[eButton::BTN_1] << 1)/*lsb*/
	| (gpios[eButton::BTN_8] << 2)/*option 3 stripes*/
	| (gpios[eButton::BTN_3] << 4)/*lt*/
	| (gpios[eButton::BTN_2] << 5)/*lb*/
	| (shifterR1 << 6)/*2 square*/
	| (gpios[eButton::BTN_4] << 7)/*y*/;

	uint8_t buttonByte2 = (gpios[eButton::BTN_10] << 2)/*B*/
	| (gpios[eButton::BTN_5] << 3)/*x*/
	| (gpios[eButton::AUX_L] << 0) | (gpios[eButton::AUX_R] << 4);

	//5 setuo

	if (gpios[eButton::JOY_RIGHT_A] == 1 || gpios[eButton::JOY_RIGHT_B] == 1
			|| gpios[eButton::JOY_RIGHT_C] == 1
			|| gpios[eButton::JOY_RIGHT_D] == 1) {

		buttonByte0 |= (gpios[eButton::JOY_RIGHT_A] << 0)/*d-pad up*/
		| (gpios[eButton::JOY_RIGHT_B] << 1)/*d-pad left*/
		| (gpios[eButton::JOY_RIGHT_D] << 2)/*d-pad right*/
		| (gpios[eButton::JOY_RIGHT_C] << 3)/*d-pad down*/;

	} else if (gpios[eButton::JOY_RIGHT_PUSH] == 1) {
		buttonByte2 |= (gpios[eButton::JOY_RIGHT_PUSH] << 1) /*DPAD push*/;
	} else {
//no D-PAD press
	}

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

	int encJoyrightVal = encoderJoyRight.getValue();
	if (encJoyrightVal >= 128) {
		fanatecHandler->fanatecDataOut.encoder = encoder_plus;
	} else if (encJoyrightVal <= 126) {
		fanatecHandler->fanatecDataOut.encoder = encoder_less;
	} else {
		fanatecHandler->fanatecDataOut.encoder = 0;
	}
	encoderJoyRight.setValue(127);

	fanatecHandler->fanatecDataOut.axisX = 128;
	fanatecHandler->fanatecDataOut.axisY = 255;

	fanatecHandler->fanatecDataOut.buttons[0] = buttonByte0;
	fanatecHandler->fanatecDataOut.buttons[1] = buttonByte1;
	fanatecHandler->fanatecDataOut.buttons[2] = buttonByte2;

}

void TASK_LOGICHandler(void *argument) {

	bool _lastJoyLEncAState = false;
	bool _lastJoyLEncBState = false;
	bool _lastJoyREncAState = false;
	bool _lastJoyREncBState = false;

	while (1) {

		gpios[eButton::BTN_1] = HAL_GPIO_ReadPin(BTN_1_GPIO_Port, BTN_1_Pin);
		gpios[eButton::BTN_2] = HAL_GPIO_ReadPin(BTN_2_GPIO_Port, BTN_2_Pin);
		gpios[eButton::BTN_3] = HAL_GPIO_ReadPin(BTN_3_GPIO_Port, BTN_3_Pin);
		gpios[eButton::BTN_4] = HAL_GPIO_ReadPin(BTN_4_GPIO_Port, BTN_4_Pin);
		gpios[eButton::BTN_5] = HAL_GPIO_ReadPin(BTN_5_GPIO_Port, BTN_5_Pin);
		gpios[eButton::BTN_6] = HAL_GPIO_ReadPin(BTN_6_GPIO_Port, BTN_6_Pin);
		gpios[eButton::BTN_7] = HAL_GPIO_ReadPin(BTN_7_GPIO_Port, BTN_7_Pin);
		gpios[eButton::BTN_8] = HAL_GPIO_ReadPin(BTN_8_GPIO_Port, BTN_8_Pin);
		gpios[eButton::BTN_9] = HAL_GPIO_ReadPin(BTN_9_GPIO_Port, BTN_9_Pin);
		gpios[eButton::BTN_10] = HAL_GPIO_ReadPin(BTN_10_GPIO_Port, BTN_10_Pin);

		gpios[eButton::JOY_LEFT_A] = HAL_GPIO_ReadPin(JOY_LEFT_A_GPIO_Port,
		JOY_LEFT_A_Pin);
		gpios[eButton::JOY_LEFT_B] = HAL_GPIO_ReadPin(JOY_LEFT_B_GPIO_Port,
		JOY_LEFT_B_Pin);
		gpios[eButton::JOY_LEFT_C] = HAL_GPIO_ReadPin(JOY_LEFT_C_GPIO_Port,
		JOY_LEFT_C_Pin);
		gpios[eButton::JOY_LEFT_D] = HAL_GPIO_ReadPin(JOY_LEFT_D_GPIO_Port,
		JOY_LEFT_D_Pin);
		gpios[eButton::JOY_LEFT_PUSH] = HAL_GPIO_ReadPin(
		JOY_LEFT_PUSH_GPIO_Port, JOY_LEFT_PUSH_Pin);
		gpios[eButton::JOY_LEFT_ENC_A] = HAL_GPIO_ReadPin(
		JOY_LEFT_ENC_A_GPIO_Port, JOY_LEFT_ENC_A_Pin);
		gpios[eButton::JOY_LEFT_ENC_B] = HAL_GPIO_ReadPin(
		JOY_LEFT_ENC_B_GPIO_Port, JOY_LEFT_ENC_B_Pin);

		gpios[eButton::JOY_RIGHT_A] = HAL_GPIO_ReadPin(JOY_RIGHT_A_GPIO_Port,
		JOY_RIGHT_A_Pin);
		gpios[eButton::JOY_RIGHT_B] = HAL_GPIO_ReadPin(JOY_RIGHT_B_GPIO_Port,
		JOY_RIGHT_B_Pin);
		gpios[eButton::JOY_RIGHT_C] = HAL_GPIO_ReadPin(JOY_RIGHT_C_GPIO_Port,
		JOY_RIGHT_C_Pin);
		gpios[eButton::JOY_RIGHT_D] = HAL_GPIO_ReadPin(JOY_RIGHT_D_GPIO_Port,
		JOY_RIGHT_D_Pin);
		gpios[eButton::JOY_RIGHT_PUSH] = HAL_GPIO_ReadPin(
		JOY_RIGHT_PUSH_GPIO_Port, JOY_RIGHT_PUSH_Pin);
		gpios[eButton::JOY_RIGHT_ENC_A] = HAL_GPIO_ReadPin(
		JOY_RIGHT_ENC_A_GPIO_Port, JOY_RIGHT_ENC_A_Pin);
		gpios[eButton::JOY_RIGHT_ENC_B] = HAL_GPIO_ReadPin(
		JOY_RIGHT_ENC_B_GPIO_Port, JOY_RIGHT_ENC_B_Pin);

//		gpios[eButton::SHIFTER_L_1] = secondaryLeftShiftActive; // HAL_GPIO_ReadPin(Shifter_L1_GPIO_Port,Shifter_L1_Pin);
//		gpios[eButton::SHIFTER_L_2] = HAL_GPIO_ReadPin(Shifter_L2_GPIO_Port,
//		Shifter_L2_Pin);
//		gpios[eButton::SHIFTER_R_1] = secondaryRightShiftActive; // HAL_GPIO_ReadPin(Shifter_R1_GPIO_Port,Shifter_R1_Pin);
//		gpios[eButton::SHIFTER_R_2] = HAL_GPIO_ReadPin(Shifter_R2_GPIO_Port,
//		Shifter_R2_Pin);

//		gpios[eButton::AUX_L] = !HAL_GPIO_ReadPin(Shifter_L_AUX_GPIO_Port,
//		Shifter_L_AUX_Pin);
//		gpios[eButton::AUX_R] = !HAL_GPIO_ReadPin(SHIFTER_R_AUX_GPIO_Port,
//		SHIFTER_R_AUX_Pin);

		gpios[eButton::ENC_LEFT_PUSH] = HAL_GPIO_ReadPin(
		ENC_LEFT_PUSH_GPIO_Port,
		ENC_LEFT_PUSH_Pin);
		gpios[eButton::ENC_MID_PUSH] = HAL_GPIO_ReadPin(ENC_MID_PUSH_GPIO_Port,
		ENC_MID_PUSH_Pin);
		gpios[eButton::ENC_RIGHT_PUSH] = HAL_GPIO_ReadPin(
		ENC_RIGHT_PUSH_GPIO_Port,
		ENC_RIGHT_PUSH_Pin);

		if (_lastJoyLEncAState != gpios[eButton::JOY_LEFT_ENC_A]) {
			encoderJoyLeft.aPinChange();
			_lastJoyLEncAState = gpios[eButton::JOY_LEFT_ENC_A];
		}
		if (_lastJoyLEncBState != gpios[eButton::JOY_LEFT_ENC_B]) {
			encoderJoyLeft.bPinChange();
			_lastJoyLEncBState = gpios[eButton::JOY_LEFT_ENC_B];
		}

		if (_lastJoyREncAState != gpios[eButton::JOY_RIGHT_ENC_A]) {
			encoderJoyRight.aPinChange();
			_lastJoyREncAState = gpios[eButton::JOY_RIGHT_ENC_A];
		}
		if (_lastJoyREncBState != gpios[eButton::JOY_RIGHT_ENC_B]) {
			encoderJoyRight.bPinChange();
			_lastJoyREncBState = gpios[eButton::JOY_RIGHT_ENC_B];
		}

		valJoyLeft = encoderJoyLeft.getValue();
		valJoyRight = encoderJoyRight.getValue();
		osDelay(10);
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
			osDelay(1);
		}
	}
}

extern "C" {

uint8_t invPercRight = 0;
uint8_t invPercLeft = 0;

sButtonInfo rightButtons;
sButtonInfo leftButtons;

uint32_t leftButtonsRaw = 0;
uint32_t rightButtonsRaw = 0;

//variables for adc conversions per second counter
uint32_t adcConvCount = 0;
uint32_t lastConvCountTime = 0;
uint32_t adcConvPerSec = 0;


void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) {

	if (hadc->Instance == ADC3) {

		/**
		 *
		 * adcValues[0] = right shifter
		 * adcValues[1] = left shifters
		 * adcValues[2] = left clutch
		 * adcValues[3] = right clutch
		 *
		 */

		//logic for calculating adc conversions per second for debugging and optimization purposes
//		adcConvCount++;
//		if (osKernelGetTickCount() - lastConvCountTime >= 1000) {
//			adcConvPerSec = adcConvCount;
//			adcConvCount = 0;
//			lastConvCountTime = osKernelGetTickCount();
//		}


		_analogInputs[0]->ProcessNewValue(adcValues[3]);
		_analogInputs[1]->ProcessNewValue(adcValues[2]);
		ClutchCalOnAdc((uint16_t) adcValues[2], (uint16_t) adcValues[3]);   // left, right

		leftButtonsRaw = adcValues[1]; //left buttons
		rightButtonsRaw = adcValues[0]; //right buttons

		rightButtons = _analogButtons[0]->ProcessNewValue(adcValues[0]); //right buttons
		leftButtons = _analogButtons[1]->ProcessNewValue(adcValues[1]); //left buttons



		gpios[eButton::SHIFTER_L_1] = (leftButtons.buttonEvent.eventBtn2 == eButtonEvent::LONG_PRESSED) ? 1 : 0;
		gpios[eButton::SHIFTER_L_2] = (leftButtons.buttonEvent.eventBtn3 == eButtonEvent::LONG_PRESSED) ? 1 : 0;
		gpios[eButton::AUX_L] = (leftButtons.buttonEvent.eventBtn1 == eButtonEvent::LONG_PRESSED) ? 1 : 0;

		gpios[eButton::SHIFTER_R_1] = (rightButtons.buttonEvent.eventBtn2 == eButtonEvent::LONG_PRESSED) ? 1 : 0;
		gpios[eButton::SHIFTER_R_2] =(rightButtons.buttonEvent.eventBtn3 == eButtonEvent::LONG_PRESSED) ? 1 : 0;
		gpios[eButton::AUX_R] = (rightButtons.buttonEvent.eventBtn1 == eButtonEvent::LONG_PRESSED) ? 1 : 0;

		// calibrated on the display page (stored in flash), otherwise automatic learning as before
		const int calRight = ClutchCalPercent(CLUTCH_RIGHT);
		const int calLeft = ClutchCalPercent(CLUTCH_LEFT);
		invPercRight = calRight >= 0 ? (uint8_t) calRight : 100 - _analogInputs[0]->GetPercent();
		invPercLeft = calLeft >= 0 ? (uint8_t) calLeft : 100 - _analogInputs[1]->GetPercent();

		analogInStatusMsg.data[0] = invPercRight;
		analogInStatusMsg.data[1] = invPercLeft;

		if (invPercRight > 50) {
			secondaryRightShiftActive = true;
		} else {
			secondaryRightShiftActive = false;
		}

		if (invPercLeft > 50) {
			secondaryLeftShiftActive = true;
		} else {
			secondaryLeftShiftActive = false;
		}

	}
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
