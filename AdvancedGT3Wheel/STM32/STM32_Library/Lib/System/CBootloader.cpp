/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * CBootloader.cpp
 *
 *  Created on: 13.12.2021
 *      Author: Jan Lenz
 */

#include <Lib/System/CBootloader.hpp>

void CBootloader::VectorBaseConfig(void) {
	/* The constant array with vectors of the vector table is declared externally in the
	 * c-startup code.
	 */
	extern const unsigned long g_pfnVectors[];

	/* Remap the vector table to where the vector table is located for this program. */
	SCB->VTOR = (unsigned long) &g_pfnVectors[0];
}

uint32_t CBootloader::GetPage(uint32_t Addr) {
	return (Addr - FLASH_BASE) / FLASH_PAGE_SIZE;
}
uint64_t CBootloader::GetBoloVersionMajor() {
	uint64_t boloInfo = *(uint64_t*) ADDR_FLASH_EEPROM_PAGE_0;

	return ((boloInfo >> 16) & 0xFF);
}
uint64_t CBootloader::GetBoloVersionMinor() {
	uint64_t boloInfo = *(uint64_t*) ADDR_FLASH_EEPROM_PAGE_0;

	return ((boloInfo >> 8) & 0xFF);
}
uint64_t CBootloader::GetBoloVersionBugfix() {
	uint64_t boloInfo = *(uint64_t*) ADDR_FLASH_EEPROM_PAGE_0;

	return ((boloInfo) & 0xFF);
}
bool CBootloader::WriteBoloID(uint64_t boloID) {
	HAL_FLASH_Unlock();

	__HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_OPTVERR);
	FLASH_EraseInitTypeDef EraseInitStruct;

	EraseInitStruct.TypeErase = FLASH_TYPEERASE_PAGES;

	EraseInitStruct.Page = GetPage(ADDR_FLASH_EEPROM_PAGE_1);

	EraseInitStruct.NbPages = 1;

	uint32_t PageError = 0;

	if (HAL_FLASHEx_Erase(&EraseInitStruct, &PageError) != HAL_OK) {
		return false;
	}

	if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD,
	ADDR_FLASH_EEPROM_PAGE_1, (uint64_t) boloID) != HAL_OK) {
		return false;
	}

	HAL_FLASH_Lock();

	return true;
}

void CBootloader::GotoBootloader() {
	NVIC_SystemReset();
}
