/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CWheelHandlerTask.hpp"
#include <Arduino.h>
#include <vector>
#include <HardwareSerial.h>
#include <StringTokenizer.h>
#include <Wire.h>

#include "CDataPool.hpp"

// OLED screen SH1106 display
#define PIN_SDA 8
#define PIN_SCL 9
#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels

#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

// WS1281B Pin
#define DATA_PIN 48

// UART to STM PIN definitions
#define PIN_RX 18
#define PIN_TX 17

CWheelHandlerTask::CWheelHandlerTask()
{
    _lastSwitchPostion = eMultiSwitch::NOT_SET;
    _currentSwitchPos = eMultiSwitch::UNKNOWN;
    _currentDisplaySMS = eSystemSMS::BOOTING;
    _lastCntOfParsedInputs = 0;

    _timeModeWasShown = 0;
    _isModeStillShown = false;
    _isModeSwitched = false;
}

CWheelHandlerTask::~CWheelHandlerTask()
{
}

void CWheelHandlerTask::StartTask()
{
    xTaskCreatePinnedToCore(this->StartTaskImpl, "system", 12288, this, 1, NULL, 0);
}

void CWheelHandlerTask::RunFlagSM()
{

    if (CDataPool::Instance()->GetData(LIMITER))
    {
        _leds[9] = CRGB(0, 0, 32);
        _leds[10] = CRGB(32, 0, 0);
        _leds[11] = CRGB(0, 0, 32);

        _leds[12] = CRGB(0, 0, 32);
        _leds[13] = CRGB(32, 0, 0);
        _leds[14] = CRGB(0, 0, 32);
    }
    else if (CDataPool::Instance()->GetData(FLAG_YELLOW))
    {
        _leds[9] = CRGB(32, 32, 0);
        _leds[10] = CRGB(32, 32, 0);
        _leds[11] = CRGB(32, 32, 0);

        _leds[12] = CRGB(32, 32, 0);
        _leds[13] = CRGB(32, 32, 0);
        _leds[14] = CRGB(32, 32, 0);
    }
    else if (CDataPool::Instance()->GetData(FLAG_BLUE))
    {
        _leds[9] = CRGB(0, 0, 32);
        _leds[10] = CRGB(0, 0, 32);
        _leds[11] = CRGB(0, 0, 32);

        _leds[12] = CRGB(0, 0, 32);
        _leds[13] = CRGB(0, 0, 32);
        _leds[14] = CRGB(0, 0, 32);
    }
    else if (CDataPool::Instance()->GetData(FLAG_GREEN))
    {
        _leds[9] = CRGB(0, 32, 0);
        _leds[10] = CRGB(0, 32, 0);
        _leds[11] = CRGB(0, 32, 0);

        _leds[12] = CRGB(0, 32, 0);
        _leds[13] = CRGB(0, 32, 0);
        _leds[14] = CRGB(0, 32, 0);
    }
    else if (CDataPool::Instance()->GetData(FLAG_WHITE))
    {
        _leds[9] = CRGB(32, 32, 32);
        _leds[10] = CRGB(32, 32, 32);
        _leds[11] = CRGB(32, 32, 32);

        _leds[12] = CRGB(32, 32, 32);
        _leds[13] = CRGB(32, 32, 32);
        _leds[14] = CRGB(32, 32, 32);
    }
    else if (CDataPool::Instance()->GetData(FLAG_BLACK))
    {
        _leds[9] = CRGB(32, 32, 32);
        _leds[10] = CRGB(32, 32, 32);
        _leds[11] = CRGB(32, 32, 32);

        _leds[12] = CRGB(32, 32, 32);
        _leds[13] = CRGB(32, 32, 32);
        _leds[14] = CRGB(32, 32, 32);
    }
    else if (CDataPool::Instance()->GetData(FLAG_CHECKERED))
    {
        _leds[9] = CRGB(32, 32, 32);
        _leds[10] = CRGB(0, 0, 0);
        _leds[11] = CRGB(32, 32, 32);

        _leds[12] = CRGB(32, 32, 32);
        _leds[13] = CRGB(0, 0, 0);
        _leds[14] = CRGB(32, 32, 32);
    }
    else if (CDataPool::Instance()->GetData(TC_ACTIVE))
    {
        _leds[9] = CRGB(0, 0, 32);
        _leds[10] = CRGB(0, 0, 0);
        _leds[11] = CRGB(0, 0, 32);

        _leds[12] = CRGB(0, 0, 32);
        _leds[13] = CRGB(0, 0, 0);
        _leds[14] = CRGB(0, 0, 32);
    }
    else if (CDataPool::Instance()->GetData(ABS_ACTIVE))
    {
        _leds[9] = CRGB(0, 32, 0);
        _leds[10] = CRGB(0, 0, 0);
        _leds[11] = CRGB(0, 32, 0);

        _leds[12] = CRGB(0, 32, 0);
        _leds[13] = CRGB(0, 0, 0);
        _leds[14] = CRGB(0, 32, 0);
    }
    else
    {
        _leds[9] = CRGB(0, 0, 0);
        _leds[10] = CRGB(0, 0, 0);
        _leds[11] = CRGB(0, 0, 0);

        _leds[12] = CRGB(0, 0, 0);
        _leds[13] = CRGB(0, 0, 0);
        _leds[14] = CRGB(0, 0, 0);
    }
}

