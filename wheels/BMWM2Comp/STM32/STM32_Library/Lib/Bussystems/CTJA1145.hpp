/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#if defined(HAL_SPI_MODULE_ENABLED)

#pragma once

#include "INetworkDevice.hpp"

#define TJA1145_FD_DEVICE_ID 0x74

#define TJA1145_REG_LOCK_CNTROL 0x0A
#define TJA1145_REG_MODE_CONTROL 0x01
#define TJA1145_REG_MAIN_STATUS 0x03
#define TJA1145_REG_CONTROL_REGISTER 0x20
#define TJA1145_REG_TRANSCEIVER_STATUS 0x22
#define TJA1145_REG_DATA_RATE 0x26
#define TJA1145_REG_FRAME_CONTROL 0x2F
#define TJA1145_REG_WAKE_STATUS 0x4B
#define TJA1145_REG_GLOBAL_EVENT_STATUS 0x60
#define TJA1145_REG_SYSTEM_EVENT_STATUS 0x61
#define TJA1145_REG_TRANSCEIVER_EVENT_STATUS 0x63
#define TJA1145_REG_ADR_DEVICE_ID 0x7E
#define TJA1145_REG_WAKE_PIN_EVENT_STATUS 0x64
#define TJA1145_REG_SYSTEM_EVENT_CAPTURE_ENABLE 0x04
#define TJA1145_REG_TRANSCEIVER_EVENT_CAPTURE_ENABLE 0x23
#define TJA1145_REG_WAKE_PIN_EVENT_CAPTURE_ENABLE 0x4C
#define TJA1145_REG_CAN_IDENTIFIER_REG_0 0x27
#define TJA1145_REG_CAN_IDENTIFIER_REG_1 0x28
#define TJA1145_REG_CAN_IDENTIFIER_REG_2 0x29
#define TJA1145_REG_CAN_IDENTIFIER_REG_3 0x2A

#define TJA1145_REG_CAN_ID_MASK_REG_0 0x2B
#define TJA1145_REG_CAN_ID_MASK_REG_1 0x2C
#define TJA1145_REG_CAN_ID_MASK_REG_2 0x2D
#define TJA1145_REG_CAN_ID_MASK_REG_3 0x2E

#define TJA1145_REG_DATA_MASK_REG_0 0x68
#define TJA1145_REG_DATA_MASK_REG_1 0x69
#define TJA1145_REG_DATA_MASK_REG_2 0x6A
#define TJA1145_REG_DATA_MASK_REG_3 0x6B
#define TJA1145_REG_DATA_MASK_REG_4 0x6C
#define TJA1145_REG_DATA_MASK_REG_5 0x6D
#define TJA1145_REG_DATA_MASK_REG_6 0x6E
#define TJA1145_REG_DATA_MASK_REG_7 0x6F

#define TJA1145_MC_SLEEP_MODE 1
#define TJA1145_MC_STANDBY_MODE 4
#define TJA1145_MC_NORMAL_MODE 7

#define TJA1145_PN_DATARATE_50_KB 0
#define TJA1145_PN_DATARATE_100_KB 1
#define TJA1145_PN_DATARATE_125_KB 2
#define TJA1145_PN_DATARATE_250_KB 3
#define TJA1145_PN_DATARATE_500_KB 5
#define TJA1145_PN_DATARATE_1000_KB 7

#define TJA1145_PN_CAN_FRAME_STANDARD 0
#define TJA1145_PN_CAN_FRAME_EXTENDED 1

#define TJA1145_CMS_OFFLINE_MODE 0
#define TJA1145_CMS_ACTIVE_WITH_VCC_UNDERVOLTAGE_DETECTION_ACTIVE 1
#define TJA1145_CMS_ACTIVE_WITH_VCC_UNDERVOLTAGE_DETECTION_OFF 2
#define TJA1145_CMS_LISTEN_ONLY_MODE 3

