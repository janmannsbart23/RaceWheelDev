/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include <Lib/System/CEEPROMManager.hpp>
#include <Lib/System/CEEPROM.hpp>

#include <cstring>

CEEPROMManager *CEEPROMManager::_instance = 0;

CEEPROMManager::CEEPROMManager() {

	uint16_t eepromDataID = 0;

	CEEPROM::Instance()->SetCommitASAP(false);

	for (int i = 0; i < ePersistantDataID::lastInteger; i++) {
		eepromStorageMap[i] = eepromDataID;
		eepromDataID += sizeof(int);
	}

	for (int i = 0; i < ePersistantDataID::lastChar; i++) {
		eepromStorageMap[ePersistantDataID::lastInteger + i] = eepromDataID;
		eepromDataID += sizeof(char);
	}

	for (int i = 0; i < ePersistantDataID::lastFloat; i++) {
		eepromStorageMap[ePersistantDataID::lastInteger
				+ ePersistantDataID::lastChar + i] = eepromDataID;
		eepromDataID += sizeof(float);
	}
}

void CEEPROMManager::Commit() {
	CEEPROM::Instance()->Commit();
}

void CEEPROMManager::SetData(ePersistantDataID::eCharData data, char value) {
	CEEPROM::Instance()->Put(
			eepromStorageMap[ePersistantDataID::lastInteger + data], value);
}

char CEEPROMManager::GetData(ePersistantDataID::eCharData data) {
	char tmpData;
	CEEPROM::Instance()->Get(
			eepromStorageMap[ePersistantDataID::lastInteger + data], tmpData);
	return tmpData;
}

void CEEPROMManager::SetData(ePersistantDataID::eIntegerData data, int value) {
	CEEPROM::Instance()->Put(eepromStorageMap[data], value);
}

int CEEPROMManager::GetData(ePersistantDataID::eIntegerData data) {
	int tempData;
	CEEPROM::Instance()->Get(eepromStorageMap[data], tempData);
	return tempData;
}

void CEEPROMManager::SetData(ePersistantDataID::eFloatData data, float value) {
	CEEPROM::Instance()->Put(
			eepromStorageMap[ePersistantDataID::lastInteger
					+ ePersistantDataID::lastChar + data], value);
}

float CEEPROMManager::GetData(ePersistantDataID::eFloatData data) {
	float tempData;
	CEEPROM::Instance()->Get(
			eepromStorageMap[ePersistantDataID::lastInteger
					+ ePersistantDataID::lastChar + data], tempData);
	return tempData;

}

CEEPROMManager* CEEPROMManager::Instance() {
	if (!_instance) {
		_instance = new CEEPROMManager();
	}
	return _instance;
}