void CWheelHandlerTask::RunRPMSM()
{
    if (CDataPool::Instance()->GetData(RPM) >= 70)
    {
        int _ledsToShow = map(CDataPool::Instance()->GetData(RPM), 70, 100, 0, 9);

        for (int i = 0; i < 9; i++)
        {
            if (i < _ledsToShow)
            {
                _leds[i] = CRGB(32, 0, 0);
            }
            else
            {
                _leds[i] = CRGB(0, 0, 0);
            }
        }
    }
    else
    {
        for (int i = 0; i < 9; i++)
        {
            _leds[i] = CRGB(0, 0, 0);
        }
    }
}

void CWheelHandlerTask::RunStatusLEDSM()
{
    RunRPMSM();
    RunFlagSM();
}

uint32_t CWheelHandlerTask::ConvertColorID(eSwitchRotaryColor::eSwitchRotaryColor color)
{
    switch (color)
    {
    case eSwitchRotaryColor::OFF:
        return 0x00;
        break;
    case eSwitchRotaryColor::RED:
        return 0xFF0000;
        break;
    case eSwitchRotaryColor::GREEN:
        return 0x00FF00;
        break;
    case eSwitchRotaryColor::ORANGE:
        return 0xFFA500;
        break;
    case eSwitchRotaryColor::YELLOW:
        return 0xFFFF00;
        break;
    case eSwitchRotaryColor::PINK:
        return 0xFFB6C1;
        break;
    case eSwitchRotaryColor::MAGENTA:
        return 0xFF00FF;
        break;
    case eSwitchRotaryColor::BLUE:
        return 0x0000FF;
        break;
    case eSwitchRotaryColor::WHITE:
        return 0xFFFFFF;
        break;
    case eSwitchRotaryColor::CYAN:
        return 0x00FFFF;
        break;
    case eSwitchRotaryColor::BROWN:
        return 0xA52A2A;
        break;
    case eSwitchRotaryColor::LIME:
        return 0x32CD32;
        break;
    case eSwitchRotaryColor::TEAL:
        return 0x008080;
        break;
    case eSwitchRotaryColor::NAVY:
        return 0x000080;
        break;
    case eSwitchRotaryColor::SILVER:
        return 0xC0C0C0;
        break;
    case eSwitchRotaryColor::GOLD:
        return 0xFFD700;
        break;
    default:
        return 0x00;
        break;
    }
}

void CWheelHandlerTask::SetComponentColor(eComponent::eComponent component, eSwitchRotaryColor::eSwitchRotaryColor color, uint8_t brightness)
{

    for (int i = 0; i < 6; i++)
    {
        _leds[15 + (component * 6) + i] = ConvertColorID(color);
    }
}

void CWheelHandlerTask::HandleEncoderTick(int joystickBtn1, int joystickBtn2, int oldEncoderPos, int newEncoderPos)
{
    eEncoderImpuls::eEncoderImpuls impuls = _topRightEncoder->Loop(oldEncoderPos, newEncoderPos);

    switch (impuls)
    {
    case eEncoderImpuls::NONE:
        _bleGamepad->release(joystickBtn1);
        _bleGamepad->release(joystickBtn2);
        break;
    case eEncoderImpuls::LEFT:
        _bleGamepad->press(joystickBtn1);
        _bleGamepad->release(joystickBtn2);

        break;
    case eEncoderImpuls::RIGHT:
        _bleGamepad->release(joystickBtn1);
        _bleGamepad->press(joystickBtn2);

        break;
    }
}

