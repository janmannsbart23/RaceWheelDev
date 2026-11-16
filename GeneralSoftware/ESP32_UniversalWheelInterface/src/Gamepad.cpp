/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "Gamepad.hpp"
#include <Arduino.h>

Gamepad::Gamepad()
{
}

void Gamepad::PressButton(int button)
{
    if (button < 1 || button > 64)
    {
        return;
    }
    _buttons |= (1ULL << (button - 1));
}

void Gamepad::ReleaseButton(int button)
{
    if (button < 1 || button > 64)
    {
        return;
    }
    _buttons &= ~(1ULL << (button - 1));
}

void Gamepad::CheckEncoderPushButtons(uint8_t buttonData, int baseBtn)
{
    // split lower 3 bits into seperate booleans
    bool leftEncoderBtnPressed = (buttonData >> 2) & 0x01;
    bool midEncoderBtnPressed = (buttonData >> 1) & 0x01;
    bool rightEncoderBtnPressed = buttonData & 0x01;

    if (leftEncoderBtnPressed)
    {
        PressButton(baseBtn);
    }
    else
    {
        ReleaseButton(baseBtn);
    }

    if (midEncoderBtnPressed)
    {
        PressButton(baseBtn + 1);
    }
    else
    {
        ReleaseButton(baseBtn + 1);
    }

    if (rightEncoderBtnPressed)
    {
        PressButton(baseBtn + 2);
    }
    else
    {
        ReleaseButton(baseBtn + 2);
    }
}

void Gamepad::CheckEncoderData(eEncoders::eEncoders encoderID, uint8_t encoderData, int button1, int button2)
{

    eEncoderImpuls::eEncoderImpuls impuls = _encoders[encoderID]->Loop(encoderData);

    if (impuls == eEncoderImpuls::LEFT)
    {
        PressButton(button1);
        ReleaseButton(button2);
    }
    else if (impuls == eEncoderImpuls::RIGHT)
    {
        ReleaseButton(button1);
        PressButton(button2);
    }
    else
    {
        ReleaseButton(button1);
        ReleaseButton(button2);
    }
}

void Gamepad::CheckModeDependendEncoderData(eEncoders::eEncoders encoderID, uint8_t encoderData, int baseButton, int mode)
{
    eEncoderImpuls::eEncoderImpuls impuls = _encoders[encoderID]->Loop(encoderData);

    // display setup pages (clutch setup, settings): the left encoder controls the page on the display,
    // so it must not press game buttons there
    if (encoderID == eEncoders::VARI_LEFT && IsSetupRole(mode))
    {
        ReleaseButton(baseButton + (mode * 2));
        ReleaseButton(baseButton + (mode * 2) + 1);
        return;
    }

    if (WheelMsRole(mode) == eMsRole::PAGE)
    {
        if (encoderID == eEncoders::VARI_LEFT)
        {
            // The pulse is active for _minPressTime and reported on every pass,
            // so count only when the pulse changes (as with the bite point).
            if (impuls == eEncoderImpuls::LEFT && _lastPageImpuls != eEncoderImpuls::LEFT)
            {
                _activePage--;
                if (_activePage < 0)
                {
                    _activePage = 0;
                }
            }
            else if (impuls == eEncoderImpuls::RIGHT && _lastPageImpuls != eEncoderImpuls::RIGHT)
            {
                _activePage++;
                if (_activePage > WHEEL_PAGE_COUNT - 1)
                {
                    _activePage = WHEEL_PAGE_COUNT - 1;
                }
            }

            _lastPageImpuls = impuls;
        }
        else if (encoderID == eEncoders::VARI_RIGHT)
        {
            if (impuls == eEncoderImpuls::LEFT && _lastBitepointImpuls != eEncoderImpuls::LEFT)
            {
                _bitepoint -= 1;
                if (_bitepoint < 0)
                {
                    _bitepoint = 0;
                }
            }
            else if (impuls == eEncoderImpuls::RIGHT && _lastBitepointImpuls != eEncoderImpuls::RIGHT)
            {
                _bitepoint += 1;
                if (_bitepoint > 100)
                {
                    _bitepoint = 100;
                }
            }

            _lastBitepointImpuls = impuls;
        }

        return;
    }

    if (impuls == eEncoderImpuls::LEFT)
    {
        PressButton(baseButton + (mode * 2));
        ReleaseButton(baseButton + (mode * 2) + 1);
    }
    else if (impuls == eEncoderImpuls::RIGHT)
    {
        ReleaseButton(baseButton + (mode * 2));
        PressButton(baseButton + (mode * 2) + 1);
    }
    else
    {
        if (encoderID == eEncoders::VARI_LEFT)
        {
            if (_encoders[eEncoders::TOP_LEFT]->GetCurrentImpuls() == eEncoderImpuls::NONE)
            {
                ReleaseButton(baseButton + (mode * 2));
                ReleaseButton(baseButton + (mode * 2) + 1);
            }
        }
        if (encoderID == eEncoders::VARI_RIGHT)
        {
            if (_encoders[eEncoders::TOP_RIGHT]->GetCurrentImpuls() == eEncoderImpuls::NONE)
            {
                ReleaseButton(baseButton + (mode * 2));
                ReleaseButton(baseButton + (mode * 2) + 1);
            }
        }
    }
}

void Gamepad::SetTriggers(int16_t left, int16_t right)
{

    _leftClutch = left;
    _rightClutch = right;

    // calculate combined trigger value based on bitepoint
    _combinedClutch = map(left, 0, 100, 0, _bitepoint) + map(right, 0, 100, 0, 100 - _bitepoint);
}

void Gamepad::ResetButtons()
{
    _buttons = 0;
}

int Gamepad::GetActivePage()
{
    return _activePage;
}

void Gamepad::SetActivePage(int page)
{
    if (page < 0)
    {
        page = 0;
    }
    if (page > WHEEL_PAGE_COUNT - 1)
    {
        page = WHEEL_PAGE_COUNT - 1;
    }
    _activePage = page;
}

int Gamepad::GetBitepoint()
{
    return _bitepoint;
}

void Gamepad::SetBitepoint(int bitepoint)
{
    if (bitepoint < 0)
    {
        bitepoint = 0;
    }
    if (bitepoint > 100)
    {
        bitepoint = 100;
    }
    _bitepoint = bitepoint;
}

int Gamepad::GetLeftClutch()
{
    return _leftClutch;
}

int Gamepad::GetRightClutch()
{
    return _rightClutch;
}

int Gamepad::GetCombinedClutch()
{
    return _combinedClutch;
}

uint64_t Gamepad::GetButtonMask()
{
    return _buttons;
}
