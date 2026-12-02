/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef Config_H
#define Config_H

// Shared configuration for all wheels. Wheel-specific settings come exclusively
// from the build flags of the envs in platformio.ini (DEVICE_NAME, WHEEL_VARIANT).
// CAN IDs and formats: GeneralSoftware/Common/RaceWheelCan.h

#define WHEEL_BASICGT3 1
#define WHEEL_ADVANCEDGT3 2
#define WHEEL_ADVANCEDDISPLAY 3

namespace eWheelVariant {
    enum eWheelVariant{
        BasicGT3= WHEEL_BASICGT3, AdvancedGT3= WHEEL_ADVANCEDGT3, AdvancedDisplay= WHEEL_ADVANCEDDISPLAY
    };
}

// WHEEL_VARIANT comes from the build configuration (platformio.ini, one env per wheel:
// -DWHEEL_VARIANT=WHEEL_BASICGT3 / WHEEL_ADVANCEDGT3 / WHEEL_ADVANCEDDISPLAY)
#ifndef WHEEL_VARIANT
#error "WHEEL_VARIANT missing: select an env in platformio.ini (basicgt3, advancedgt3, advanceddisplay)"
#endif
#if WHEEL_VARIANT != WHEEL_BASICGT3 && WHEEL_VARIANT != WHEEL_ADVANCEDGT3 && WHEEL_VARIANT != WHEEL_ADVANCEDDISPLAY
#error "WHEEL_VARIANT invalid (WHEEL_BASICGT3, WHEEL_ADVANCEDGT3 or WHEEL_ADVANCEDDISPLAY)"
#endif


#define FW_VERSION_MAJOR 1
#define FW_VERSION_MINOR 6
#define FW_VERSION_BUGFIX 2
#define FW_STR2(x) #x
#define FW_STR(x) FW_STR2(x)
#define FW_VERSION_STR FW_STR(FW_VERSION_MAJOR) "." FW_STR(FW_VERSION_MINOR) "." FW_STR(FW_VERSION_BUGFIX)

// --- CAN to the STM32 (TWAI, 500 kbit/s) ---
#define CAN_RX_PIN 13
#define CAN_TX_PIN 14
#define CAN_STANDBY_PIN 12

// --- LEDs (WS28 chain, solder bridge ESP32_WS) ---
// 1 = the ESP32 drives the LEDs (colours from SimHub, WheelLeds.hpp); 0 = the STM32 (bridge there)
#ifndef WHEEL_LEDS_ON_ESP
#define WHEEL_LEDS_ON_ESP 1
#endif
#define WHEEL_LED_PIN 48           // ESP32_WS28 (IO48) in all three schematics
// Current limit of the chain (estimated from the colours): continuous at most WHEEL_LED_MAX_CURRENT_MA
// (average over approx. 2 s), briefly up to WHEEL_LED_PEAK_CURRENT_MA. Frames that are too bright (e.g. all white
// 100 % from SimHub, approx. 4-5 A) are dimmed. Estimate: WHEEL_LED_MA_PER_CHANNEL per colour channel
// at 255 plus 1 mA quiescent current per LED - calibrate against a measured current.
#ifndef WHEEL_LED_MAX_CURRENT_MA
#define WHEEL_LED_MAX_CURRENT_MA 1500 // 0 = no limit
#endif
#ifndef WHEEL_LED_PEAK_CURRENT_MA
#define WHEEL_LED_PEAK_CURRENT_MA 1750
#endif
#ifndef WHEEL_LED_MA_PER_CHANNEL
#define WHEEL_LED_MA_PER_CHANNEL 20
#endif
// LED startup animation (WheelLedIntro.hpp): 0 = none, 1 = ignition, 2 = wave, 3 = breathe,
// 9 = wiring test (one LED red/green/blue through the chain, the default up to 1.1.9)
#ifndef WHEEL_LEDS_STARTUP_ANIM
#define WHEEL_LEDS_STARTUP_ANIM 2
#endif