bool CWheelHandlerTask::IsModeActiveForGivenTime(unsigned long timeInMillis)
{
    if (_isModeSwitched)
    {
        _timeModeWasSwitched = millis();
        return false;
    }

    if ((millis() - _timeModeWasSwitched) > timeInMillis)
    {
        return true;
    }
    return false;
}

bool CWheelHandlerTask::IsFWUpdateModeActiveForGivenTime(unsigned long timeInMillis)
{
    if (_isModeSwitched)
    {
        _timeFWUpdateModeWasSwitched = millis();
        return false;
    }

    if ((millis() - _timeFWUpdateModeWasSwitched) > timeInMillis)
    {
        return true;
    }
    return false;
}

void CWheelHandlerTask::DrawInactiveScreen()
{

    if (_lastGearState != CDataPool::Instance()->GetData(GEAR))
    {
        _lastTimeGearChanged = millis();
    }

    if ((millis() - _lastTimeGearChanged) <= 1000)
    {
        _u8g2->setFont(u8g2_font_logisoso58_tr);
        _u8g2->setCursor(42, 62);
        //_u8g2->print(CDataPool::Instance()->GetData(GEAR));
        switch (CDataPool::Instance()->GetData(GEAR))
        {
        case 82: // R
            _u8g2->print("R");
            break;
        case 78: // N
            _u8g2->print("N");
            break;
        case 49: // 1
            _u8g2->print("1");
            break;
        case 50: // 2
            _u8g2->print("2");
            break;
        case 51: // 3
            _u8g2->print("3");
            break;
        case 52: // 4
            _u8g2->print("4");
            break;
        case 53: // 5
            _u8g2->print("5");
            break;
        case 54: // 6
            _u8g2->print("6");
            break;
        case 55: // 7
            _u8g2->print("7");
            break;
        case 56: // 8
            _u8g2->print("8");
            break;
        }
    }
    else
    {
        _u8g2->setFont(u8g2_font_logisoso58_tr);
        _u8g2->setCursor(4, 62);
        _u8g2->print(CDataPool::Instance()->GetData(SPEED));
    }
    _lastGearState = CDataPool::Instance()->GetData(GEAR);
}

bool CWheelHandlerTask::HandleMPS(bool wasModeSwitchedRightBefore, CMPSMode *mode)
{
    if (wasModeSwitchedRightBefore)
    {

        SetComponentColor(eComponent::ROT1, mode->GetColor(), 255);
        if (mode->GetHasSetBothColors())
        {
            SetComponentColor(eComponent::ROT2, mode->GetColor(), 255);
        }
        //FastLED.show();
    }

    if (mode->GetHasButtonsMapped())
    {
        HandleEncoderTick(mode->GetGamepadButtonMinus(), mode->GetGamepadButtonPlus(), _oldEncoderPosition[1], _encoders[1]);
    }

    if (mode->GetDrawInactiveScreen())
    {
        if (IsModeActiveForGivenTime(3000) && CDataPool::Instance()->GetData(IS_WS_CONNECTED))
        {
            DrawInactiveScreen();
            return mode->GetHasCustomFunction();
        }
    }
    if (mode->GetHasPrintModeName())
    {
        _u8g2->drawStr(8, 24, mode->GetModeName());
    }

    return mode->GetHasCustomFunction();
}

