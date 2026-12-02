/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once
#include <Arduino.h>
#include "ITask.hpp"
#include "queue"
#include "CImpulsEncoder.hpp"
#include "C4BitEncoder.hpp"
#include "CMPSMode.hpp"

#include <BleGamepad.h>
#include <FastLED.h>
#include <U8g2lib.h>

#define NUM_LEDS 51
#define NUM_BUTTONS 56
#define BT_DEVICE_NAME "RaceWheel2"
// ################################ custom namespace/enums
namespace eSystemSMS
{
  enum eSystemSMS
  {
    BOOTING,
    WAITING_BT,
    OPERATIONAL,
  };
}

namespace eComponent
{
  enum eComponent
  {
    JOY1 = 4,
    JOY2 = 5,
    ROT1 = 0,
    ROT2 = 1,
    ROT3 = 3,
    ROT4 = 2,
  };
}

namespace eBTSMS
{
  enum eBTSMS
  {
    INIT,
    WAITING_FOR_CONNECTION,
    CONNECTED,
  };
}

namespace eWirelessSMS
{
  enum eWirelessSMS
  {
    INIT,
    WAITING_FOR_CONNECTION,
    CONNECTED,
    UPDATE,
  };
}

namespace eMultiSwitch
{
  enum eMultiSwitch
  {
    TC = 0,
    ABS = 1,
    BBAL = 2,
    MAP = 3,
    DASHBOARD = 4,
    WIPER = 5,
    LIGHTS = 6,
    VIEW = 7,
    VOLUME = 8,
    BRIGHTNESS = 9,
    LOWER_LEFT_ROTARY_COLOR_SETTINGS = 10,
    LOWER_RIGHT_ROTARY_COLOR_SETTINGS = 11,
    LEFT_JOYSTICK_COLOR_SETTINGS = 12,
    RIGHT_JOYSTICK_COLOR_SETTINGS = 13,
    FIRMWARE_UPDATE = 14,
    ESP_NOW = 15,
    SYSTEM_STATE = 0xF0,
    DEBUG = 0xF1,
    WIFI_STATE = 0xF2,
    NOT_SET = 0xFD,
    UNKNOWN = 0xFE,
    TELEMETRY = 0xFF
  };
}

namespace eInputs
{
  enum eInputs
  {
    BTN1 = 0,
    BTN2 = 1,
    BTN3 = 2,
    BTN4 = 3,
    BTN5 = 4,
    BTN6 = 5,
    BTN7 = 6,
    BTN8 = 7,
    BTN9 = 8,
    BTN10 = 9,
    BTN11 = 10,
    BTN12 = 11,
    ROT1_DIG1 = 12,
    ROT1_DIG2 = 13,
    ROT1_DIG4 = 14,
    ROT1_DIG8 = 15,
    ROT2_DIG1 = 16,
    ROT2_DIG2 = 17,
    ROT2_DIG4 = 18,
    ROT2_DIG8 = 19,
    ROT3_DIG1 = 20,
    ROT3_DIG2 = 21,
    ROT3_DIG4 = 22,
    ROT3_DIG8 = 23,
    ROT4_DIG1 = 24,
    ROT4_DIG2 = 25,
    ROT4_DIG4 = 26,
    ROT4_DIG8 = 27,
    ROT5_DIG1 = 28,
    ROT5_DIG2 = 29,
    ROT5_DIG4 = 30,
    ROT5_DIG8 = 31,
    ROT6_DIG1 = 32,
    ROT6_DIG2 = 33,
    ROT6_DIG4 = 34,
    ROT6_DIG8 = 35,
    JOY1_PUSH = 36,
    JOY1_UP = 37,
    JOY1_RIGHT = 38,
    JOY1_DOWN = 39,
    JOY1_LEFT = 40,
    JOY2_PUSH = 41,
    JOY2_UP = 42,
    JOY2_RIGHT = 43,
    JOY2_DOWN = 44,
    JOY2_LEFT = 45,
    SHIFTER_L1 = 46,
    SHIFTER_L2 = 47,
    SHIFTER_R1 = 48,
    SHIFTER_R2 = 49,
  };
}

class CWheelHandlerTask : public ITask
{

public:
  CWheelHandlerTask();
  virtual ~CWheelHandlerTask();

  void StartTask();

private:
  void Task();
  static void StartTaskImpl(void *_this);

  void RunFlagSM();
  void RunRPMSM();
  void RunStatusLEDSM();
  void HandleRotaryColor(uint8_t colorID);
  void HandleEncoderTick(int joystickBtn1, int joystickBtn2, int oldEncoderPos, int newEncoderPos);
  void RunSM(bool checkButtons);
  int CollectUARTDataAndParse();
  void HandleStaticBLEGamepadButtons();
  void StoreData();
  bool IsModeActiveForGivenTime(unsigned long timeInMillis);
  bool IsFWUpdateModeActiveForGivenTime(unsigned long timeInMillis);
  void DrawInactiveScreen();
  void StartupAnimation();
  bool HandleMPS(bool wasModeSwitchedRightBefore, CMPSMode *mode);
  void SetComponentColor(eComponent::eComponent component, eSwitchRotaryColor::eSwitchRotaryColor color, uint8_t brightness);
  uint32_t ConvertColorID(eSwitchRotaryColor::eSwitchRotaryColor color);

  BleGamepad *_bleGamepad;
  CRGB _leds[NUM_LEDS];
  U8G2_SH1106_128X64_NONAME_1_HW_I2C *_u8g2;

  unsigned long _timeModeWasShown;
  unsigned long _timeModeWasSwitched;
  unsigned long _timeFWUpdateModeWasSwitched;
  bool _isModeStillShown;
  bool _isModeSwitched;
  int _lastGearState;
  unsigned long _lastTimeGearChanged;
  int inFWUpdateModeCnt;

  eSystemSMS::eSystemSMS _currentDisplaySMS;

  eMultiSwitch::eMultiSwitch _lastSwitchPostion;
  eMultiSwitch::eMultiSwitch _currentSwitchPos;

  bool _currentButtonStates[NUM_BUTTONS] = {0};
  uint8_t _encoders[6] = {0};
  uint8_t _oldEncoderPosition[6] = {0};
  uint8_t _positionSwitch[2] = {0};
  uint8_t _lastCntOfParsedInputs;

  CMPSMode *_mpsModes[15];
  eSwitchRotaryColor::eSwitchRotaryColor _currentComponentColors[6] = {eSwitchRotaryColor::OFF};
  eSwitchRotaryColor::eSwitchRotaryColor _lastComponentColors[6] = {eSwitchRotaryColor::OFF};

  CImpulsEncoder *_thumbLeftEncoder;
  CImpulsEncoder *_thumbRightEncoder;
  CImpulsEncoder *_topLeftEncoder;
  CImpulsEncoder *_topRightEncoder;
  C4BitEncoder *_bottomLeftEncoder;
  C4BitEncoder *_bottomRightEncoder;
};
