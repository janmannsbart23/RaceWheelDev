/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "WheelLedConfig.hpp"
#include <Preferences.h>
#include <string.h>
#include <utility>
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>

#define LED_NVS_NAMESPACE "wheel" // same namespace as WheelSettings
#define NVS_KEY_LED_COLORS "ledCol"

namespace
{
    WheelLedColors *s_colors = nullptr;
    char s_names[WHEEL_LED_COLOR_SLOTS][UDS_DID_NAME_MAX];

    /** saved state; false = nothing (valid) stored */
    bool LoadBlob(SLedColorBlob &b)
    {
        Preferences prefs;
        if (!prefs.begin(LED_NVS_NAMESPACE, true))
        {
            return false;
        }
        bool ok = prefs.isKey(NVS_KEY_LED_COLORS) && prefs.getBytesLength(NVS_KEY_LED_COLORS) == sizeof(b) &&
                  prefs.getBytes(NVS_KEY_LED_COLORS, &b, sizeof(b)) == sizeof(b);
        prefs.end();
        return ok;
    }

    /** saved state or, without one, the defaults */
    void SavedState(SLedColorBlob &b)
    {
        if (LoadBlob(b) && b.version == WHEEL_LED_COLOR_BLOB_VERSION && b.count == s_colors->SlotCount())
        {
            return;
        }
        WheelLedColors defaults(s_colors->Map()); // starts with the defaults
        defaults.ToBlob(b);
    }

    template <uint8_t N>
    uint32_t GetColor()
    {
        return s_colors->Get(N);
    }

    template <uint8_t N>
    bool SetColor(uint32_t v)
    {
        return s_colors->Set(N, v);
    }

    template <size_t... I>
    void RegisterColors(std::index_sequence<I...>)
    {
        static uint32_t (*const getters[])() = {&GetColor<I>...};
        static bool (*const setters[])(uint32_t) = {&SetColor<I>...};
        for (uint8_t n = 0; n < s_colors->SlotCount(); n++)
        {
            s_colors->SlotName(n, s_names[n], sizeof(s_names[n]));
            UdsDids().GetSet(WHEEL_LED_DID_FIRST + n, s_names[n], getters[n], setters[n]);
        }
    }

    uint8_t GetOverride()
    {
        return s_colors->Override() ? 1 : 0;
    }

    bool SetOverride(uint8_t v)
    {
        if (v > 1)
        {
            return false;
        }
        s_colors->SetOverride(v == 1);
        return true;
    }

    uint8_t GetSave()
    {
        return WheelLedConfig::Unsaved() ? 1 : 0;
    }
}

namespace WheelLedConfig
{
    void Init(WheelLedColors &colors)
    {
        s_colors = &colors;
        SLedColorBlob b;
        if (LoadBlob(b))
        {
            colors.FromBlob(b); // another table/version: defaults stay
        }
        RegisterColors(std::make_index_sequence<WHEEL_LED_COLOR_SLOTS>{});
        UdsDids().GetSet(WHEEL_LED_DID_OVERRIDE, "set_led_override", &GetOverride, &SetOverride);
        UdsDids().GetSet(WHEEL_LED_DID_SAVE, "led_colors_save", &GetSave, &Command);
    }

    bool Command(uint8_t cmd)
    {
        if (!s_colors)
        {
            return false;
        }
        switch (cmd)
        {
        case 1: // UDS runs in the CAN task: straight to NVS, the response reports the result
        {
            SLedColorBlob b;
            s_colors->ToBlob(b);
            Preferences prefs;
            if (!prefs.begin(LED_NVS_NAMESPACE, false))
            {
                return false;
            }
            bool ok = prefs.putBytes(NVS_KEY_LED_COLORS, &b, sizeof(b)) == sizeof(b);
            prefs.end();
            return ok;
        }
        case 2:
        {
            SLedColorBlob b;
            SavedState(b);
            return s_colors->FromBlob(b);
        }
        case 3:
            s_colors->ResetToDefaults();
            return true;
        default:
            return false;
        }
    }

    bool Unsaved()
    {
        if (!s_colors)
        {
            return false;
        }
        SLedColorBlob b;
        SavedState(b);
        return s_colors->DiffersFrom(b);
    }
}