void CWheelHandlerTask::RunSM(bool checkButtons)
{
    _u8g2->firstPage();
    do
    {
        _u8g2->drawVLine(0, 0, 63);
        _u8g2->drawVLine(127, 0, 63);

        _u8g2->drawHLine(0, 0, 127);
        _u8g2->drawHLine(0, 63, 127);

        _u8g2->setFont(u8g2_font_ncenB10_tr);

        switch (_currentDisplaySMS)
        {
        case eSystemSMS::BOOTING:
        {
            _u8g2->drawStr(8, 24, "Booting...");

            _currentDisplaySMS = eSystemSMS::WAITING_BT;
        }
        break;
        case eSystemSMS::WAITING_BT:
        {
            _u8g2->drawStr(8, 18, "System ready");
            _u8g2->drawStr(8, 38, "Connect BT to:");
            _u8g2->drawStr(8, 58, BT_DEVICE_NAME);

            if (CDataPool::Instance()->GetData(IS_BT_CONNECTED))
            {
                _currentDisplaySMS = eSystemSMS::OPERATIONAL;
            }
        }
        break;
        case eSystemSMS::OPERATIONAL:
        {
            if (!CDataPool::Instance()->GetData(IS_BT_CONNECTED))
            {
                _currentDisplaySMS = eSystemSMS::WAITING_BT;
                break;
            }
            if (checkButtons)
            {
                _currentSwitchPos = (eMultiSwitch::eMultiSwitch)_encoders[0];

                if (_currentSwitchPos != _lastSwitchPostion)
                {
                    _isModeSwitched = true;
                }
                else
                {
                    _isModeSwitched = false;
                }

                HandleStaticBLEGamepadButtons();
                if (_currentSwitchPos != eMultiSwitch::FIRMWARE_UPDATE)
                {
                    CDataPool::Instance()->SetData(IS_FW_UPDATE_MODE_ACTIVE, false);
                }

                if (HandleMPS(_isModeSwitched, _mpsModes[_currentSwitchPos]))
                {
                    // custom functions
                    switch (_currentSwitchPos)
                    {
                    case eMultiSwitch::BRIGHTNESS:
                        break;
                    case eMultiSwitch::LOWER_LEFT_ROTARY_COLOR_SETTINGS:
                        // SetComponentColor(eComponent::ROT3, (eSwitchRotaryColor::eSwitchRotaryColor)_encoders[1], 255);
                        break;
                    case eMultiSwitch::LOWER_RIGHT_ROTARY_COLOR_SETTINGS:
                        // SetComponentColor(eComponent::ROT4, (eSwitchRotaryColor::eSwitchRotaryColor)_encoders[1], 255);
                        break;
                    case eMultiSwitch::LEFT_JOYSTICK_COLOR_SETTINGS:
                        // SetComponentColor(eComponent::JOY1, (eSwitchRotaryColor::eSwitchRotaryColor)_encoders[1], 255);
                        break;
                    case eMultiSwitch::RIGHT_JOYSTICK_COLOR_SETTINGS:
                        // SetComponentColor(eComponent::JOY2, (eSwitchRotaryColor::eSwitchRotaryColor)_encoders[1], 255);
                        break;
                    case eMultiSwitch::FIRMWARE_UPDATE:
                        SetComponentColor(eComponent::ROT2, eSwitchRotaryColor::OFF, 255);
                        _u8g2->drawStr(8, 24, "FW Update");
                        if (IsFWUpdateModeActiveForGivenTime(5000))
                        {
                            _u8g2->drawStr(8, 44, "Active");
                            CDataPool::Instance()->SetData(IS_FW_UPDATE_MODE_ACTIVE, true);
                        }
                        else
                        {
                            _u8g2->drawStr(8, 44, "Waiting");
                        }

                        break;
                    case eMultiSwitch::ESP_NOW:
                        SetComponentColor(eComponent::ROT2, eSwitchRotaryColor::OFF, 255);
                        _u8g2->drawStr(8, 18, "ESP NOW");
                        _u8g2->drawStr(8, 38, (String(CDataPool::Instance()->GetData(MAC_1), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_2), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_3), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_4), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_5), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_6), HEX)).c_str());
                        _u8g2->drawStr(8, 58, String(CDataPool::Instance()->GetData(ESP_NOW_MSG_CNT)).c_str());

                        break;
                    }
                }
                // FastLED.show();

                /*
                                switch (_currentSwitchPos)
                                {
                                case eMultiSwitch::TC:
                                    if (_isModeSwitched)
                                    {
                                        HandleRotaryColor(eSwitchRotaryColor::BLUE);
                                    }
                                    HandleEncoderTick(5, 6, _oldEncoderPosition[1], _encoders[1]);

                                    if (IsModeActiveForGivenTime(3000) && CDataPool::Instance()->GetData(IS_WS_CONNECTED))
                                    {
                                        DrawInactiveScreen();
                                        break;
                                    }
                                    _u8g2->drawStr(8, 24, "TC");

                                    break;
                                case eMultiSwitch::ABS:
                                    if (_isModeSwitched)
                                    {
                                        HandleRotaryColor(eSwitchRotaryColor::RED);
                                    }
                                    HandleEncoderTick(7, 8, _oldEncoderPosition[1], _encoders[1]);

                                    if (IsModeActiveForGivenTime(3000) && CDataPool::Instance()->GetData(IS_WS_CONNECTED))
                                    {
                                        DrawInactiveScreen();
                                        break;
                                    }
                                    _u8g2->drawStr(8, 24, "ABS");
                                    break;
                                case eMultiSwitch::BBAL:
                                    if (_isModeSwitched)
                                    {
                                        HandleRotaryColor(eSwitchRotaryColor::ORANGE);
                                    }
                                    HandleEncoderTick(9, 10, _oldEncoderPosition[1], _encoders[1]);

                                    if (IsModeActiveForGivenTime(3000) && CDataPool::Instance()->GetData(IS_WS_CONNECTED))
                                    {
                                        DrawInactiveScreen();
                                        break;
                                    }
                                    _u8g2->drawStr(8, 24, "BBAL");
                                    break;
                                case eMultiSwitch::MAP:
                                    if (_isModeSwitched)
                                    {
                                        HandleRotaryColor(eSwitchRotaryColor::GREEN);
                                    }
                                    HandleEncoderTick(11, 12, _oldEncoderPosition[1], _encoders[1]);

                                    if (IsModeActiveForGivenTime(3000) && CDataPool::Instance()->GetData(IS_WS_CONNECTED))
                                    {
                                        DrawInactiveScreen();
                                        break;
                                    }
                                    _u8g2->drawStr(8, 24, "MAP");
                                    break;
                                case eMultiSwitch::VIEW:
                                    if (_isModeSwitched)
                                    {
                                        HandleRotaryColor(eSwitchRotaryColor::PINK);
                                    }
                                    HandleEncoderTick(13, 14, _oldEncoderPosition[1], _encoders[1]);

                                    if (IsModeActiveForGivenTime(3000) && CDataPool::Instance()->GetData(IS_WS_CONNECTED))
                                    {
                                        DrawInactiveScreen();
                                        break;
                                    }
                                    _u8g2->drawStr(8, 24, "VIEW");
                                    break;
                                case eMultiSwitch::SYSTEM_STATE:
                                    _u8g2->drawStr(8, 18, "BT:");
                                    _u8g2->drawStr(64, 18, String(CDataPool::Instance()->GetData(IS_BT_CONNECTED)).c_str());
                                    _u8g2->drawStr(8, 38, "WIFI:");
                                    _u8g2->drawStr(64, 38, String(CDataPool::Instance()->GetData(SYSTEM_WIFI_STATE)).c_str());
                                    _u8g2->drawStr(8, 58, "WS:");
                                    _u8g2->drawStr(64, 58, String(CDataPool::Instance()->GetData(IS_WS_CONNECTED)).c_str());
                                    break;
                                case eMultiSwitch::DEBUG:
                                    _u8g2->drawStr(8, 18, "Gear:");
                                    _u8g2->setCursor(64, 18);
                                    _u8g2->print(CDataPool::Instance()->GetData(GEAR));
                                    break;
                                case eMultiSwitch::VOLUME:
                                    if (_isModeSwitched)
                                    {
                                        HandleRotaryColor(eSwitchRotaryColor::MAGENTA);
                                    }
                                    HandleEncoderTick(17, 18, _oldEncoderPosition[1], _encoders[1]);

                                    if (IsModeActiveForGivenTime(3000) && CDataPool::Instance()->GetData(IS_WS_CONNECTED))
                                    {
                                        DrawInactiveScreen();
                                        break;
                                    }
                                    _u8g2->drawStr(8, 24, "VOLUME");
                                    break;
                                case eMultiSwitch::DASHBOARD:

                                    break;
                                case eMultiSwitch::WIPER:

                                    break;
                                case eMultiSwitch::LIGHTS:

                                    break;
                                case eMultiSwitch::BRIGHTNESS:

                                    break;
                                case eMultiSwitch::LOWER_LEFT_ROTARY_COLOR_SETTINGS:

                                    break;
                                case eMultiSwitch::LOWER_RIGHT_ROTARY_COLOR_SETTINGS:

                                    break;
                                case eMultiSwitch::LEFT_JOYSTICK_COLOR_SETTINGS:

                                    break;
                                case eMultiSwitch::RIGHT_JOYSTICK_COLOR_SETTINGS:

                                    break;
                                case eMultiSwitch::FIRMWARE_UPDATE:
                                    HandleRotaryColor(eSwitchRotaryColor::OFF);
                                    _u8g2->drawStr(8, 24, "FW Update");
                                    if (IsFWUpdateModeActiveForGivenTime(5000))
                                    {
                                        _u8g2->drawStr(8, 44, "Active");
                                        CDataPool::Instance()->SetData(IS_FW_UPDATE_MODE_ACTIVE, true);
                                    }
                                    else
                                    {
                                        _u8g2->drawStr(8, 44, "Waiting");
                                    }

                                    break;
                                case eMultiSwitch::ESP_NOW:
                                    HandleRotaryColor(eSwitchRotaryColor::OFF);
                                    _u8g2->drawStr(8, 18, "ESP NOW");
                                    _u8g2->drawStr(8, 38, (String(CDataPool::Instance()->GetData(MAC_1), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_2), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_3), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_4), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_5), HEX) + ":" + String(CDataPool::Instance()->GetData(MAC_6), HEX)).c_str());
                                    _u8g2->drawStr(8, 58, String(CDataPool::Instance()->GetData(ESP_NOW_MSG_CNT)).c_str());

                                    break;
                                case eMultiSwitch::NOT_SET:
                                    HandleRotaryColor(eSwitchRotaryColor::OFF);
                                    _u8g2->drawStr(8, 24, "NOT_SET");
                                    break;
                                case eMultiSwitch::UNKNOWN:
                                    HandleRotaryColor(eSwitchRotaryColor::OFF);
                                    _u8g2->drawStr(8, 24, "UNKNOWN");
                                    break;
                                case eMultiSwitch::TELEMETRY:
                                    HandleRotaryColor(eSwitchRotaryColor::OFF);
                                    _u8g2->setFont(u8g2_font_logisoso58_tr);
                                    _u8g2->setCursor(4, 62);

                                    _u8g2->print(CDataPool::Instance()->GetData(SPEED));

                                    break;
                                }
                                */

                _bleGamepad->sendReport();
                StoreData();
            }
            if (CDataPool::Instance()->GetData(IS_WS_CONNECTED))
            {
                RunStatusLEDSM();
            }
            else
            {
                for (int i = 0; i < 15; i++)
                {
                    _leds[i] = CRGB(0, 0, 0);
                }
            }
            //
        }
        break;
        }

    } while (_u8g2->nextPage());

     FastLED.show();
}

