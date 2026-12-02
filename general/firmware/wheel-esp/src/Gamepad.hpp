/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef Gamepad_H
#define Gamepad_H

#include <stdint.h>
#include "CImpulsEncoder.hpp"
#include "Config.hpp"

namespace eEncoders
{
    enum eEncoders
    {
        TOP_LEFT = 0,
        TOP_RIGHT = 1,
        MID_LEFT = 2,
        MID_RIGHT = 3,
        VARI_LEFT = 4,
        VARI_RIGHT = 5,
        lastVal
    };
}

// Local 1-indexed button numbers, replacing the ones previously pulled in transitively from
// BleGamepadConfiguration.h. Kept as plain numbers (not an enum) so existing call sites
// (BUTTON_5, BUTTON_11, ...) keep working unchanged. Room for up to 64 (see GAMEPAD_MAX_BUTTONS
// in Protocol.hpp) even though only up to 45 are wired up today.
#define BUTTON_1 1
#define BUTTON_2 2
#define BUTTON_3 3
#define BUTTON_4 4
#define BUTTON_5 5
#define BUTTON_6 6
#define BUTTON_7 7
#define BUTTON_8 8
#define BUTTON_9 9
#define BUTTON_10 10
#define BUTTON_11 11
#define BUTTON_12 12
#define BUTTON_13 13
#define BUTTON_14 14
#define BUTTON_15 15
#define BUTTON_16 16
#define BUTTON_17 17
#define BUTTON_18 18
#define BUTTON_19 19
#define BUTTON_20 20
#define BUTTON_21 21
#define BUTTON_22 22
#define BUTTON_23 23
#define BUTTON_24 24
#define BUTTON_25 25
#define BUTTON_26 26
#define BUTTON_27 27
#define BUTTON_28 28
#define BUTTON_29 29
#define BUTTON_30 30
#define BUTTON_31 31
#define BUTTON_32 32
#define BUTTON_33 33
#define BUTTON_34 34
#define BUTTON_35 35
#define BUTTON_36 36
#define BUTTON_37 37
#define BUTTON_38 38
#define BUTTON_39 39
#define BUTTON_40 40
#define BUTTON_41 41
#define BUTTON_42 42
#define BUTTON_43 43
#define BUTTON_44 44
#define BUTTON_45 45

#define GAMEPAD_NUM_BUTTONS 45

class Gamepad
{
private:
    int _activePage = 1;
    int _bitepoint = 50;
    int _leftClutch = 0;
    int _rightClutch = 0;
    int _combinedClutch = 0;

    eEncoderImpuls::eEncoderImpuls _lastBitepointImpuls = eEncoderImpuls::NONE;
    eEncoderImpuls::eEncoderImpuls _lastPageImpuls = eEncoderImpuls::NONE;

    // Bit (N-1) set = BUTTON_N currently pressed. Replaces BleGamepad's internal button
    // buffer - the ESP-NOW report just carries this mask directly (see WirelessCom).
    uint64_t _buttons = 0;

    // array of pulse encoder classes
    CImpulsEncoder *_encoders[eEncoders::lastVal] = {
        new CImpulsEncoder(150),
        new CImpulsEncoder(150),
        new CImpulsEncoder(150),
        new CImpulsEncoder(150),
        new CImpulsEncoder(150),
        new CImpulsEncoder(150)};

    void PressButton(int button);
    void ReleaseButton(int button);

public:
    Gamepad();

    void CheckEncoderData(eEncoders::eEncoders encoderID, uint8_t encoderData, int button1, int button2);
    void CheckModeDependendEncoderData(eEncoders::eEncoders encoderID, uint8_t encoderData, int baseButton, int mode);
    void CheckEncoderPushButtons(uint8_t buttonData, int baseBtn);
    void SetTriggers(int16_t left, int16_t right);
    void ResetButtons();
    int GetActivePage();
    void SetActivePage(int page); // stored page at startup (limited to 0..WHEEL_PAGE_COUNT-1)
    int GetBitepoint();
    void SetBitepoint(int bitepoint); // display page CLUTCH / stored value at startup (0..100)
    int GetLeftClutch();
    int GetRightClutch();
    int GetCombinedClutch();
    uint64_t GetButtonMask();
};

#endif
