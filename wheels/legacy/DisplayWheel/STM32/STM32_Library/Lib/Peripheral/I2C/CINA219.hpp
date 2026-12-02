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

#define DEFAULT_INA219_I2C_ADR 0x40

#define I2C_REGISTER_INA219_CONFIG 0x00
#define I2C_REGISTER_INA219_SHUNT_VOLTAGE 0x01
#define I2C_REGISTER_INA219_BUS_VOLTAGE 0x02
#define I2C_REGISTER_INA219_POWER 0x03
#define I2C_REGISTER_INA219_CURRENT 0x04
#define I2C_REGISTER_INA219_CALIBRATION 0x05

namespace eConfigBusVoltageRange {
enum eConfigBusVoltageRange {
	CONFIG_BVOLTAGERANGE_16V = (0x0000),  // 0-16V Range
	CONFIG_BVOLTAGERANGE_32V = (0x2000),  // 0-32V Range
};
}

namespace eConfigGain {
enum eConfigGain {
	CONFIG_GAIN_1_40MV = (0x0000),  // Gain 1, 40mV Range
	CONFIG_GAIN_2_80MV = (0x0800),  // Gain 2, 80mV Range
	CONFIG_GAIN_4_160MV = (0x1000),  // Gain 4, 160mV Range
	CONFIG_GAIN_8_320MV = (0x1800),  // Gain 8, 320mV Range
};
}

namespace eConfigBusADCResolution {
enum eConfigBusADCResolution {
	CONFIG_BADCRES_9BIT = (0x0000),  // 9-bit bus res = 0..511
	CONFIG_BADCRES_10BIT = (0x0080),  // 10-bit bus res = 0..1023
	CONFIG_BADCRES_11BIT = (0x0100),  // 11-bit bus res = 0..2047
	CONFIG_BADCRES_12BIT = (0x0180),  // 12-bit bus res = 0..4097
};
}

namespace eConfigShuntADCResolution {
enum eConfigShuntADCResolution {
	CONFIG_SADCRES_9BIT_1S_84US = (0x0000),  // 1 x 9-bit shunt sample
	CONFIG_SADCRES_10BIT_1S_148US = (0x0008),  // 1 x 10-bit shunt sample
	CONFIG_SADCRES_11BIT_1S_276US = (0x0010),  // 1 x 11-bit shunt sample
	CONFIG_SADCRES_12BIT_1S_532US = (0x0018),  // 1 x 12-bit shunt sample
	CONFIG_SADCRES_12BIT_2S_1060US = (0x0048), // 2 x 12-bit shunt samples averaged together
	CONFIG_SADCRES_12BIT_4S_2130US = (0x0050), // 4 x 12-bit shunt samples averaged together
	CONFIG_SADCRES_12BIT_8S_4260US = (0x0058), // 8 x 12-bit shunt samples averaged together
	CONFIG_SADCRES_12BIT_16S_8510US = (0x0060), // 16 x 12-bit shunt samples averaged together
	CONFIG_SADCRES_12BIT_32S_17MS = (0x0068), // 32 x 12-bit shunt samples averaged together
	CONFIG_SADCRES_12BIT_64S_34MS = (0x0070), // 64 x 12-bit shunt samples averaged together
	CONFIG_SADCRES_12BIT_128S_69MS = (0x0078), // 128 x 12-bit shunt samples averaged together
};
}

namespace eConfigMode {
enum eConfigMode {
	CONFIG_MODE_POWERDOWN = (0x0000),
	CONFIG_MODE_SVOLT_TRIGGERED = (0x0001),
	CONFIG_MODE_BVOLT_TRIGGERED = (0x0002),
	CONFIG_MODE_SANDBVOLT_TRIGGERED = (0x0003),
	CONFIG_MODE_ADCOFF = (0x0004),
	CONFIG_MODE_SVOLT_CONTINUOUS = (0x0005),
	CONFIG_MODE_BVOLT_CONTINUOUS = (0x0006),
	CONFIG_MODE_SANDBVOLT_CONTINUOUS = (0x0007),
};
}

class CINA219: public II2CDevice {

public:
	CINA219(I2C_HandleTypeDef *hi2c, int customDeviceID);
	virtual ~CINA219();

	float GetBusVoltage(void);
	float GetShuntVoltage(void);
	float GetCurrent(void);
	float GetPower(void);

	/** Interface **/
	ePeripheralError::ePeripheralError InitDevice();
	bool IsDeviceInitialized();
	int GetCurrentI2CAdr();
	bool IsDeviceDetected();

private:
	I2C_HandleTypeDef *_hi2c;

	uint8_t _txData[3] = { 0 };
	uint8_t _rxData[3] = { 0 };

	uint32_t _calValue;
	float _currentDivider_mA;
	float _powerMultiplier_mW;

	int _customDeviceID;
	bool _isDeviceInitialied;
	bool _isDeviceDetected;
	int _lastTimeMessured;
	int _detectedDeviceAdr;
	int _lastBrightnessReading;
};

#endif