int CWheelHandlerTask::CollectUARTDataAndParse()
{

    String uartRaw = Serial2.readStringUntil('\n');
    uartRaw.remove(0, 1);
    uartRaw.substring(0, uartRaw.indexOf('}') - 1);

    StringTokenizer tokens(uartRaw, ":");

    int cnt = 0;
    while (tokens.hasNext())
    {
        _currentButtonStates[cnt++] = tokens.nextToken().toInt();
    }

    if (cnt == 50)
    { // all buttons recieved
        _encoders[0] = _currentButtonStates[15] << 3 | _currentButtonStates[14] << 2 | _currentButtonStates[13] << 1 | _currentButtonStates[12];
        _encoders[1] = _currentButtonStates[19] << 3 | _currentButtonStates[18] << 2 | _currentButtonStates[17] << 1 | _currentButtonStates[16];
        _encoders[2] = _currentButtonStates[23] << 3 | _currentButtonStates[22] << 2 | _currentButtonStates[21] << 1 | _currentButtonStates[20];
        _encoders[3] = _currentButtonStates[27] << 3 | _currentButtonStates[26] << 2 | _currentButtonStates[25] << 1 | _currentButtonStates[24];
        _encoders[4] = _currentButtonStates[31] << 3 | _currentButtonStates[30] << 2 | _currentButtonStates[29] << 1 | _currentButtonStates[28];
        _encoders[5] = _currentButtonStates[35] << 3 | _currentButtonStates[34] << 2 | _currentButtonStates[33] << 1 | _currentButtonStates[32];
        _positionSwitch[0] = _currentButtonStates[40] << 3 | _currentButtonStates[39] << 2 | _currentButtonStates[38] << 1 | _currentButtonStates[37];
        _positionSwitch[1] = _currentButtonStates[45] << 3 | _currentButtonStates[44] << 2 | _currentButtonStates[43] << 1 | _currentButtonStates[42];
    }
    return cnt;
}

