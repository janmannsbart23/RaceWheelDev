/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#if defined(HAL_FDCAN_MODULE_ENABLED)

#pragma once

#include "CCANDefines.hpp"
#include "SCANMessage.hpp"
#include "INetworkDevice.hpp"

class CCANSTM32G4_impl;

class CCANSTM32G4 {
public:
	CCANSTM32G4(FDCAN_HandleTypeDef *hfdcan, INetworkDevice *networkDevice = NULL);
	virtual ~CCANSTM32G4();

	eCanError::eCanError GetControllerState();
	eCanError::eCanError SendMessage(SCANMessage *msg);
	eCanError::eCanError GetMessage(SCANMessage *msg);
	eCanError::eCanError TryGetMessage(SCANMessage *msg);

private:
	CCANSTM32G4_impl *_impl;
};

#endif
