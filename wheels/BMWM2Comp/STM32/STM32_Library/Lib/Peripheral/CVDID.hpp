/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED

#pragma once

#include "stm32g4xx_hal.h"
#include "II2CDevice.hpp"
#include <Lib/Utils/CDataPool.hpp>

#define DEFAULT_VDID_I2C_ADR 0x44


namespace eDisplayOperationMode{
enum eDisplayOperationMode{
	DISPLAY_OFF = 0x00,
	DISPLAY_ON = 0x01,
	UPDATE = 0xFF
};
}

class CVDID: public II2CDevice {

public:
	CVDID(I2C_HandleTypeDef *hi2c);
	virtual ~CVDID();

	void WriteOperationMode(eDisplayOperationMode::eDisplayOperationMode mode);
	void WriteGenericData(int id, int i);
	void WriteGenericData(int id, char c);
	void WriteGenericData(int id, float f);

	/** Interface **/
	ePeripheralError::ePeripheralError InitDevice();
	bool IsDeviceInitialized();
	int GetCurrentI2CAdr();
	bool IsDeviceDetected();

private:
	I2C_HandleTypeDef *_hi2c;

	uint8_t _txData[64] = { 0 };
	uint8_t _rxData[5] = { 0 };

	bool _isDeviceInitialied;
	bool _isDeviceDetected;
	int _detectedDeviceAdr;

};

#endif
