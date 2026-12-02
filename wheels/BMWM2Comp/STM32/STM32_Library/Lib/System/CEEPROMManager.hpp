/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef C_CEEPROMManager_HPP
#define C_CEEPROMManager_HPP
#include "vector"

#include "stm32g4xx_hal.h"

namespace ePersistantDataID {

enum eIntegerData {
	SHIFTLIGHT_RPM_MIN, SHIFTLIGHT_RPM_MAX, SHIFTLIGHT_RPM_FLASH,BOOT_CNT, lastInteger
};

enum eFloatData {
	lastFloat
};

enum eCharData {
	SHIFTLIGHT_BRIGHTNESS,
	SHIFTLIGHT_ENABLED,
	SHIFTLIGHT_DEMO_MODE,
	SPEEDTRAP_SHIFTLIGHT_ENABLE,
	TELEMETRY_ENABLE_TELEMETRY,
	SPEEDTRAP_DISPLAY_ENABLE,
	VENTDISPLAY_ENABLE,
	VENTDISPLAY_PAGE,
	VENTDISPLAY_STARTUP_PAGE,
	SHIFTLIGHT_M_MODE,
	SHIFTLIGHT_OIL_TEMP,
	lastChar
};
}

class CEEPROMManager {
public:
	static CEEPROMManager* Instance();

	void SetData(ePersistantDataID::eCharData data, char value);
	char GetData(ePersistantDataID::eCharData data);

	void SetData(ePersistantDataID::eIntegerData data, int value);
	int GetData(ePersistantDataID::eIntegerData data);

	void SetData(ePersistantDataID::eFloatData data, float value);
	float GetData(ePersistantDataID::eFloatData data);

	void Commit();

private:
	CEEPROMManager();

	static CEEPROMManager *_instance;

	uint16_t eepromStorageMap[ePersistantDataID::lastInteger
			+ ePersistantDataID::lastChar + ePersistantDataID::lastFloat];
};

#endif
