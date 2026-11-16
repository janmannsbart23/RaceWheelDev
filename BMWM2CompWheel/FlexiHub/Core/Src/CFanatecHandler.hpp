/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * CFanatecHandler.hpp
 *
 *  Created on: Jan 22, 2024
 *      Author: Jan Lenz
 */

#ifndef SRC_CFANATECHANDLER_HPP_
#define SRC_CFANATECHANDLER_HPP_

#include "stm32g4xx_hal.h"

#define SPI_BUFFER_SIZE 33

//uint8_t encoder_plus = 0b00000001;
//uint8_t encoder_less = 0b11111111;

struct sSPIComIn {
	union {
		struct {
			uint8_t header;
			uint8_t id;
			uint8_t disp[3];
			//uint16_t leds;
			uint8_t leds1;
			uint8_t leds2;
			uint8_t rumble[2];

			uint8_t nothing[23];
			uint8_t crc;
		};
		uint8_t raw[SPI_BUFFER_SIZE]= {0};
	};
};

struct sSPIComOut {
	union {
		struct {
			uint8_t header;
			uint8_t id;
			uint8_t buttons[3];
			uint8_t axisX;
			uint8_t axisY;
			int8_t encoder;
			uint8_t btnHub[2];
			uint8_t btnPS[2];

			uint8_t garbage[19];
			uint8_t fwvers;
			uint8_t crc;
		};
		uint8_t raw[SPI_BUFFER_SIZE]= {0};
	};
};

class CFanatecHandler {
public:
	CFanatecHandler(uint8_t header,
	uint8_t id);
	virtual ~CFanatecHandler();

	void CalcOutgoingCRC();
	uint8_t GetBufferSize();

	sSPIComIn fanatecDataIn;
	sSPIComOut fanatecDataOut;

private:

	uint8_t CRC8(const uint8_t *buf, uint8_t length);
};

#endif /* SRC_CFANATECHANDLER_HPP_ */
