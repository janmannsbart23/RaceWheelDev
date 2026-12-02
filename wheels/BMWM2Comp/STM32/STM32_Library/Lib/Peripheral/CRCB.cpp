/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED

#include "CRCB.hpp"

CRCB::CRCB(I2C_HandleTypeDef *hi2c) {
	_hi2c = hi2c;

	_isDeviceInitialied = false;
	_isDeviceDetected = false;

}

CRCB::~CRCB() {
}

ePeripheralError::ePeripheralError CRCB::InitDevice() {
	if (CheckDeviceAvailable(_hi2c, DEFAULT_RCB_I2C_ADR)) {
		_detectedDeviceAdr = DEFAULT_RCB_I2C_ADR;
		_isDeviceDetected = true;
	} else {
		_detectedDeviceAdr = -1;
		return ePeripheralError::ERROR_DEVICE_ADR_NOT_FOUND;
	}

	if (_detectedDeviceAdr != -1) {
		_isDeviceInitialied = true;
		return ePeripheralError::NO_ERROR;
	} else {
		_isDeviceInitialied = false;
		return ePeripheralError::ERROR_WHILE_INITIALIZING;
	}
}

bool CRCB::IsDeviceInitialized() {
	return _isDeviceInitialied;
}

int CRCB::GetCurrentI2CAdr() {
	return _detectedDeviceAdr;
}

bool CRCB::IsDeviceDetected() {
	return _isDeviceDetected;
}

void CRCB::WriteOperationMode(eRelaisOperation::eRelaisOperation mode) {
	_txData[0] = mode;

	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
}

#endif
