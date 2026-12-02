/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_SPI_MODULE_ENABLED

#pragma once

#include "IPeripheral.hpp"

class II2CDevice: public IPeripheral {
public:
	virtual ePeripheralType::ePeripheralType GetPeripheralType() {
		return ePeripheralType::SPI_DEVICE;
	}
	;

	virtual ePeripheralError::ePeripheralError InitDevice() = 0;
	virtual bool IsDeviceInitialized() = 0;
	virtual int GetCurrentI2CAdr() = 0;
	virtual bool IsDeviceDetected() = 0;

	virtual bool CheckDeviceAvailable(SPI_HandleTypeDef* hspi, int deviceAdr);
};

#endif
