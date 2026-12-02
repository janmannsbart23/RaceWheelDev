/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#if defined(HAL_SPI_MODULE_ENABLED)

#include "CTJA1145.hpp"

CTJA1145::CTJA1145(SPI_HandleTypeDef *hspi, GPIO_TypeDef *GPIOx,
		uint16_t GPIO_Pin) {
	_hspi = hspi;
	_csPort = GPIOx;
	_csPin = GPIO_Pin;

	HAL_GPIO_WritePin(_csPort, _csPin, GPIO_PIN_SET);
}

int CTJA1145::ReadRegister(int regAdr) {
	_outData[0] = (regAdr << 1) | 0x01;
	_outData[1] = 0x00;

	HAL_GPIO_WritePin(_csPort, _csPin, GPIO_PIN_RESET);

	HAL_SPI_TransmitReceive(_hspi, _outData, _inData, 2, 1000);

	HAL_GPIO_WritePin(_csPort, _csPin, GPIO_PIN_SET);

	return _inData[1];
}

void CTJA1145::WriteRegister(int regAdr, int data) {
	_outData[0] = (regAdr << 1);
	_outData[1] = data;

	HAL_GPIO_WritePin(_csPort, _csPin, GPIO_PIN_RESET);

	HAL_SPI_TransmitReceive(_hspi, _outData, _inData, 2, 1000);

	HAL_GPIO_WritePin(_csPort, _csPin, GPIO_PIN_SET);
}

int CTJA1145::SetToNormal() {

	SetModeControl(TJA1145_MC_NORMAL_MODE);
	SetSystemEventEnable(true, true);
	SetWakePinEnable(false, false);
	SetLockControl(false, false, false, false, false, false, false);
	SetTransceiverEventEnable(false, false, true);
	SetLockControl(false, false, false, false, false, false, false);

	return GetTransceiverStatus();
}

int CTJA1145::SetToSleep() {
	return SetToSleep(false);
}

int CTJA1145::SetToSleep(bool isPartialNetworkWakeupEnabled) {
	int currentTransceiverMode = GetModeControl();

	if (currentTransceiverMode != TJA1145_MC_SLEEP_MODE) {
		SetSystemEventEnable(false, false);
		SetWakePinEnable(false, false);

		SetLockControl(false, false, false, false, false, false, false);

		SetTransceiverEventEnable(false, false, true);

		int currentPartialNetworkConfig = GetPartialNetworkingState();

		bool canFDToleranceEnabled = ((currentPartialNetworkConfig & 0x40) >> 6)
				& 0x1;
		bool partialNetworkConfigValid = ((currentPartialNetworkConfig & 0x20)
				>> 5) & 0x1;
		int canModeSelection = (currentPartialNetworkConfig & 0x03);

		SetPartialNetworkingState(canFDToleranceEnabled,
				partialNetworkConfigValid, isPartialNetworkWakeupEnabled,
				canModeSelection);

		SetLockControl(false, false, false, false, false, false, false);

		if (isPartialNetworkWakeupEnabled) {
			int currentPartialNetworkConfig = GetPartialNetworkingState();
			bool partialNetworkConfigValid = ((currentPartialNetworkConfig
					& 0x20) >> 5) & 0x1;
			if (partialNetworkConfigValid) {
				SetSystemEventStatus(true, true, true);
				SetTransceiverEventStatus(true, true, true, true);
				SetWakePinEvent(true, true);
				SetModeControl(TJA1145_MC_STANDBY_MODE);
				currentTransceiverMode = GetModeControl();
				if (currentTransceiverMode == TJA1145_MC_STANDBY_MODE) {
					SetModeControl(TJA1145_MC_SLEEP_MODE);
					//        THIS SHOULD NEVER BE REACHED
				}
			}
		} else {
			SetSystemEventStatus(true, true, true);
			SetTransceiverEventStatus(true, true, true, true);
			SetWakePinEvent(true, true);

			//No selective wakeup enabled
			SetModeControl(TJA1145_MC_STANDBY_MODE);
			currentTransceiverMode = GetModeControl();
			if (currentTransceiverMode == TJA1145_MC_STANDBY_MODE) {
				SetModeControl(TJA1145_MC_SLEEP_MODE);
				//        THIS SHOULD NEVER BE REACHED
			}
		}
	}

	return GetModeControl();
}

