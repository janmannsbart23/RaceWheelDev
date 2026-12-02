/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#include "stm32g4xx_hal.h"
#include "INetworkDevice.hpp"

class CTJA1043: public INetworkDevice {
public:
	CTJA1043(GPIO_TypeDef *nstbPort, uint16_t nstbPin,
			GPIO_TypeDef *enPort, uint16_t enPin);
	~CTJA1043();

	int SetToNormal();
	int SetToSleep();
	int GetNetworkDeviceType();

private:
	GPIO_TypeDef *_nstbPort;
	uint16_t _nstbPin;

	GPIO_TypeDef *_enPort;
	uint16_t _enPin;
};
