/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED

#include "CVDID.hpp"

CVDID::CVDID(I2C_HandleTypeDef *hi2c) {
	_hi2c = hi2c;

	_isDeviceInitialied = false;
	_isDeviceDetected = false;

}

CVDID::~CVDID() {
}

ePeripheralError::ePeripheralError CVDID::InitDevice() {
	if (CheckDeviceAvailable(_hi2c, DEFAULT_VDID_I2C_ADR)) {
		_detectedDeviceAdr = DEFAULT_VDID_I2C_ADR;
		_isDeviceDetected = true;
	} else {
		_detectedDeviceAdr = -1;
		return ePeripheralError::ERROR_DEVICE_ADR_NOT_FOUND;
	}

	if (_detectedDeviceAdr != -1) {

//		_txData[0] = eRegisterMap::DEVICE_SIGNATURE_REGISTER;
//		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
//				_txData, 1, 1000);
//		HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
//				_rxData, 2, 1000);
//		if (_rxData[1] == 0x69) {
//			_isDeviceInitialied = true;
//		} else {
//			_isDeviceInitialied = false;
//			return ePeripheralError::ERROR_WHILE_INITIALIZING;
//		}
		_isDeviceInitialied = true;
		return ePeripheralError::NO_ERROR;
	} else {
		_isDeviceInitialied = false;
		return ePeripheralError::ERROR_WHILE_INITIALIZING;
	}
}

bool CVDID::IsDeviceInitialized() {
	return _isDeviceInitialied;
}

int CVDID::GetCurrentI2CAdr() {
	return _detectedDeviceAdr;
}

bool CVDID::IsDeviceDetected() {
	return _isDeviceDetected;
}

void CVDID::WriteOperationMode(eDisplayOperationMode::eDisplayOperationMode mode) {
	_txData[0] = mode;

	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
}

void CVDID::WriteGenericData(int id, int i) {
	_txData[0] = eWriteReqEnum::INT_DATA << 6;
	_txData[0] |= id;

	uint16_t indexCounter = 1;

	const uint8_t *_pointer = (const uint8_t*) &i;

	for (uint16_t count = sizeof(int); count; --count) {
		_txData[indexCounter] = *_pointer++;
		indexCounter++;
	}

	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, indexCounter, 1000);
}

void CVDID::WriteGenericData(int id, char c) {
	_txData[0] = eWriteReqEnum::CHAR_DATA << 6;
	_txData[0] |= id;

	uint16_t indexCounter = 1;

	const uint8_t *_pointer = (const uint8_t*) &c;

	for (uint16_t count = sizeof(char); count; --count) {
		_txData[indexCounter] = *_pointer++;
		indexCounter++;
	}

	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, indexCounter, 1000);
}

void CVDID::WriteGenericData(int id, float f) {
	_txData[0] = eWriteReqEnum::FLOAT_DATA << 6;
	_txData[0] |= id;

	uint16_t indexCounter = 1;

	const uint8_t *_pointer = (const uint8_t*) &f;

	for (uint16_t count = sizeof(float); count; --count) {
		_txData[indexCounter] = *_pointer++;
		indexCounter++;
	}

	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, indexCounter, 1000);
}

#endif
