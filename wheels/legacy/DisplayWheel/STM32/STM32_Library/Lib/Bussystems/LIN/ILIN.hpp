/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef ZEROLIB_INC_BUSSYSTEMS_ICANDEVICE_HPP_
#define ZEROLIB_INC_BUSSYSTEMS_ICANDEVICE_HPP_


#ifdef STM32F3XX
#include "stm32f3xx_hal.h"
#endif
#ifdef STM32G4XX
#include "stm32g4xx_hal.h"
#endif
#ifdef STM32H7XX
#include "stm32h7xx_hal.h"
#endif

#if defined(HAL_FDCAN_MODULE_ENABLED) || defined(HAL_CAN_MODULE_ENABLED)

#include <Inc/Peripheral/IPeripheral.hpp>
#include <Inc/Bussystems/SCANMessage.hpp>

class ICANDevice: public IPeripheral {
public:
	virtual ePeripheralType::ePeripheralType GetPeripheralType() {
		return ePeripheralType::CAN_DEVICE;
	}
	;

	virtual ePeripheralError::ePeripheralError InitDevice() = 0;
	virtual bool IsDeviceInitialized() = 0;
	virtual int GetCurrentI2CAdr() = 0;
	virtual bool IsDeviceDetected() = 0;

	SCANMessage InitCANMessage(unsigned int paramID, unsigned char paramDLC, bool paramIsFD, bool paramBRS)
	{
		SCANMessage returnMSg;

		returnMSg.brs = paramBRS;
		returnMSg.dlc = paramDLC;
		returnMSg.extendedID = (paramID > 0x7FF) ? true : false;
		returnMSg.id = paramID;
		returnMSg.isFD = paramIsFD;
	}


#ifdef STM32F3XX
	CAN_TxHeaderTypeDef InitCANMessage(unsigned int paramID, unsigned char paramDLC)
	{
		CAN_TxHeaderTypeDef returnMsg;

		returnMsg.StdId = paramID;
		returnMsg.ExtId = paramID;
		returnMsg.RTR = CAN_RTR_DATA;
		returnMsg.IDE = (paramID > 0x7FF) ? CAN_ID_EXT : CAN_ID_STD;
		returnMsg.DLC = paramDLC;
		returnMsg.TransmitGlobalTime = DISABLE;

	}
#endif
};


#endif

#endif /* ZEROLIB_INC_BUSSYSTEMS_ICANDEVICE_HPP_ */