void CWheelHandlerTask::HandleStaticBLEGamepadButtons()
{
    // ### handle two back buttons
    if (_currentButtonStates[eInputs::SHIFTER_L2])
    {
        _bleGamepad->press(55);
    }
    else
    {
        _bleGamepad->release(55);
    }

    if (_currentButtonStates[eInputs::SHIFTER_R2])
    {
        _bleGamepad->press(56);
    }
    else
    {
        _bleGamepad->release(56);
    }

    // ### handle 2 top encoders
    eEncoderImpuls::eEncoderImpuls impuls = _thumbLeftEncoder->Loop(_oldEncoderPosition[4], _encoders[4]);
    switch (impuls)
    {
    case eEncoderImpuls::NONE:
        _bleGamepad->release(1);
        _bleGamepad->release(2);
        break;
    case eEncoderImpuls::LEFT:
        _bleGamepad->press(1);
        _bleGamepad->release(2);
        break;
    case eEncoderImpuls::RIGHT:
        _bleGamepad->release(1);
        _bleGamepad->press(2);
        break;
    }

    // ### handle 2 top encoders
    impuls = _thumbRightEncoder->Loop(_oldEncoderPosition[5], _encoders[5]);
    switch (impuls)
    {
    case eEncoderImpuls::NONE:
        _bleGamepad->release(3);
        _bleGamepad->release(4);
        break;
    case eEncoderImpuls::LEFT:
        _bleGamepad->press(3);
        _bleGamepad->release(4);
        break;
    case eEncoderImpuls::RIGHT:
        _bleGamepad->release(3);
        _bleGamepad->press(4);
        break;
    }

    // ### handle 2 remaining rotarys bottom encoders
    for (int k = 0; k < 16; k++)
    {
        _bleGamepad->release(23 + k);
    }
    int posForController = _bottomLeftEncoder->Loop(_oldEncoderPosition[2], _encoders[2]);
    if (posForController != -1)
    {
        _bleGamepad->press(23 + posForController);
    }

    for (int k = 0; k < 16; k++)
    {
        _bleGamepad->release(39 + k);
    }
    posForController = _bottomRightEncoder->Loop(_oldEncoderPosition[3], _encoders[3]);
    if (posForController != -1)
    {
        _bleGamepad->press(39 + posForController);
    }
}

