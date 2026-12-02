/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef ZEROLIB_INC_BUSSYSTEMS_ILINDEVICE_HPP_
#define ZEROLIB_INC_BUSSYSTEMS_ILINDEVICE_HPP_


#ifdef STM32F3XX
#include "stm32f3xx_hal.h"
#endif
#ifdef STM32G4XX
#include "stm32g4xx_hal.h"
#endif
#ifdef STM32H7XX
#include "stm32h7xx_hal.h"
#endif

#if defined(HAL_UART_MODULE_ENABLED) || defined(HAL_USART_MODULE_ENABLED)

#include <Inc/Peripheral/IPeripheral.hpp>
#include <Inc/Bussystems/SLINMessage.hpp>

class ILINDevice: public IPeripheral {
public:
	virtual ePeripheralType::ePeripheralType GetPeripheralType() {
		return ePeripheralType::LIN_DEVICE;
	}
	;

//	virtual ePeripheralError::ePeripheralError InitDevice() = 0;
//	virtual bool IsDeviceInitialized() = 0;
//	virtual int GetCurrentI2CAdr() = 0;
//	virtual bool IsDeviceDetected() = 0;


	SLINMessage InitLINMessage(int id, unsigned char dlc, bool EnhancedChksum){
		SLINMessage retLINMsg;
		retLINMsg.id = id;
		retLINMsg.dlc = dlc;
		retLINMsg.isEnhancedChksum = EnhancedChksum;

		return retLINMsg;
	}
};


#endif

#endif /* ZEROLIB_INC_BUSSYSTEMS_ILINDEVICE_HPP_ */
