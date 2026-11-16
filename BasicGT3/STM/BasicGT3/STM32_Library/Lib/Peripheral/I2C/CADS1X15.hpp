/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED
/**
 * TODO check
 */

#pragma once

#include "stm32g4xx_hal.h"
#include "II2CDevice.hpp"

#define DEFAULT_ADS1X15_I2C_ADR 0x48

#define I2C_REGISTER_ADS1X15_CONVERT 0x00
#define I2C_REGISTER_ADS1X15_CONFIG 0x01
#define I2C_REGISTER_ADS1X15_THRESH_LOW 0x02
#define I2C_REGISTER_ADS1X15_THRESH_HIGH 0x03

namespace eADSType {
enum eADSType {
	ADS1015, ADS1115
};
}

namespace eADSMode {
enum eADSMode {
	MODE_CONTINIOUS = 0x00, MODE_SINGLE = 0x01
};
}

namespace eADSGain {
enum eADSGain {
	GAIN_6_144V = 0x0,
	GAIN_4_096V = 0x1,
	GAIN_2_048V = 0x2,
	GAIN_1_024V = 0x3,
	GAIN_0_512V = 0x4,
	GAIN_0_256V = 0x5
};
}

namespace eADSRate {
enum eADSRate {
	RATE_128HZ = 0x0,
	RATE_250HZ = 0x1,
	RATE_490HZ = 0x2,
	RATE_920HZ = 0x3,
	RATE_1600HZ = 0x4,
	RATE_2400HZ = 0x5,
	RATE_3300HZ = 0x6
};
}

namespace eADSMUX {
enum eADSMUX {
	MUX_DIFF_P0_N1 = 0x0,
	MUX_DIFF_P0_N3 = 0x1,
	MUX_DIFF_P1_N3 = 0x2,
	MUX_DIFF_P2_N3 = 0x3,
	MUX_SINGLE_0 = 0x4,
	MUX_SINGLE_1 = 0x5,
	MUX_SINGLE_2 = 0x6,
	MUX_SINGLE_3 = 0x7,

};
}

class CADS1X15: public II2CDevice {

public:
	CADS1X15(I2C_HandleTypeDef *hi2c, eADSType::eADSType adsType,
			eADSMode::eADSMode adsMode, eADSGain::eADSGain adsGain,
			eADSRate::eADSRate adsRate, eADSMUX::eADSMUX adsMUX);
	virtual ~CADS1X15();

	uint16_t ReadADC(eADSMUX::eADSMUX mux);

	/** Interface **/
	ePeripheralError::ePeripheralError InitDevice();
	bool IsDeviceInitialized();
	int GetCurrentI2CAdr();
	bool IsDeviceDetected();

private:
	I2C_HandleTypeDef *_hi2c;

	ePeripheralError::ePeripheralError Configure();

	uint8_t _txData[3] = { 0 };
	uint8_t _rxData[2] = { 0 };

	uint8_t _adsType;
	uint8_t _gain;
	uint8_t _rate;
	uint8_t _mode;
	uint8_t _mux;

	bool _isDeviceInitialied;
	bool _isDeviceDetected;
	int _lastTimeMessured;
	int _detectedDeviceAdr;
	int _lastBrightnessReading;
};

#endif
