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

#define DEFAULT_RCB_I2C_ADR 0x66

namespace eRelaisOperation {
enum eRelaisOperation {
	SHORT_CONNECT = 0x00,
	LONG_CONNECT = 0x01,
	FORCE_OPEN_RELAIS = 0x02,
	FORCE_CLOSE_RELAIS = 0x03
};
}

class CRCB: public II2CDevice {

public:
	CRCB(I2C_HandleTypeDef *hi2c);
	virtual ~CRCB();

	void WriteOperationMode(eRelaisOperation::eRelaisOperation mode);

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
