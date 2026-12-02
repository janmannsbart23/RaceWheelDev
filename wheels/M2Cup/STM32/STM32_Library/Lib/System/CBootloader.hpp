/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * CBootloader.h
 *
 *  Created on: 13.12.2021
 *      Author: Jan Lenz
 */

#ifndef LIB_SYSTEM_CBOOTLOADER_HPP_
#define LIB_SYSTEM_CBOOTLOADER_HPP_

#include "stm32g4xx_hal.h"

#define ADDR_FLASH_EEPROM_PAGE_0     ((uint32_t)0x08004000) /* Base @ of Page 0, 2 Kbytes */
#define ADDR_FLASH_EEPROM_PAGE_1     ((uint32_t)0x08004800) /* Base @ of Page 1, 2 Kbytes */

class CBootloader {
public:

	/**
	 * @brief  Vector base address configuration. It should no longer be at the start of
	 *         flash memory but moved forward because the first part of flash is
	 *         reserved for the bootloader. Note that this is already done by the
	 *         bootloader before starting this program. Unfortunately, function
	 *         SystemInit() overwrites this change again.
	 * @return none.
	 */
	static void VectorBaseConfig(void);

	static void GotoBootloader();

	static uint32_t GetPage(uint32_t Addr);
	static uint64_t GetBoloVersionMajor();
	static uint64_t GetBoloVersionMinor();
	static uint64_t GetBoloVersionBugfix();
	static bool WriteBoloID(uint64_t boloID);
};

#endif /* LIB_SYSTEM_CBOOTLOADER_HPP_ */
