/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED

#include "CADS1X15.hpp"

CADS1X15::CADS1X15(I2C_HandleTypeDef *hi2c, eADSType::eADSType adsType,
		eADSMode::eADSMode adsMode, eADSGain::eADSGain adsGain,
		eADSRate::eADSRate adsRate, eADSMUX::eADSMUX adsMUX) {
	_hi2c = hi2c;

	_adsType = adsType;
	_mode = adsMode;
	_gain = adsGain;
	_rate = adsRate;
	_mux = adsMUX;

	_isDeviceInitialied = false;
	_isDeviceDetected = false;
}

CADS1X15::~CADS1X15() {
}

ePeripheralError::ePeripheralError CADS1X15::Configure() {

	_txData[0] = I2C_REGISTER_ADS1X15_CONFIG;

	_txData[1] = 0x00;
	_txData[2] = 0x00;

	_txData[1] |= (_mux << 4);
	_txData[1] |= (_gain << 1);
	_txData[1] |= (_mode << 0);
	_txData[2] |= (_rate << 5);

	if (_mode == eADSMode::MODE_SINGLE) {
		//set msb to trigger conversion
		_txData[1] |= 0x80;
	}

	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 3, 1000);

	return ePeripheralError::NO_ERROR;
}

uint16_t CADS1X15::ReadADC(eADSMUX::eADSMUX mux) {

	if (mux != _mux) {
		//new config needed
		_mux = mux;
		Configure();
	}else if (_mode == eADSMode::MODE_SINGLE) {
		//trigger conversion
		Configure();

	}

	_txData[0] = I2C_REGISTER_ADS1X15_CONVERT;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			2, 1000);

	if (_adsType == eADSType::ADS1015) {
		return ((_rxData[0] << 8 | _rxData[1]) >> 4);
	} else if (_adsType == eADSType::ADS1115) {
		return (_rxData[0] << 8 | _rxData[1]);
	}

//Code for differential results with -b
//	// making sure we keep the sign bit intact
//	    if (result > 0x07FF)
//	    {
//	      // negative number - extend the sign to 16th bit
//	      result |= 0xF000;
//	    }
//	    return (int16_t)result; // cast as a *signed* 16 bit int.

	return 0;
}

ePeripheralError::ePeripheralError CADS1X15::InitDevice() {
	if (CheckDeviceAvailable(_hi2c, DEFAULT_ADS1X15_I2C_ADR)) {
		_detectedDeviceAdr = DEFAULT_ADS1X15_I2C_ADR;
		_isDeviceDetected = true;
	} else {
		_detectedDeviceAdr = -1;
		return ePeripheralError::ERROR_DEVICE_ADR_NOT_FOUND;
	}

	if (_detectedDeviceAdr != -1) {

		if (Configure() != ePeripheralError::NO_ERROR) {
			_isDeviceInitialied = false;
			return ePeripheralError::ERROR_WHILE_INITIALIZING;
		} else {
			_isDeviceInitialied = true;
			return ePeripheralError::NO_ERROR;
		}
	} else {
		_isDeviceInitialied = false;
		return ePeripheralError::ERROR_WHILE_INITIALIZING;
	}
}

bool CADS1X15::IsDeviceInitialized() {
	return _isDeviceInitialied;
}

int CADS1X15::GetCurrentI2CAdr() {
	return _detectedDeviceAdr;
}
bool CADS1X15::IsDeviceDetected() {
	return _isDeviceDetected;
}

#endif