// --- Timing ---
#define TELEMETRY_PERIOD_MS 50   // complete set 0x201..0x209 to the STM32
#define WHEEL_STATUS_PERIOD_MS 1000 // 0x232 status for the INFO tab of the display (since 1.6.2)
#define TELEMETRY_TIMEOUT_MS 1000 // older = telemetry no longer fresh (bit 0 in 0x201)
#define LINK_TIMEOUT_MS 3000      // nothing from the dongle for this long = no radio link (bit 1 in 0x201)
// radio to the dongle (since 1.4.0, before: 0x400/0x401 every 30 ms regardless of changes)
#define RADIO_POLL_MS 5               // check buttons/clutch this often, changes go out right away
#define RADIO_BUTTONS_REFRESH_MS 100  // 0x400 without change (dongle releases all buttons after 200 ms)
#define RADIO_CLUTCH_MIN_GAP_MS 20    // 0x401 while the clutch moves: at most 50/s
#define RADIO_CLUTCH_REFRESH_MS 1000  // 0x401 without change (variant/version)

// Pages on the multiswitch PAGE (left encoder), sent as 0x205 byte 6 to STM32 and display.
// AdvancedDisplayWheel (GeneralSoftware/ADW_Display): 0 Original Main, 1 Original Second, 2 RACE,
// 3 round gauge, 4 formula, 5 neon, 6 endurance, 7 delta traffic light, 8 pedal trace (display 1.8.0)
// (clutch setup and settings are not pages: multiswitch positions 6/7 show them on the display, since 1.6.0)
#ifndef WHEEL_PAGE_COUNT
#if WHEEL_VARIANT == WHEEL_ADVANCEDDISPLAY
#define WHEEL_PAGE_COUNT 9
#else
#define WHEEL_PAGE_COUNT 2
#endif
#endif

namespace eMultiSwitch
{
    enum eMultiSwitch
    {
        DRIVE_SEETINGS = 0,  // TC ABS
        ENGINE_SETTINGS = 1, // BBAL MAP
        VIEW_SETTINGS = 2,   // Dashboard Racelogic
        EXT_SETTINGS = 3,    // WIPER Lights
        TBD1 = 4,
        TBD2 = 5,
        PAGE = 6, // page and bite point (display wheels: position 5, see WheelMsRole)
        ESP_NOW = 7,
    };
}

// Meaning of a multiswitch position. The display wheels (since 1.6.0) drop FUN3/FUN4: PAGE moves to
// position 5, 6 = clutch setup, 7 = settings (both pages on the display, ADW_Display 1.7.0).
// BasicGT3/AdvancedGT3 keep the old layout (game bindings stay valid).
namespace eMsRole
{
    enum eMsRole : uint8_t
    {
        TC_ABS,
        MAP_BBAL,
        VIEW,
        WIPER_LIGHT,
        FUN12,
        FUN34,
        PAGE,
        ESP_NOW,
        CLUTCH_SETUP,
        SETTINGS,
        COUNT,
        NONE = 0xFF,
    };
}

static inline uint8_t WheelMsRole(int position)
{
#if WHEEL_VARIANT == WHEEL_ADVANCEDDISPLAY
    static const uint8_t ROLE[8] = {eMsRole::TC_ABS, eMsRole::MAP_BBAL, eMsRole::VIEW, eMsRole::WIPER_LIGHT,
                                    eMsRole::FUN12, eMsRole::PAGE, eMsRole::CLUTCH_SETUP, eMsRole::SETTINGS};
#else
    static const uint8_t ROLE[8] = {eMsRole::TC_ABS, eMsRole::MAP_BBAL, eMsRole::VIEW, eMsRole::WIPER_LIGHT,
                                    eMsRole::FUN12, eMsRole::FUN34, eMsRole::PAGE, eMsRole::ESP_NOW};
#endif
    return (position >= 0 && position < 8) ? ROLE[position] : (uint8_t)eMsRole::NONE;
}

// multiswitch positions whose left encoder (turn + push) drives a setup page on the display
static inline bool IsSetupRole(int position)
{
    uint8_t r = WheelMsRole(position);
    return r == eMsRole::CLUTCH_SETUP || r == eMsRole::SETTINGS;
}

#endif
