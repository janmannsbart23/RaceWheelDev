/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CDataPool.hpp"

#if __has_include("cmsis_os.h") && __has_include(<cmsis_os.h>)
#include "cmsis_os.h"
#include <cstring>
#endif

static osSemaphoreId floatGuard;
const osSemaphoreDef_t floatGuard_attributes = { .name = "floatGuard" };

static osSemaphoreId charGuard;
const osSemaphoreDef_t charGuard_attributes = { .name = "charGuard" };

static osSemaphoreId intGuard;
const osSemaphoreDef_t intGuard_attributes = { .name = "intGuard" };

static osSemaphoreId doubleGuard;
const osSemaphoreDef_t doubleGuard_attributes = { .name = "doubleGuard" };

static osSemaphoreId longGuard;
const osSemaphoreDef_t longGuard_attributes = { .name = "longGuard" };

CDataPool *CDataPool::_instance = 0;

CDataPool::CDataPool() {

	floatGuard = osSemaphoreNew(1, 1, &floatGuard_attributes);

	charGuard = osSemaphoreNew(1, 1, &charGuard_attributes);
	intGuard = osSemaphoreNew(1, 1, &intGuard_attributes);
	doubleGuard = osSemaphoreNew(1, 1, &doubleGuard_attributes);
	longGuard = osSemaphoreNew(1, 1, &longGuard_attributes);

	memset(_floatData, 0x0, sizeof(float) * MAX_DATA_FLOATS);
	memset(_charData, 0x0, sizeof(char) * MAX_DATA_CHARS);
	memset(_intData, 0x0, sizeof(int) * MAX_DATA_INTS);
	memset(_doubleData, 0x0, sizeof(unsigned int) * MAX_DATA_DOUBLES);
	memset(_longData, 0x0, sizeof(unsigned long long) * MAX_DATA_LONG);
}

CDataPool* CDataPool::Instance() {
	if (!_instance) {
		_instance = new CDataPool();
	}
	return _instance;
}

void CDataPool::SetData(eCharData data, char value) {
	osSemaphoreAcquire(charGuard, osWaitForever);
	_charData[data] = value;
	osSemaphoreRelease(charGuard);
}

char CDataPool::GetData(eCharData data) {
	osSemaphoreAcquire(charGuard, osWaitForever);
	char tmp = _charData[data];
	osSemaphoreRelease(charGuard);
	return tmp;
}

void CDataPool::SetData(eIntData data, int value) {
	osSemaphoreAcquire(intGuard, osWaitForever);
	_intData[data] = value;
	osSemaphoreRelease(intGuard);
}

int CDataPool::GetData(eIntData data) {
	osSemaphoreAcquire(intGuard, osWaitForever);
	int tmp = _intData[data];
	osSemaphoreRelease(intGuard);
	return tmp;
}

void CDataPool::SetData(eFloatData data, float value) {
	osSemaphoreAcquire(floatGuard, osWaitForever);
	_floatData[data] = value;
	osSemaphoreRelease(floatGuard);
}

float CDataPool::GetData(eFloatData data) {
	osSemaphoreAcquire(floatGuard, osWaitForever);
	float tmp = _floatData[data];
	osSemaphoreRelease(floatGuard);
	return tmp;
}

void CDataPool::SetData(eDoubleData data, double value) {
	osSemaphoreAcquire(doubleGuard, osWaitForever);
	_doubleData[data] = value;
	osSemaphoreRelease(doubleGuard);
}

double CDataPool::GetData(eDoubleData data) {
	osSemaphoreAcquire(doubleGuard, osWaitForever);
	double tmp = _doubleData[data];
	osSemaphoreRelease(doubleGuard);
	return tmp;
}

void CDataPool::SetData(eLongData data, unsigned long long value) {
	osSemaphoreAcquire(longGuard, osWaitForever);
	_longData[data] = value;
	osSemaphoreRelease(longGuard);
}

unsigned long CDataPool::GetData(eLongData data) {
	osSemaphoreAcquire(longGuard, osWaitForever);
	long tmp = _longData[data];
	osSemaphoreRelease(longGuard);
	return tmp;
}
