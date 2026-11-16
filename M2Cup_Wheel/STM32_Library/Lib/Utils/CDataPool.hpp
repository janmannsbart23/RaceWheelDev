/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef C_DATAPOOL_HPP
#define C_DATAPOOL_HPP

#define MAX_DATA_CHARS lastChar
#define MAX_DATA_INTS lastInt
#define MAX_DATA_FLOATS lastFloat
#define MAX_DATA_DOUBLES lastDouble
#define MAX_DATA_LONG lastLong
#define MAX_DATA_BOOLS lastBool

namespace eSystemOperationState {
enum eSystemOperationState {
	INIT = 0,
	NORMAL = 1,
	CONFIGURATION = 2,
	REQUESTING_SLEEP = 3,
	READY_TO_SLEEP = 4
};
}

enum eCharData {
	CUSTOM_AMBIENTLIGHT_STRIP1_IS_ANIMATION_ONGOING,
	CUSTOM_AMBIENTLIGHT_STRIP2_IS_ANIMATION_ONGOING,
	CUSTOM_AMBIENTLIGHT_STRIP3_IS_ANIMATION_ONGOING,
	CUSTOM_AMBIENTLIGHT_STRIP4_IS_ANIMATION_ONGOING,
	CUSTOM_AMBIENTLIGHT_STRIP5_IS_ANIMATION_ONGOING,
	CUSTOM_AMBIENTLIGHT_STRIP6_IS_ANIMATION_ONGOING,
	STRIP1_REQUESTED_ANIMATION,
	STRIP1_REQUESTED_BRIGHTNESS,
	STRIP1_REQUESTED_COLOR_R,
	STRIP1_REQUESTED_COLOR_G,
	STRIP1_REQUESTED_COLOR_B,
	STRIP1_NEW_REQUEST_RECEIVED,
	STRIP2_REQUESTED_ANIMATION,
	STRIP2_REQUESTED_BRIGHTNESS,
	STRIP2_REQUESTED_COLOR_R,
	STRIP2_REQUESTED_COLOR_G,
	STRIP2_REQUESTED_COLOR_B,
	STRIP2_NEW_REQUEST_RECEIVED,
	STRIP3_REQUESTED_ANIMATION,
	STRIP3_REQUESTED_BRIGHTNESS,
	STRIP3_REQUESTED_COLOR_R,
	STRIP3_REQUESTED_COLOR_G,
	STRIP3_REQUESTED_COLOR_B,
	STRIP3_NEW_REQUEST_RECEIVED,
	lastChar
};

enum eIntData {
	lastInt
};

enum eFloatData {
	lastFloat
};

enum eDoubleData {
	lastDouble
};

enum eLongData {
	lastLong
};

class CDataPool {
public:
	static CDataPool* Instance();

	void SetData(eCharData data, char value);
	char GetData(eCharData data);

	void SetData(eIntData data, int value);
	int GetData(eIntData data);

	void SetData(eFloatData data, float value);
	float GetData(eFloatData data);

	void SetData(eDoubleData data, double value);
	double GetData(eDoubleData data);

	void SetData(eLongData data, unsigned long long value);
	unsigned long GetData(eLongData data);

private:
	CDataPool();

	static CDataPool *_instance;

	double _doubleData[MAX_DATA_DOUBLES];
	float _floatData[MAX_DATA_FLOATS];
	unsigned int _intData[MAX_DATA_INTS];
	char _charData[MAX_DATA_CHARS];
	unsigned long long _longData[MAX_DATA_LONG];
};

#endif
