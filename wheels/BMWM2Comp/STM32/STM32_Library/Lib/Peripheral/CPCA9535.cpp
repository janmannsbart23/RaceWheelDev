/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED

#include "CPCA9535.hpp"

CPCA9535::CPCA9535(I2C_HandleTypeDef *hi2c) {
	_hi2c = hi2c;
}

CPCA9535::~CPCA9535() {
}

bool CPCA9535::SetMode(ePCA9535Port::ePCA9535Port port,
		ePCA9535GPIO::ePCA9535GPIO pin, ePCA9535PinMode::ePCA9535PinMode mode) {

	_txData[0] = I2C_REGISTER_PCA9535_CONFIG_PORT_0;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			2, 1000);

	_txData[0] = I2C_REGISTER_PCA9535_CONFIG_PORT_0;
	if (port == ePCA9535Port::PORT1) {
		_txData[1] = _rxData[0];
		_txData[2] = (_rxData[1] & ~(1UL << pin)) | (mode << pin);
	} else {
		_txData[1] = (_rxData[0] & ~(1UL << pin)) | (mode << pin);
		_txData[2] = _rxData[1];
	}

	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 3, 1000);

	return true;
}
bool CPCA9535::SetState(ePCA9535Port::ePCA9535Port port,
		ePCA9535GPIO::ePCA9535GPIO pin,
		ePCA9535PinState::ePCA9535PinState state) {

	_txData[0] = I2C_REGISTER_PCA9535_OUTPUT_PORT_0;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			2, 1000);

	_txData[0] = I2C_REGISTER_PCA9535_OUTPUT_PORT_0;
	if (port == ePCA9535Port::PORT1) {
		_txData[1] = _rxData[0];
		_txData[2] = (_rxData[1] & ~(1UL << pin)) | (state << pin);
	} else {
		_txData[1] = (_rxData[0] & ~(1UL << pin)) | (state << pin);
		_txData[2] = _rxData[1];
	}

	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 3, 1000);

	return true;
}

ePCA9535PinMode::ePCA9535PinMode CPCA9535::GetMode(
		ePCA9535Port::ePCA9535Port port, ePCA9535GPIO::ePCA9535GPIO pin) {
	_txData[0] = I2C_REGISTER_PCA9535_CONFIG_PORT_0;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			2, 1000);

	if (port == ePCA9535Port::PORT1) {
		return (ePCA9535PinMode::ePCA9535PinMode) ((_rxData[1] >> pin) & 0x01);
	} else {
		return (ePCA9535PinMode::ePCA9535PinMode) ((_rxData[0] >> pin) & 0x01);
	}
}

ePCA9535PinState::ePCA9535PinState CPCA9535::GetState(
		ePCA9535Port::ePCA9535Port port, ePCA9535GPIO::ePCA9535GPIO pin) {
	ePCA9535PinMode::ePCA9535PinMode mode = GetMode(port, pin);
	if (mode == ePCA9535PinMode::OUTPUT) {
		_txData[0] = I2C_REGISTER_PCA9535_OUTPUT_PORT_0;
		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_txData, 1, 1000);
		HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_rxData, 2, 1000);

		if (port == ePCA9535Port::PORT1) {
			return (ePCA9535PinState::ePCA9535PinState) ((_rxData[1] >> pin)
					& 0x01);
		} else {
			return (ePCA9535PinState::ePCA9535PinState) ((_rxData[0] >> pin)
					& 0x01);
		}
	} else {
		//INPUT
		_txData[0] = I2C_REGISTER_PCA9535_INPUT_PORT_0;
		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_txData, 1, 1000);
		HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_rxData, 2, 1000);

		if (port == ePCA9535Port::PORT1) {
			return (ePCA9535PinState::ePCA9535PinState) ((_rxData[1] >> pin)
					& 0x01);
		} else {
			return (ePCA9535PinState::ePCA9535PinState) ((_rxData[0] >> pin)
					& 0x01);
		}
	}
}

ePeripheralError::ePeripheralError CPCA9535::InitDevice() {
	if (CheckDeviceAvailable(_hi2c, DEFAULT_PCA9535_I2C_ADR)) {
		_detectedDeviceAdr = DEFAULT_PCA9535_I2C_ADR;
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

bool CPCA9535::IsDeviceInitialized() {
	return _isDeviceInitialied;
}

int CPCA9535::GetCurrentI2CAdr() {
	return _detectedDeviceAdr;
}
bool CPCA9535::IsDeviceDetected() {
	return _isDeviceDetected;
}

#endif