void CTJA1145::SetPartialNetworkDatarate(int datarate) {
	int data = 0x00;

	data |= (datarate << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_DATA_RATE, data);
}

int CTJA1145::ConfigurePartialNetworking(int datarate, int canID, int dlc,
		int canIDDontCareMask, int frameType,
		bool dlcAndDataFieldValidationActive, int datamask0, int datamask1,
		int datamask2, int datamask3, int datamask4, int datamask5,
		int datamask6, int datamask7) {
	SetLockControl(false, false, false, false, false, false, false);
	SetPartialNetworkDatarate(datarate);
	SetPartialNetworkingCanID(canID, frameType);
	SetPartialNetworkingCanIDMask(canIDDontCareMask, frameType);
	SetPartialNetworkingFrameControl(frameType, dlcAndDataFieldValidationActive,
			dlc);
	SetPartialNetworkingDataMask(datamask0, datamask1, datamask2, datamask3,
			datamask4, datamask5, datamask6, datamask7);

	int currentPartialNetworkConfig = GetPartialNetworkingState();

	bool canFDToleranceEnabled = ((currentPartialNetworkConfig & 0x40) >> 6)
			& 0x1;
	bool partialNetworkWakeupEnable =
			((currentPartialNetworkConfig & 0x10) >> 4) & 0x1;
	int canModeSelection = (currentPartialNetworkConfig & 0x03);

	SetPartialNetworkingState(canFDToleranceEnabled, true,
			partialNetworkWakeupEnable, canModeSelection);
	SetLockControl(false, false, false, false, false, false, false);
	return 0;
}

void CTJA1145::SetPartialNetworkingFrameControl(int frameType,
		bool dlcAndDataFieldValidationActive, int expectedDlc) {
	int data = 0x00;

	data |= (frameType << 7); // shift valid value to correct bit position and add to data
	data |= (dlcAndDataFieldValidationActive << 6); // shift valid value to correct bit position and add to data
	data |= (expectedDlc << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_FRAME_CONTROL, data);
}

void CTJA1145::SetPartialNetworkingCanIDMask(int mask, int frameType) {
	int IdReg0, IdReg1, IdReg2_0, IdReg2_1, IdReg3 = 0x0;

	if (frameType == TJA1145_PN_CAN_FRAME_EXTENDED) {
		// configure content of identifier registers
		IdReg0 = ((mask & 0x000000ff));
		IdReg1 = ((mask & 0x0000ff00) >> 8);
		IdReg2_0 = ((mask & 0x00030000) >> 16);
		IdReg2_1 = ((mask & 0x00fc0000) >> 18);
		IdReg3 = ((mask & 0xff000000) >> 24);

		int data = 0x00;
		data |= (IdReg0 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_ID_MASK_REG_0, data);

		data = 0x00;
		data |= (IdReg1 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_ID_MASK_REG_1, data);

		data = 0x00;
		data |= (IdReg2_1 << 2); // shift valid value to correct bit position and add to data
		data |= (IdReg2_0 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_ID_MASK_REG_2, data);

		data = 0x00;
		data |= (IdReg3 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_ID_MASK_REG_3, data);
	} else {
		int data = 0x00;
		IdReg2_0 = 0x0;
		IdReg2_1 = (mask & 0x3F);
		IdReg3 = ((mask & 0x7C0) >> 6);
		data = 0x00;
		data |= (IdReg2_1 << 2); // shift valid value to correct bit position and add to data
		data |= (IdReg2_0 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_ID_MASK_REG_2, data);

		data = 0x00;
		data |= (IdReg3 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_ID_MASK_REG_3, data);
	}
}