void CWheelHandlerTask::StoreData()
{

    // store encoder positions for next time comparisonsF
    for (int i = 0; i < 6; i++)
    {
        _oldEncoderPosition[i] = _encoders[i];
    }

    // store last main switch position (left encoder)
    _lastSwitchPostion = _currentSwitchPos;
}

void CWheelHandlerTask::StartupAnimation()
{
    // to own startup animation
    for (int i = 0; i < NUM_LEDS; i++)
    {
        _leds[i] = CRGB(0, 0, 0);
    }
    FastLED.show();

    for (int j = 0; j < 255; j++)
    {
        for (int i = 15; i < NUM_LEDS; i++)
        {
            _leds[i] = CRGB(0, 0, j);
        }
        vTaskDelay(8);
        FastLED.show();
    }
    // Turn the LED on, then pause
    for (int j = 0; j < 9; j++)
    {
        _leds[j] = CRGB(0, 0, 32);
        vTaskDelay(100);
        FastLED.show();
    }

    // Turn the LED on, then pause
    for (int i = 0; i < 3; i++)
    {
        _leds[9 + i] = CRGB(0, 0, 32);
        _leds[14 - i] = CRGB(0, 0, 32);
        vTaskDelay(100);
        FastLED.show();
    }

    /*
        for (int i = 0; i < 15; i++)
        {
            _leds[i] = CRGB(0, 0, 0);
        }
        FastLED.show();
        */
}

