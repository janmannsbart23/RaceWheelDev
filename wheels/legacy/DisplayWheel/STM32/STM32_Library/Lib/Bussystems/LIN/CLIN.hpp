/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef ZEROLIB_INC_BUSSYSTEMS_CLIN_HPP_
#define ZEROLIB_INC_BUSSYSTEMS_CLIN_HPP_


#include "stm32g4xx_hal.h"

#include "SLINMessage.hpp"
#include "CLINDefines.hpp"
#include <functional>

#ifdef HAL_UART_MODULE_ENABLED

class CLIN
{
public:

	CLIN(UART_HandleTypeDef *uartHandle, std::function<void(SLINMessage *msg)> callback);
	~CLIN();

	eLINError::eLINError 	InitLINMessage(SLINMessage *paramLINMsg, int id, unsigned char dlc, bool EnhancedChksum);
	eLINError::eLINError 	sendLinMessage (SLINMessage *msg);
	eLINError::eLINError 	sendLINRequest (SLINMessage *msg);

	static void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart);

private:
	static CLIN* _instance;
	std::function<void(SLINMessage *msg)> _callback = nullptr;
	uint8_t _interruptDataBuffer[12] = { 0 };
	unsigned char addrParity(unsigned char addr);
	unsigned char dataChecksum(const unsigned char* message, unsigned char nBytes, unsigned short sum);
	UART_HandleTypeDef *_uartHandle;
};

#endif // HAL_UART_MODULE_ENABLED

#endif /* ZEROLIB_INC_BUSSYSTEMS_CLIN_HPP_ */
