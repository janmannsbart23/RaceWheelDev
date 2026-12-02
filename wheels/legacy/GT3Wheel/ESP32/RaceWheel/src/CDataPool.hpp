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

enum eCharData
{
  MAC_1,
  MAC_2,
  MAC_3,
  MAC_4,
  MAC_5,
  MAC_6,
  lastChar
};

enum eBoolData
{
  LIMITER,
  FLAG_BLACK,
  FLAG_BLUE,
  FLAG_CHECKERED,
  FLAG_GREEN,
  FLAG_WHITE,
  FLAG_YELLOW,
  ABS_ACTIVE,
  TC_ACTIVE,
  IS_BT_CONNECTED,
  IS_WS_CONNECTED,
  IS_FW_UPDATE_MODE_ACTIVE,
  lastBool
};

enum eIntData
{
  ABS_LEVEL,
  TC_LEVEL,
  RPM,
  SPEED,
  SYSTEM_WIFI_STATE,
  GEAR,
  lastInt
};

enum eFloatData
{
  lastFloat
};

enum eDoubleData
{
  lastDouble
};

enum eLongData
{
  ESP_NOW_MSG_CNT,
  lastLong
};

class CDataPool
{
public:
  static CDataPool *Instance();

  void SetData(eCharData data, char value);
  char GetData(eCharData data);

  void SetData(eBoolData data, bool value);
  bool GetData(eBoolData data);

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
  bool _boolData[MAX_DATA_BOOLS];
  unsigned long long _longData[MAX_DATA_LONG];
};

#endif
