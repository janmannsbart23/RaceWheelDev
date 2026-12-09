/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * DisplaySettings.cpp - the settings page (multiswitch position 7) as UDS DIDs for the desktop app
 * (docs/settings-dids.md). Write access needs SecurityAccess.
 *
 *   0x2020 n_lap        u8   0 off, 1 best lap only, 2 every lap
 *   0x2021 n_fuel       u8   0 off, 1..5 laps
 *   0x2022 n_invalid    bool
 *   0x2023 n_position   bool
 *   0x2024 n_tyre_hot   u8   0 off, 90..130 °C in steps of 5
 *   0x2025 n_brake_hot  u16  0 off, 400..1000 °C in steps of 50 (stored as brake_hot_10)
 *   0x2026 n_flags      bool
 *   0x2027 n_link       bool
 *   0x2028 banner_s     u8   2..6 s
 *   0x2029 brightness   u8   10..100 %
 *
 * The same ranges and steps as on the page; anything else is rejected (NRC 0x31). A write works like a
 * change on the page (ui_settings_update): main.cpp sets the brightness right away and stores the
 * settings in NVS 1.5 s later. The UDS handlers run in the CAN task, the settings belong to the GUI,
 * so writes take the LVGL lock.
 */
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>
#include "hal/lvgl_port_v9.h"
#include "ui/ui.h"

#define SETTINGS_LOCK_MS 200

namespace {

/* change a copy of the settings and hand it to the GUI; false = invalid value or GUI busy */
template<typename F>
bool Modify(F change) {
	if (!lvgl_port_lock(SETTINGS_LOCK_MS)) {
		return false;
	}
	dash_settings_t s = *ui_settings();
	bool ok = change(s);
	if (ok) {
		ui_settings_update(&s);
	}
	lvgl_port_unlock();
	return ok;
}

/* reading single bytes needs no lock */
const dash_settings_t &Cur() {
	return *ui_settings();
}

bool OffOrStep(uint32_t v, uint32_t lo, uint32_t hi, uint32_t step) {
	return v == 0 || (v >= lo && v <= hi && (v - lo) % step == 0);
}

} // namespace

UDS_EXPOSE_GETSET(0x2020, "n_lap", []() { return (uint8_t) Cur().lap; },
		[](uint8_t v) { return v <= DASH_LAP_EVERY && Modify([v](dash_settings_t &s) { s.lap = v; return true; }); });

UDS_EXPOSE_GETSET(0x2021, "n_fuel", []() { return (uint8_t) Cur().fuel_laps; },
		[](uint8_t v) { return v <= 5 && Modify([v](dash_settings_t &s) { s.fuel_laps = v; return true; }); });

UDS_EXPOSE_GETSET(0x2022, "n_invalid", []() { return Cur().lap_invalid != 0; },
		[](bool v) { return Modify([v](dash_settings_t &s) { s.lap_invalid = v ? 1 : 0; return true; }); });

UDS_EXPOSE_GETSET(0x2023, "n_position", []() { return Cur().position != 0; },
		[](bool v) { return Modify([v](dash_settings_t &s) { s.position = v ? 1 : 0; return true; }); });

UDS_EXPOSE_GETSET(0x2024, "n_tyre_hot", []() { return (uint8_t) Cur().tyre_hot; },
		[](uint8_t v) { return OffOrStep(v, 90, 130, 5) && Modify([v](dash_settings_t &s) { s.tyre_hot = v; return true; }); });

UDS_EXPOSE_GETSET(0x2025, "n_brake_hot", []() { return (uint16_t) (Cur().brake_hot_10 * 10u); },
		[](uint16_t v) {
			return OffOrStep(v, 400, 1000, 50)
					&& Modify([v](dash_settings_t &s) { s.brake_hot_10 = (uint8_t) (v / 10u); return true; });
		});

UDS_EXPOSE_GETSET(0x2026, "n_flags", []() { return Cur().flags != 0; },
		[](bool v) { return Modify([v](dash_settings_t &s) { s.flags = v ? 1 : 0; return true; }); });

UDS_EXPOSE_GETSET(0x2027, "n_link", []() { return Cur().link != 0; },
		[](bool v) { return Modify([v](dash_settings_t &s) { s.link = v ? 1 : 0; return true; }); });

UDS_EXPOSE_GETSET(0x2028, "banner_s", []() { return (uint8_t) Cur().banner_s; },
		[](uint8_t v) { return v >= 2 && v <= 6 && Modify([v](dash_settings_t &s) { s.banner_s = v; return true; }); });

UDS_EXPOSE_GETSET(0x2029, "brightness", []() { return (uint8_t) Cur().brightness; },
		[](uint8_t v) { return v >= 10 && v <= 100 && Modify([v](dash_settings_t &s) { s.brightness = v; return true; }); });

/* RACE page views (since 1.11.0), also switched by tapping the tile: 0 gear, 1 pedals */
UDS_EXPOSE_GETSET(0x202A, "race_gear_view", []() { return (uint8_t) Cur().race_gear_view; },
		[](uint8_t v) {
			return v < DASH_GEAR_VIEW_COUNT && Modify([v](dash_settings_t &s) { s.race_gear_view = v; return true; });
		});

/* shift point on the RACE gear tile: 0 blue frame, 1 frame + flashing tile, 2 off */
UDS_EXPOSE_GETSET(0x202C, "shift_cue", []() { return (uint8_t) Cur().shift_cue; },
		[](uint8_t v) { return v < DASH_SHIFT_COUNT && Modify([v](dash_settings_t &s) { s.shift_cue = v; return true; }); });

/* 0 tyres, 1 brake temperature, 2 pedals */
UDS_EXPOSE_GETSET(0x202B, "race_tyre_view", []() { return (uint8_t) Cur().race_tyre_view; },
		[](uint8_t v) {
			return v < DASH_TYRE_VIEW_COUNT && Modify([v](dash_settings_t &s) { s.race_tyre_view = v; return true; });
		});
