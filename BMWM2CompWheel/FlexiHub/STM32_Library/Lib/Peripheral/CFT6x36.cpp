/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"
#ifdef HAL_I2C_MODULE_ENABLED

#include "CFT6x36.hpp"

CFT6x36::CFT6x36(I2C_HandleTypeDef *hi2c) {
	_hi2c = hi2c;

	_isDeviceInitialied = false;
	_isDeviceDetected = false;

}

CFT6x36::~CFT6x36() {
}

ePeripheralError::ePeripheralError CFT6x36::InitDevice() {
	if (CheckDeviceAvailable(_hi2c, DEFAULT_FT6x36_I2C_ADR)) {
		_detectedDeviceAdr = DEFAULT_FT6x36_I2C_ADR;
		_isDeviceDetected = true;
	} else {
		_detectedDeviceAdr = -1;
		return ePeripheralError::ERROR_DEVICE_ADR_NOT_FOUND;
	}

	if (_detectedDeviceAdr != -1) {

		_txData[0] = FT6X36_REG_PANEL_ID;
		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_txData, 1, 1000);
		HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_rxData, 1, 1000);

		if (_rxData[0] == FT6X36_VENDID) { //check if panel id matches
			_txData[0] = FT6X36_REG_CHIPID;
			HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
					_txData, 1, 1000);
			HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
					_rxData, 1, 1000);
			if (_rxData[0] == FT6336_CHIPID) { //check if correct chip is detected

				//Write Device mode
				_txData[0] = FT6X36_REG_DEVICE_MODE;
				_txData[1] = 0x00;
				HAL_I2C_Master_Transmit(_hi2c,
						(uint16_t) (_detectedDeviceAdr << 1), _txData, 2, 1000);

				//Write Treshold
				_txData[0] = FT6X36_REG_THRESHHOLD;
				_txData[1] = FT6X36_DEFAULT_THRESHOLD;
				HAL_I2C_Master_Transmit(_hi2c,
						(uint16_t) (_detectedDeviceAdr << 1), _txData, 2, 1000);

				//Write Touchrate
				_txData[0] = FT6X36_REG_TOUCHRATE_ACTIVE;
				_txData[1] = 0x0E;
				HAL_I2C_Master_Transmit(_hi2c,
						(uint16_t) (_detectedDeviceAdr << 1), _txData, 2, 1000);

				_isDeviceInitialied = true;
				return ePeripheralError::NO_ERROR;

			} else {
				_isDeviceInitialied = false;
				return ePeripheralError::ERROR_WHILE_INITIALIZING;
			}
		} else {
			_isDeviceInitialied = false;
			return ePeripheralError::ERROR_WHILE_INITIALIZING;
		}

	} else {
		_isDeviceInitialied = false;
		return ePeripheralError::ERROR_WHILE_INITIALIZING;
	}
}

bool CFT6x36::IsDeviceInitialized() {
	return _isDeviceInitialied;
}

int CFT6x36::GetCurrentI2CAdr() {
	return _detectedDeviceAdr;
}
bool CFT6x36::IsDeviceDetected() {
	return _isDeviceDetected;
}

bool CFT6x36::ReadTouchData(eTouchEvent::sTouchEvent *touchEvent) {

	_txData[0] = FT6X36_REG_GESTURE_ID;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			14, 1000);

	touchEvent->gesture = (eTouchGesture::eTouchGesture) _rxData[0];
	touchEvent->touchPoints = _rxData[1] & 0x0F;

	touchEvent->touchPoint1.eventFlag = _rxData[2] >> 6;
	touchEvent->touchPoint1.touchX = ((_rxData[2] & 0x0F) << 3) | _rxData[3];
	touchEvent->touchPoint1.touchID = _rxData[4] >> 4;
	touchEvent->touchPoint1.touchX = ((_rxData[4] & 0x0F) << 3) | _rxData[5];
	touchEvent->touchPoint1.weight = _rxData[6];
	touchEvent->touchPoint1.area = _rxData[7];

	touchEvent->touchPoint2.eventFlag = _rxData[8] >> 6;
	touchEvent->touchPoint2.touchX = ((_rxData[8] & 0x0F) << 3) | _rxData[9];
	touchEvent->touchPoint2.touchID = _rxData[10] >> 4;
	touchEvent->touchPoint2.touchX = ((_rxData[10] & 0x0F) << 3) | _rxData[11];
	touchEvent->touchPoint2.weight = _rxData[12];
	touchEvent->touchPoint2.area = _rxData[13];

	return true;

}

uint8_t CFT6x36::GetTouchPoints() {
	if (IsDeviceDetected() && IsDeviceInitialized()) {
		_txData[0] = FT6X36_REG_NUM_TOUCHES;
		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_txData, 1, 1000);
		HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_rxData, 1, 1000);
		if (_rxData[0] > 2) {
			return 0;
		} else {
			return _rxData[0];
		}
	} else {
		return 0;
	}
}

eTouchGesture::eTouchGesture CFT6x36::GetTouchGesture() {
	if (IsDeviceDetected() && IsDeviceInitialized()) {
		_txData[0] = FT6X36_REG_GESTURE_ID;
		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_txData, 1, 1000);
		HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_rxData, 1, 1000);

		switch (_rxData[0]) {
		case 0x10:
			return eTouchGesture::MOVE_UP;
			break;
		case 0x14:
			return eTouchGesture::MOVE_RIGHT;
			break;
		case 0x18:
			return eTouchGesture::MOVE_DOWN;
			break;
		case 0x1C:
			return eTouchGesture::MODE_LEFT;
			break;
		case 0x48:
			return eTouchGesture::ZOOM_IN;
			break;
		case 0x49:
			return eTouchGesture::ZOOM_OUT;
			break;
		default:
			return eTouchGesture::NO_GESTURE;
		}
	} else {
		return eTouchGesture::NO_GESTURE;
	}
	return eTouchGesture::NO_GESTURE;
}

#endif