void CTJA1145::SetPartialNetworkingDataMask(int datamask0, int datamask1,
		int datamask2, int datamask3, int datamask4, int datamask5,
		int datamask6, int datamask7) {
	int data = 0x00;
	data |= (datamask0 << 0); // shift valid value to correct bit position and add to data
	WriteRegister(TJA1145_REG_DATA_MASK_REG_0, data);

	data = 0x00;
	data |= (datamask1 << 0); // shift valid value to correct bit position and add to data
	WriteRegister(TJA1145_REG_DATA_MASK_REG_1, data);

	data = 0x00;
	data |= (datamask2 << 0); // shift valid value to correct bit position and add to data
	WriteRegister(TJA1145_REG_DATA_MASK_REG_2, data);

	data = 0x00;
	data |= (datamask3 << 0); // shift valid value to correct bit position and add to data
	WriteRegister(TJA1145_REG_DATA_MASK_REG_3, data);

	data = 0x00;
	data |= (datamask4 << 0); // shift valid value to correct bit position and add to data
	WriteRegister(TJA1145_REG_DATA_MASK_REG_4, data);

	data = 0x00;
	data |= (datamask5 << 0); // shift valid value to correct bit position and add to data
	WriteRegister(TJA1145_REG_DATA_MASK_REG_5, data);

	data = 0x00;
	data |= (datamask6 << 0); // shift valid value to correct bit position and add to data
	WriteRegister(TJA1145_REG_DATA_MASK_REG_6, data);

	data = 0x00;
	data |= (datamask7 << 0); // shift valid value to correct bit position and add to data
	WriteRegister(TJA1145_REG_DATA_MASK_REG_7, data);
}

void CTJA1145::SetPartialNetworkingCanID(int canID, int frameType) {
	int IdReg0, IdReg1, IdReg2_0, IdReg2_1, IdReg3 = 0x0;

	if (frameType == TJA1145_PN_CAN_FRAME_EXTENDED) {
		// configure content of identifier registers
		IdReg0 = ((canID & 0x000000ff));
		IdReg1 = ((canID & 0x0000ff00) >> 8);
		IdReg2_0 = ((canID & 0x00030000) >> 16);
		IdReg2_1 = ((canID & 0x00fc0000) >> 18);
		IdReg3 = ((canID & 0xff000000) >> 24);

		int data = 0x00;
		data |= (IdReg0 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_IDENTIFIER_REG_0, data);

		data = 0x00;
		data |= (IdReg1 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_IDENTIFIER_REG_1, data);

		data = 0x00;
		data |= (IdReg2_1 << 2); // shift valid value to correct bit position and add to data
		data |= (IdReg2_0 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_IDENTIFIER_REG_2, data);

		data = 0x00;
		data |= (IdReg3 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_IDENTIFIER_REG_3, data);
	} else {
		int data = 0x00;
		IdReg2_0 = 0x0;
		IdReg2_1 = (canID & 0x3F);
		IdReg3 = ((canID & 0x7C0) >> 6);
		data = 0x00;
		data |= (IdReg2_1 << 2); // shift valid value to correct bit position and add to data
		data |= (IdReg2_0 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_IDENTIFIER_REG_2, data);

		data = 0x00;
		data |= (IdReg3 << 0); // shift valid value to correct bit position and add to data
		WriteRegister(TJA1145_REG_CAN_IDENTIFIER_REG_3, data);
	}
}

void CTJA1145::SetSystemEventEnable(bool overtemperatureWarning,
		bool spiFailureWarning) {
	int data = 0x00;

	data |= (overtemperatureWarning << 2); // shift valid value to correct bit position and add to data
	data |= (spiFailureWarning << 1); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_SYSTEM_EVENT_CAPTURE_ENABLE, data);
}

void CTJA1145::SetWakePinEnable(bool risingEdgeDetection,
		bool fallingEdgeDetection) {
	int data = 0x00;

	data |= (risingEdgeDetection << 1); // shift valid value to correct bit position and add to data
	data |= (fallingEdgeDetection << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_WAKE_PIN_EVENT_CAPTURE_ENABLE, data);
}

void CTJA1145::SetModeControl(int mode) {
	int data = 0x00;

	data |= (mode << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_MODE_CONTROL, data);
}

int CTJA1145::GetModeControl() {
	return ReadRegister(TJA1145_REG_MODE_CONTROL);
}

