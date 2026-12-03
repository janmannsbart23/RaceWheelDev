/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "WheelSettings.hpp"
#include <Preferences.h>
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>
#include "Config.hpp"
#include "Gamepad.hpp"
#include "WheelLedIntro.hpp"

#define SETTINGS_NVS_NAMESPACE "wheel"   // same namespace as page / bite point in main.cpp
#define NVS_KEY_LED_INTRO "ledIntro"
#define NVS_KEY_LED_MAX "ledMaxMa"

#define LED_MAX_MIN_MA 500
#define LED_MAX_MAX_MA 3000

extern Gamepad gamepad;

namespace
{
    volatile uint8_t s_ledIntro = WHEEL_LEDS_STARTUP_ANIM;
    volatile uint16_t s_ledMaxMa = WHEEL_LED_MAX_CURRENT_MA;
    volatile bool s_ledLimitChanged = false;

    bool ValidIntro(uint8_t v)
    {
        return v == 0 || v == 1 || v == 2 || v == 3 || v == 9;
    }

    bool ValidMaxMa(uint16_t v)
    {
        return v == 0 || (v >= LED_MAX_MIN_MA && v <= LED_MAX_MAX_MA);
    }

    void StoreU8(const char *key, uint8_t v)
    {
        Preferences prefs;
        if (prefs.begin(SETTINGS_NVS_NAMESPACE, false))
        {
            prefs.putUChar(key, v);
            prefs.end();
        }
    }

    void StoreU16(const char *key, uint16_t v)
    {
        Preferences prefs;
        if (prefs.begin(SETTINGS_NVS_NAMESPACE, false))
        {
            prefs.putUShort(key, v);
            prefs.end();
        }
    }
}

// ------------------------------------------------------------------ UDS (0x2000.., docs/settings-dids.md)
// Bite point and page: only set here, main stores them in NVS once they are stable for a moment.
UDS_EXPOSE_GETSET(0x2000, "set_bitepoint",
                  []() { return (uint8_t)gamepad.GetBitepoint(); },
                  [](uint8_t v) {
                      if (v > 100)
                      {
                          return false;
                      }
                      gamepad.SetBitepoint(v);
                      return true;
                  });

#if WHEEL_LEDS_ON_ESP // LED settings only where this ESP drives the chain
UDS_EXPOSE_GETSET(0x2001, "set_led_intro",
                  []() { return (uint8_t)s_ledIntro; },
                  [](uint8_t v) {
                      if (!ValidIntro(v))
                      {
                          return false;
                      }
                      s_ledIntro = v;
                      StoreU8(NVS_KEY_LED_INTRO, v); // applies from the next start
                      return true;
                  });

UDS_EXPOSE_GETSET(0x2002, "set_led_max_ma",
                  []() { return (uint16_t)s_ledMaxMa; },
                  [](uint16_t v) {
                      if (!ValidMaxMa(v))
                      {
                          return false;
                      }
                      s_ledMaxMa = v;
                      s_ledLimitChanged = true; // LED task applies it right away
                      StoreU16(NVS_KEY_LED_MAX, v);
                      return true;
                  });
#endif

UDS_EXPOSE_GETSET(0x2003, "set_page",
                  []() { return (uint8_t)gamepad.GetActivePage(); },
                  [](uint8_t v) {
                      if (v >= WHEEL_PAGE_COUNT)
                      {
                          return false;
                      }
                      gamepad.SetActivePage(v);
                      return true;
                  });

// ------------------------------------------------------------------ API
namespace WheelSettings
{
    void Load()
    {
        Preferences prefs;
        if (!prefs.begin(SETTINGS_NVS_NAMESPACE, true))
        {
            return;
        }
        if (prefs.isKey(NVS_KEY_LED_INTRO))
        {
            uint8_t v = prefs.getUChar(NVS_KEY_LED_INTRO, WHEEL_LEDS_STARTUP_ANIM);
            if (ValidIntro(v))
            {
                s_ledIntro = v;
            }
        }
        if (prefs.isKey(NVS_KEY_LED_MAX))
        {
            uint16_t v = prefs.getUShort(NVS_KEY_LED_MAX, WHEEL_LED_MAX_CURRENT_MA);
            if (ValidMaxMa(v))
            {
                s_ledMaxMa = v;
            }
        }
        prefs.end();
    }

    uint8_t LedIntro()
    {
        return s_ledIntro;
    }

    uint16_t LedMaxCurrentMa()
    {
        return s_ledMaxMa;
    }

    uint16_t LedPeakCurrentMa()
    {
        uint32_t max = s_ledMaxMa;
        if (max == 0 || WHEEL_LED_MAX_CURRENT_MA == 0)
        {
            return (uint16_t)max;
        }
        return (uint16_t)(max * WHEEL_LED_PEAK_CURRENT_MA / WHEEL_LED_MAX_CURRENT_MA);
    }

    bool TakeLedLimitChanged()
    {
        if (!s_ledLimitChanged)
        {
            return false;
        }
        s_ledLimitChanged = false;
        return true;
    }
}