#define TJA1145_PN_DLC_0 0
#define TJA1145_PN_DLC_1 1
#define TJA1145_PN_DLC_2 2
#define TJA1145_PN_DLC_3 3
#define TJA1145_PN_DLC_4 4
#define TJA1145_PN_DLC_5 5
#define TJA1145_PN_DLC_6 6
#define TJA1145_PN_DLC_7 7
#define TJA1145_PN_DLC_8 8

class CTJA1145: public INetworkDevice {
public:
	CTJA1145(SPI_HandleTypeDef *hspi, GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin);
	~CTJA1145();

	/*
	 * area6:  SPI write access disabled 0x68 to 0x6F, SPI write access enabled 0x68 to 0x6F
	 * area5:  SPI write access disabled 0x50 to 0x5F, SPI write access enabled 0x50 to 0x5F
	 * area4:  SPI write access disabled 0x40 to 0x4F, SPI write access enabled 0x40 to 0x4F
	 * area3:  SPI write access disabled 0x30 to 0x3F, SPI write access enabled 0x30 to 0x3F
	 * area2:  SPI write access disabled 0x20 to 0x2F, SPI write access enabled 0x20 to 0x2F
	 * area1:  SPI write access disabled 0x10 to 0x1F, SPI write access enabled 0x10 to 0x1F
	 * area0:  SPI write access disabled 0x06 to 0x09, SPI write access enabled 0x06 to 0x09
	 */
	void SetLockControl(bool area6, bool area5, bool area4, bool area3,
			bool area2, bool area1, bool area0);
	void SetSystemEventEnable(bool overtemperatureWarning,
			bool spiFailureWarning);
	void SetWakePinEnable(bool risingEdgeDetection, bool fallingEdgeDetection);
	void SetModeControl(int mode);
	void SetTransceiverEventEnable(bool busSilenceDetection,
			bool failureDetection, bool wakeUpDetection);

	int GetPartialNetworkingState();
	int GetTransceiverStatus();
	int GetModeControl();
	int GetDeviceID();
	int ConfigurePartialNetworking(int datarate, int canID, int dlc,
			int canIDDontCareMask, int frameType,
			bool dlcAndDataFieldValidationActive = false, int datamask0 = 0xFF,
			int datamask1 = 0xFF, int datamask2 = 0xFF, int datamask3 = 0xFF,
			int datamask4 = 0xFF, int datamask5 = 0xFF, int datamask6 = 0xFF,
			int datamask7 = 0xFF);
	void SetPartialNetworkingState(bool canFDToleranceEnabled,
			bool partialNetworkConfigValid, bool selectiveWakeupEnabled,
			int canModeSelection);
	void SetPartialNetworkDatarate(int datarate);
	void SetPartialNetworkingCanID(int canID, int frameType);
	void SetPartialNetworkingCanIDMask(int mask, int frameType);
	void SetPartialNetworkingDataMask(int datamask0, int datamask1,
			int datamask2, int datamask3, int datamask4, int datamask5,
			int datamask6, int datamask7);
	void SetPartialNetworkingFrameControl(int frameType,
			bool dlcAndDataFieldValidationActive, int expectedDlc);

	int GetGlobalEventStatus();
	int GetSystemEventStatus();
	int GetTransceiverEventStatus();

	void SetSystemEventStatus(bool clearPowerOn, bool clearOvertemperature,
			bool clearSPIFailure);
	void SetTransceiverEventStatus(bool pnfError, bool canBusStateActivity,
			bool canFailureDetected, bool canWakeEvent);
	void SetWakePinEvent(bool risingWakePinEvent, bool fallingWakePinEvent);

	int GetWakePinEvent();

	int SetToNormal();
	int SetToSleep(bool isPartialNetworkWakeupEnabled);
	int SetToSleep();
	int GetNetworkDeviceType();

	int ReadRegister(int regAdr);
	void WriteRegister(int regAdr, int data);

private:
	uint8_t _outData[2] = { 0x00 };
	uint8_t _inData[2] = { 0x00 };

	SPI_HandleTypeDef *_hspi = NULL;
	GPIO_TypeDef *_csPort;
	uint16_t _csPin;
};

#endif