void CTJA1145::SetTransceiverEventEnable(bool busSilenceDetection,
		bool failureDetection, bool wakeUpDetection) {

	int data = 0x00;

	data |= (busSilenceDetection << 4); // shift valid value to correct bit position and add to data

	data |= (failureDetection << 1); // shift valid value to correct bit position and add to data

	data |= (wakeUpDetection << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_TRANSCEIVER_EVENT_CAPTURE_ENABLE, data);
}

void CTJA1145::SetPartialNetworkingState(bool canFDToleranceEnabled,
		bool partialNetworkConfigValid, bool selectiveWakeupEnabled,
		int canModeSelection) {
	int data = 0x00;
	// create address to write data to

	data |= (canFDToleranceEnabled << 6); // shift valid value to correct bit position and add to data

	data |= (partialNetworkConfigValid << 5); // shift valid value to correct bit position and add to data

	data |= (selectiveWakeupEnabled << 4); // shift valid value to correct bit position and add to data

	data |= (canModeSelection << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_CONTROL_REGISTER, data);
}

int CTJA1145::GetPartialNetworkingState() {
	return ReadRegister(TJA1145_REG_CONTROL_REGISTER);
}

void CTJA1145::SetLockControl(bool area6, bool area5, bool area4, bool area3,
		bool area2, bool area1, bool area0) {
	int data = 0x00;
	// create address to write data to
	data |= (area6 << 6); // shift valid value to correct bit position and add to data
	data |= (area5 << 5); // shift valid value to correct bit position and add to data
	data |= (area4 << 4); // shift valid value to correct bit position and add to data
	data |= (area3 << 3); // shift valid value to correct bit position and add to data
	data |= (area2 << 2); // shift valid value to correct bit position and add to data
	data |= (area1 << 1); // shift valid value to correct bit position and add to data
	data |= (area0 << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_LOCK_CNTROL, data);
}

int CTJA1145::GetTransceiverStatus() {
	return ReadRegister(TJA1145_REG_TRANSCEIVER_STATUS);
}

int CTJA1145::GetGlobalEventStatus() {
	return ReadRegister(TJA1145_REG_GLOBAL_EVENT_STATUS);
}

int CTJA1145::GetSystemEventStatus() {
	return ReadRegister(TJA1145_REG_SYSTEM_EVENT_STATUS);
}

int CTJA1145::GetTransceiverEventStatus() {
	return ReadRegister(TJA1145_REG_TRANSCEIVER_EVENT_STATUS);
}

int CTJA1145::GetWakePinEvent() {
	return ReadRegister(TJA1145_REG_WAKE_PIN_EVENT_STATUS);
}

int CTJA1145::GetDeviceID() {
	return ReadRegister(TJA1145_REG_ADR_DEVICE_ID);
}

void CTJA1145::SetSystemEventStatus(bool clearPowerOn,
		bool clearOvertemperature, bool clearSPIFailure) {

	int data = 0x00;

	data |= (clearPowerOn << 4); // shift valid value to correct bit position and add to data
	data |= (clearOvertemperature << 2); // shift valid value to correct bit position and add to data
	data |= (clearSPIFailure << 1); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_SYSTEM_EVENT_STATUS, data);
}

void CTJA1145::SetTransceiverEventStatus(bool pnfError,
		bool canBusStateActivity, bool canFailureDetected, bool canWakeEvent) {
	int data = 0x00;
	data |= (pnfError << 5); // shift valid value to correct bit position and add to data
	data |= (canBusStateActivity << 4); // shift valid value to correct bit position and add to data
	data |= (canFailureDetected << 1); // shift valid value to correct bit position and add to data
	data |= (canWakeEvent << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_TRANSCEIVER_EVENT_STATUS, data);
}

void CTJA1145::SetWakePinEvent(bool risingWakePinEvent,
		bool fallingWakePinEvent) {
	int data = 0x00;

	data |= (risingWakePinEvent << 1); // shift valid value to correct bit position and add to data
	data |= (fallingWakePinEvent << 0); // shift valid value to correct bit position and add to data

	WriteRegister(TJA1145_REG_WAKE_PIN_EVENT_STATUS, data);
}


int CTJA1145::GetNetworkDeviceType(){
	return eNetworkDeviceType::TJA_1043;
}

#endif
