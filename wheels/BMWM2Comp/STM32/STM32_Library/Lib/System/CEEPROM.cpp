/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include <Lib/System/CEEPROM.hpp>

#include <cstring>

CEEPROM *CEEPROM::_instance = 0;

CEEPROM::CEEPROM() {
	InitData();
	_initialized = true;
}

CEEPROM* CEEPROM::Instance() {
	if (!_instance) {
		_instance = new CEEPROM();
	}
	return _instance;
}

void CEEPROM::SetCommitASAP(bool isStoreASAPActive) {
	_commitASAP = isStoreASAPActive;
}

uint8_t CEEPROM::ReadBufferedByte(const uint32_t pos) {
	return _EEPROMBuffer[pos];
}

void CEEPROM::WriteBufferedByte(uint32_t pos, uint8_t value) {
	_EEPROMBuffer[pos] = value;
}

void CEEPROM::Commit() {
	if (!_initialized)
		InitData();

	if (_dirtyBuffer) {
		// Save the data from the buffer to the flash
		StoreDataToFlash();

		_dirtyBuffer = false;
		_validEEPROM = true;
	}
}

void CEEPROM::InitData() {
	memcpy(_EEPROMBuffer, (uint8_t*) (EEPROM_FLASH_BASE_ADDRESS),
			EEPROM_VIRTUAL_FLASH_SIZE - 1);
}

uint32_t CEEPROM::GetPage(uint32_t Addr) {
	return (Addr - FLASH_BASE) / FLASH_PAGE_SIZE;
}

void CEEPROM::StoreDataToFlash() {
	FLASH_EraseInitTypeDef EraseInitStruct;
	uint32_t offset = 0;
	uint32_t address = EEPROM_FLASH_BASE_ADDRESS;
	//todo check this variable
	uint32_t address_end = EEPROM_FLASH_END;

	uint32_t pageError = 0;
	uint64_t data = 0;

	/* ERASING page */
	EraseInitStruct.TypeErase = FLASH_TYPEERASE_PAGES;
	EraseInitStruct.Banks = EEPROM_FLASH_BANK_NUMBER;
	EraseInitStruct.Page = GetPage(EEPROM_FLASH_BASE_ADDRESS);
	EraseInitStruct.NbPages = EEPROM_FLASH_PAGE_NUMBER;

	if (HAL_FLASH_Unlock() == HAL_OK) {
		__HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);

		if (HAL_FLASHEx_Erase(&EraseInitStruct, &pageError) == HAL_OK) {
			while (address <= address_end) {

				data = *((uint64_t*) ((uint8_t*) _EEPROMBuffer + offset));

				if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, address,
						data) == HAL_OK) {
					address += 8;
					offset += 8;
				} else {
					address = address_end + 1;
				}
			}
		}
		HAL_FLASH_Lock();
	}
}