void CWheelHandlerTask::Task()
{

    Wire.setPins(PIN_SDA, PIN_SCL);

    _u8g2 = new U8G2_SH1106_128X64_NONAME_1_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
    _u8g2->begin();

    Serial.begin(115200);                              // Debug
    Serial2.begin(115200, SERIAL_8N1, PIN_RX, PIN_TX); // data from STM32

    _bleGamepad = new BleGamepad(BT_DEVICE_NAME, "MaJa", 100);

    BleGamepadConfiguration bleGamepadConfig;
    bleGamepadConfig.setAutoReport(false);
    bleGamepadConfig.setControllerType(CONTROLLER_TYPE_GAMEPAD);
    bleGamepadConfig.setButtonCount(NUM_BUTTONS);
    bleGamepadConfig.setHatSwitchCount(0);
    bleGamepadConfig.setIncludeXAxis(false);
    bleGamepadConfig.setIncludeYAxis(false);
    bleGamepadConfig.setIncludeZAxis(false);
    bleGamepadConfig.setIncludeRxAxis(false);
    bleGamepadConfig.setIncludeRyAxis(false);
    bleGamepadConfig.setIncludeRzAxis(false);
    bleGamepadConfig.setIncludeSlider1(false);
    bleGamepadConfig.setIncludeSlider2(false);
    _bleGamepad->begin(&bleGamepadConfig);

    _thumbLeftEncoder = new CImpulsEncoder(150);
    _thumbRightEncoder = new CImpulsEncoder(150);
    _topLeftEncoder = new CImpulsEncoder(150);
    _topRightEncoder = new CImpulsEncoder(150);
    _bottomLeftEncoder = new C4BitEncoder(150);
    _bottomRightEncoder = new C4BitEncoder(150);

    _mpsModes[eMultiSwitch::TC] = new CMPSMode("TC", true, 5, 6, true, eSwitchRotaryColor::BLUE, false, true, true);
    _mpsModes[eMultiSwitch::ABS] = new CMPSMode("ABS", true, 7, 8, true, eSwitchRotaryColor::RED, false, true, true);
    _mpsModes[eMultiSwitch::BBAL] = new CMPSMode("BBAL", true, 9, 10, true, eSwitchRotaryColor::ORANGE, false, true, true);
    _mpsModes[eMultiSwitch::MAP] = new CMPSMode("MAP", true, 11, 12, true, eSwitchRotaryColor::GREEN, false, true, true);
    _mpsModes[eMultiSwitch::DASHBOARD] = new CMPSMode("DASHBOARD", true, 13, 14, true, eSwitchRotaryColor::MAGENTA, false, true, true);
    _mpsModes[eMultiSwitch::WIPER] = new CMPSMode("WIPER", true, 15, 16, true, eSwitchRotaryColor::NAVY, false, true, true);
    _mpsModes[eMultiSwitch::LIGHTS] = new CMPSMode("LIGHT", true, 17, 18, true, eSwitchRotaryColor::SILVER, false, true, true);
    _mpsModes[eMultiSwitch::VIEW] = new CMPSMode("VIEW", true, 19, 20, true, eSwitchRotaryColor::GOLD, false, true, true);
    _mpsModes[eMultiSwitch::VOLUME] = new CMPSMode("VOLUME", true, 21, 22, true, eSwitchRotaryColor::TEAL, false, true, true);
    _mpsModes[eMultiSwitch::BRIGHTNESS] = new CMPSMode("BRIGHTNESS", false, -1, -1, false, eSwitchRotaryColor::MAGENTA, true, true, true);
    _mpsModes[eMultiSwitch::LOWER_LEFT_ROTARY_COLOR_SETTINGS] = new CMPSMode("Color Left", false, -1, -1, false, eSwitchRotaryColor::MAGENTA, true, true, true);
    _mpsModes[eMultiSwitch::LOWER_RIGHT_ROTARY_COLOR_SETTINGS] = new CMPSMode("Color Right", false, -1, -1, false, eSwitchRotaryColor::MAGENTA, true, true, true);
    _mpsModes[eMultiSwitch::LEFT_JOYSTICK_COLOR_SETTINGS] = new CMPSMode("Joystick Left", false, -1, -1, false, eSwitchRotaryColor::MAGENTA, true, true, true);
    _mpsModes[eMultiSwitch::RIGHT_JOYSTICK_COLOR_SETTINGS] = new CMPSMode("Joystick Right", false, -1, -1, false, eSwitchRotaryColor::MAGENTA, true, true, true);
    _mpsModes[eMultiSwitch::FIRMWARE_UPDATE] = new CMPSMode("Firmware Update", false, -1, -1, false, eSwitchRotaryColor::MAGENTA, true, false, false);
    _mpsModes[eMultiSwitch::ESP_NOW] = new CMPSMode("ESP NOW", false, -1, -1, false, eSwitchRotaryColor::MAGENTA, true, false, false);

    // wait for STM32 button animation
    vTaskDelay(4000);

    FastLED.addLeds<WS2812B, DATA_PIN>(_leds, NUM_LEDS);

    StartupAnimation();

    int baseTimeSlice = 25; // ms loop
    int baseTimeSliceCounter = 0;

    int timer10ms = 25 / baseTimeSlice;
    int timer100ms = 100 / baseTimeSlice;

    while (1)
    {

        if (baseTimeSliceCounter % timer10ms == 0)
        {
            CDataPool::Instance()->SetData(IS_BT_CONNECTED, _bleGamepad->isConnected());

            _lastCntOfParsedInputs = CollectUARTDataAndParse();

            if (!CDataPool::Instance()->GetData(IS_BT_CONNECTED))
            {
                _currentDisplaySMS == eSystemSMS::WAITING_BT;
            }

            RunSM(true);
        }

        baseTimeSliceCounter++;
        vTaskDelay(baseTimeSlice);
        taskYIELD();
    }
}

void CWheelHandlerTask::StartTaskImpl(void *_this)
{
    static_cast<CWheelHandlerTask *>(_this)->Task();
}
