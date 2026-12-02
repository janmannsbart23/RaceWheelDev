/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ADW_Display - dashboard of the AdvancedDisplayWheel (ESP32-P4, 4.3"/480x800 MIPI-DSI, landscape 800x480)
 *
 * Successor of AdvancedDisplayWheel/ESP32/Display/lvgl_v9_sw_rotation (Arduino sketch).
 *
 *   TASK_Can   (core 0)  wheel CAN: telemetry -> Telemetry.cpp, UDS/flashing -> Diagnostics.cpp
 *   TASK_Gui   (core 1)  every 25 ms snapshot -> ui_update() (src/ui, under the LVGL lock)
 *   LVGL task            from hal/lvgl_port_v9.c (drawing, PPA rotation, touch)
 */
#include <Arduino.h>
#include <Preferences.h>
#include "hal/display_hw.h"
#include "hal/lvgl_port_v9.h"
#include "Diagnostics.hpp"
#include "Telemetry.hpp"
#include "ui/ui.h"

#ifndef ADW_CAN_TX_GPIO
#define ADW_CAN_TX_GPIO 33
#endif
#ifndef ADW_CAN_RX_GPIO
#define ADW_CAN_RX_GPIO 31
#endif
#ifndef ADW_BRIGHTNESS
#define ADW_BRIGHTNESS 100
#endif

#define GUI_PERIOD_MS 25
#define PAGE_SAVE_DELAY_MS 3000   /* store only once the selection has been stable for 3 s (spare the flash) */
#define SETTINGS_SAVE_DELAY_MS 1500   /* settings page: store 1.5 s after the last change */

static void TASK_Can(void *) {
	for (;;) {
		Diagnostics::Cyclic(millis());
		vTaskDelay(pdMS_TO_TICKS(1));
	}
}

static void TASK_Gui(void *) {
	dash_data_t d;
	TickType_t wake = xTaskGetTickCount();
	for (;;) {
		Telemetry_Snapshot(&d, millis());
		/* own figures for the INFO tab of the settings position */
		d.sys_uptime_s = millis() / 1000u;
		d.sys_heap_kb = ESP.getFreeHeap() / 1024u;
		d.sys_psram_kb = ESP.getFreePsram() / 1024u;
		if (lvgl_port_lock(-1)) {
			ui_update(&d);
			lvgl_port_unlock();
		}
		vTaskDelayUntil(&wake, pdMS_TO_TICKS(GUI_PERIOD_MS));
	}
}

void setup() {
	display_backlight_off();   /* before anything else: the panel is still uninitialised (white) */
	Serial.begin(115200);
	Serial.println("ADW_Display " ADW_FW_VERSION " (ESP32-P4)");

	/* last selected page (encoder or SimHub) */
	Preferences prefs;
	if (prefs.begin("display", true)) {
		Telemetry_RestorePage(prefs.getUChar("page", 0), prefs.getUChar("hubPage", 0xFF));
		/* settings page (notifications, brightness); unknown version -> defaults */
		dash_settings_t set;
		ui_settings_defaults(&set);
		if (prefs.getBytes("settings", &set, sizeof(set)) == sizeof(set)) {
			ui_settings_set(&set);
		}
		prefs.end();
	}

	bool canOk = Diagnostics::Begin(ADW_CAN_TX_GPIO, ADW_CAN_RX_GPIO);
	Serial.printf("CAN %s (TX %d, RX %d, 500k)\n", canOk ? "ok" : "ERROR", ADW_CAN_TX_GPIO, ADW_CAN_RX_GPIO);

	display_hw_init();
	if (lvgl_port_lock(-1)) {
		ui_init();
		lv_refr_now(NULL);   /* draw the boot screen now, not only on the next LVGL cycle */
		lvgl_port_unlock();
	}
	/* switch on only once the first frame is on the panel, otherwise white/garbage flashes up */
	delay(60);
	display_set_brightness(ui_settings()->brightness ? ui_settings()->brightness : ADW_BRIGHTNESS);

	xTaskCreatePinnedToCore(TASK_Can, "can", 6144, nullptr, 3, nullptr, 0);
	xTaskCreatePinnedToCore(TASK_Gui, "gui", 8192, nullptr, 2, nullptr, 1);
}

static void SavePageIfChanged() {
	static bool pending;
	static uint32_t since;
	static uint8_t page, hub;
	uint8_t p, h;
	if (Telemetry_TakePageToSave(&p, &h)) {
		pending = true;
		since = millis();
		page = p;
		hub = h;
	}
	if (pending && millis() - since >= PAGE_SAVE_DELAY_MS) {
		pending = false;
		Preferences prefs;
		if (prefs.begin("display", false)) {
			prefs.putUChar("page", page);
			prefs.putUChar("hubPage", hub);
			prefs.end();
		}
	}
}

/* settings page: brightness right away, NVS once nothing changed for a moment */
static void SaveSettingsIfChanged() {
	static bool pending;
	static uint32_t since;
	static dash_settings_t set;
	dash_settings_t s;
	bool changed = false;
	if (lvgl_port_lock(-1)) {
		changed = ui_settings_take(&s);
		lvgl_port_unlock();
	}
	if (changed) {
		if (s.brightness != set.brightness || !pending) {
			display_set_brightness(s.brightness);
		}
		set = s;
		pending = true;
		since = millis();
	}
	if (pending && millis() - since >= SETTINGS_SAVE_DELAY_MS) {
		pending = false;
		Preferences prefs;
		if (prefs.begin("display", false)) {
			prefs.putBytes("settings", &set, sizeof(set));
			prefs.end();
		}
	}
}

void loop() {
	static uint32_t last;
	SavePageIfChanged();
	SaveSettingsIfChanged();
	if (millis() - last >= 5000) {
		last = millis();
		Serial.printf("CAN frames: %lu, free heap: %lu, PSRAM: %lu\n", (unsigned long) Telemetry_FrameCount(),
		              (unsigned long) ESP.getFreeHeap(), (unsigned long) ESP.getFreePsram());
	}
	vTaskDelay(pdMS_TO_TICKS(100));
}
