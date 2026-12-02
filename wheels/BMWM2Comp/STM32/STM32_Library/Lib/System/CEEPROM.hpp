/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef C_EEPROML_HPP
#define C_EEPROM_HPP

/**
 * -> STM32 -> Current Config Can MSG
 * -> MQTT ESP -> Config Change Request (event based)
 * -> STM32 checks current settings -> Saves changes when existing
 *
 * -> All ESPs wait with initialization until first config message from STM has received
 *
 *
 *
 * -> SHIFTLIGHT RPM MIN uint16
 * -> SHIFTLIGHT RPM MAX uint16
 * -> SHIFTLIGHT RPM FLASH uint16
 * -> SHIFTLIGHT Brightness uint8
 * -> SHIFTLIGHT Enable uint8
 * -> Shiftlight Speedtrap Enabled uint8
 *
 * -> TELEMETRY Enable Telemetry uint8
 * -> TELEMETRY Enable Speedtrap requests uint8
 *
 * -> DISPLAY Page uint8
 * -> DISPLAY Startup Page uint8
 * -> DISPLAY Speedtrap Enabled uint8
 * -> DISPLAY Enabled uint8
 */

#include "stm32g4xx_hal.h"

#define EEPROM_FLASH_BASE_ADDRESS 0x08031380
#define EEPROM_VIRTUAL_FLASH_SIZE ((uint32_t)(8*FLASH_PAGE_SIZE))  //refer to linker script
#define EEPROM_FLASH_END  ((uint32_t)(EEPROM_FLASH_BASE_ADDRESS + (((EEPROM_FLASH_PAGE_NUMBER +1) * FLASH_PAGE_SIZE))-1))
#define EEPROM_FLASH_BANK_NUMBER   FLASH_BANK_1
#define EEPROM_FLASH_PAGE_NUMBER   ((uint32_t)((EEPROM_VIRTUAL_FLASH_SIZE / FLASH_PAGE_SIZE)))

class CEEPROM {
public:
	static CEEPROM* Instance();

	template<typename T> T& Get(int idx, T &t) {
		// Copy the data from the flash to the buffer if not yet
		if (!_initialized) {
			InitData();
		}

		uint16_t offset = idx;
		uint8_t *_pointer = (uint8_t*) &t;

		for (uint16_t count = sizeof(T); count; --count, ++offset) {
			*_pointer++ = ReadBufferedByte(offset);
		}

		return t;
	}

	template<typename T> const T& Put(int idx, const T &t) {
		// Copy the data from the flash to the buffer if not yet
		if (!_initialized) {
			InitData();
		}

		uint16_t offset = idx;

		const uint8_t *_pointer = (const uint8_t*) &t;

		for (uint16_t count = sizeof(T); count; --count, ++offset) {
			WriteBufferedByte(offset, *_pointer++);
		}

		if (_commitASAP) {
			// Save the data from the buffer to the flash right away
			StoreDataToFlash();

			_dirtyBuffer = false;
			_validEEPROM = true;
		} else {
			// Delay saving the data from the buffer to the flash. Just flag and wait for commit() later
			_dirtyBuffer = true;
		}

		return t;
	}

	void Commit();

	void SetCommitASAP(bool isStoreASAPActive);

private:
	CEEPROM();

	static CEEPROM *_instance;

	void InitData();
	void StoreDataToFlash();
	uint8_t ReadBufferedByte(const uint32_t pos);
	void WriteBufferedByte(uint32_t pos, uint8_t value);

	uint32_t GetPage(uint32_t Addr);

	bool _initialized;
	bool _dirtyBuffer;
	bool _commitASAP;
	bool _validEEPROM;

	uint8_t _EEPROMBuffer[EEPROM_VIRTUAL_FLASH_SIZE - 1] __attribute__((aligned(8)))
	= { 0 };

};

#endif
