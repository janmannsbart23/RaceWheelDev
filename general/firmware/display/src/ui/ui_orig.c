/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_orig.c - the two original dashboards (SquareLine, folder orig/) as pages
 *
 * Logic taken over from lvgl_v9_sw_rotation/lvgl_sw_rotation.c (updateMainScreen/updateSecondScreen),
 * fixed on the way:
 *   - "Last Lap" showed the fastest lap, times without leading zeros ("1:5.34")
 *   - engine map popup showed "Map - 256"
 *   - tyre tile toggles pressure / temperature on tap (the callback was never registered)
 *   - texts are only set when they change
 * The original pages have their own pop-ups (setting changed, pit lane), the
 * shared overlays from ui_overlays.c are off on these pages.
 */
#include <stdlib.h>
#include <string.h>
#include "ui_internal.h"
#include "orig/ui.h"

#define CHANGE_PANEL_SHOW_TIME 2000

lv_obj_t *ui_orig_parent;

static uint8_t s_tyre_mode;          /* 0 pressure, 1 brake temperature, 2 wear (no data) */
static bool s_prev_valid;
static uint8_t s_prev[5];
static uint32_t s_change_ts;
static bool s_change_main, s_change_second;

static void tyre_clicked(lv_event_t *e) {
	(void) e;
	s_tyre_mode = (uint8_t) ((s_tyre_mode + 1u) % 3u);
	static const char *const names[3] = { "TYRE PRESSURE", "TYRE TEMP", "TYRE WEAR" };
	lv_label_set_text(ui_tyreStatName, names[s_tyre_mode]);
}

static lv_obj_t *page(lv_obj_t *scr) {
	lv_obj_t *p = ui_box(scr, 0, 0, UI_W, UI_H, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(p, LV_OPA_TRANSP, 0);
	return p;
}

lv_obj_t *ui_orig_main_create(lv_obj_t *scr) {
	ui_orig_parent = page(scr);
	ui_MainScreen_screen_init();
	lv_obj_add_flag(ui_containerTyreInfo, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_add_event_cb(ui_containerTyreInfo, tyre_clicked, LV_EVENT_CLICKED, NULL);
	lv_obj_add_flag(ui_panelSettingsChange, LV_OBJ_FLAG_HIDDEN);
	lv_obj_add_flag(ui_labelSettingsChange, LV_OBJ_FLAG_HIDDEN);
	return ui_orig_parent;
}

/* Sector bar of the SecondScreen: across below the logo, between delta and gear (draft 1b) */
#define SEC_X 170   /* room for a two-digit delta on the left (e.g. "+12.345") */
#define SEC_Y 70
#define SEC_W 153
#define SEC_H 42
#define SEC_GAP 8

static const ui_sectorbar_style_t SEC_STYLE = {
	.font_name = &ui_font_FATMR14, .font_val = &ui_font_FATMR28, .radius = 12, .val_dy = 1,
	.best = 0x8A2BE2, .faster = 0x00FF00, .slower = 0xFFFF00,   /* strong colours as in the original */
	.empty_bg = 0x1A1A1A, .old_bg = 0x262828, .dim_text = 0x5A5A5A,
};
static ui_sectorbar_t s_secbar;

lv_obj_t *ui_orig_second_create(lv_obj_t *scr) {
	ui_orig_parent = page(scr);
	ui_SecondScreen_screen_init();
	lv_obj_add_flag(ui_sspanelSettingsChange, LV_OBJ_FLAG_HIDDEN);
	lv_obj_add_flag(ui_sslabelSettingsChange, LV_OBJ_FLAG_HIDDEN);
	/* logo a bit higher so it has room above the sector bar (SquareLine: y -194) */
	lv_obj_set_y(ui_ssbackgroundLogo, -206);
	ui_sectorbar_create(&s_secbar, ui_SecondScreen, SEC_X, SEC_Y, SEC_W, SEC_H, SEC_GAP, &SEC_STYLE);
	/* settings popup and pit lane stay above the bar */
	lv_obj_move_foreground(ui_sspanelSettingsChange);
	lv_obj_move_foreground(ui_sslabelSettingsChange);
	return ui_orig_parent;
}

/* ---------------------------------------------------------------- shared parts */
static const char *const MM_BOTH[8] = { "TC | ABS", "MAP | BBAL", "RLGC | DASH", "WPR | LGT",
                                        "FUN1 | FUN2", "Page | - ", "CLUTCH SETUP", "SETTINGS" };

static uint32_t flag_hex(uint8_t f, bool *any) {
	*any = true;
	if (f & DASH_FLAG_YELLOW) return 0xEBFF00;
	if (f & DASH_FLAG_BLUE) return 0x0000FF;
	if (f & DASH_FLAG_GREEN) return 0x007900;
	if (f & DASH_FLAG_WHITE) return 0xFFFFFF;
	if (f & DASH_FLAG_BLACK) return 0x000000;
	if (f & DASH_FLAG_CHECKERED) return 0xFFFFFF;
	*any = false;
	return 0x000000;
}

static void fmt_delta(char *buf, size_t len, int32_t ms) {
	uint32_t a = (uint32_t) abs(ms);
	lv_snprintf(buf, len, "%s%u.%03u", ms < 0 ? "-" : "", (unsigned) (a / 1000u), (unsigned) (a % 1000u));
}

/* Setting changed? -> colour + value for the original popup; false = nothing changed */
static bool check_change(const dash_data_t *d, uint32_t *color, uint8_t *value) {
	const uint8_t cur[5] = { d->abs, d->tc, d->bbal, d->map, d->bitepoint };
	static const uint32_t col[5] = { 0x00CD00, 0x0000FF, 0xEBFF00, 0xFF0000, 0x0000AA };
	bool changed = false;
	if (!s_prev_valid || !d->telemetry_ok) {
		memcpy(s_prev, cur, sizeof(s_prev));
		s_prev_valid = true;
		return false;
	}
	for (int i = 0; i < 5; i++) {
		if (cur[i] != s_prev[i]) {
			s_prev[i] = cur[i];
			*color = col[i];
			*value = cur[i];
			changed = true;
		}
	}
	return changed;
}

static void show_change(lv_obj_t *panel, lv_obj_t *label, bool show, uint32_t color, uint8_t value) {
	if (show) {
		ui_set_hidden(panel, false);
		ui_set_hidden(label, false);
		lv_obj_set_style_bg_color(panel, lv_color_hex(color), 0);
		ui_set_textf(label, "%u", (unsigned) value);
	} else {
		ui_set_hidden(panel, true);
		ui_set_hidden(label, true);
	}
}

static char gear_char(char g) {
	return g == 0 ? '-' : (g == '0' ? 'N' : g);
}

/* ---------------------------------------------------------------- MainScreen */
void ui_orig_main_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	ui_set_text(ui_labelMMS, d->mode < 8 ? MM_BOTH[d->mode] : "-");

	ui_fmt_laptime(buf, sizeof(buf), d->best_lap_ms);
	ui_set_text(ui_labelFastestLaptime, buf);
	ui_fmt_laptime(buf, sizeof(buf), d->last_lap_ms);
	ui_set_text(ui_labelLastLapTime, buf);

	ui_set_textf(ui_labelRPM, "%u", (unsigned) d->rpm);
	ui_set_textf(ui_labelGEAR, "%c", gear_char(d->gear));
	ui_set_textf(ui_labelSPEED, "%u", (unsigned) d->speed);
	ui_set_textf(ui_labelSettingABS, "%u", (unsigned) d->abs);
	ui_set_textf(ui_labelSettingTC, "%u", (unsigned) d->tc);
	ui_set_textf(ui_labelSettingBBAL, "%u", (unsigned) d->bbal);
	ui_set_textf(ui_labelSettingMAP, "%u", (unsigned) d->map);
	lv_bar_set_value(ui_barBrake, d->brake, LV_ANIM_ON);
	lv_bar_set_value(ui_barThrottle, d->throttle, LV_ANIM_ON);

	for (int i = 0; i < 4; i++) {
		lv_obj_t *l = i == 0 ? ui_tyreLF : (i == 1 ? ui_tyreRF : (i == 2 ? ui_tyreLR : ui_tyreRR));
		if (s_tyre_mode == 0) {
			ui_set_textf(l, "%u.%02u", (unsigned) (d->tyre_press_c[i] / 100u), (unsigned) (d->tyre_press_c[i] % 100u));
		} else if (s_tyre_mode == 1) {
			ui_set_textf(l, "%u", (unsigned) d->brake_temp[i]);
		} else {
			ui_set_text(l, "-");
		}
	}

	fmt_delta(buf, sizeof(buf), d->delta_ms);
	ui_set_text(ui_labelTimeDelta, buf);
	ui_set_bg(ui_panelTimeDelta, lv_color_hex(d->delta_ms == 0 ? 0x000000 : (d->delta_ms > 0 ? 0xFF0000 : 0x00FF00)));

	ui_set_textf(ui_labelPOS, "%u", (unsigned) d->position);
	ui_set_textf(ui_labelLAP, "%u", (unsigned) d->lap);
	ui_set_textf(ui_labelFuel, "%u.%u / %u.%u", (unsigned) (d->fuel_laps_d / 10u), (unsigned) (d->fuel_laps_d % 10u),
	             (unsigned) (d->fuel_l_d / 10u), (unsigned) (d->fuel_l_d % 10u));
	ui_set_textf(ui_labelAirTemp, "%d.%d", d->air_temp_d / 10, abs(d->air_temp_d % 10));
	ui_set_textf(ui_labelRoadTemp, "%d.%d", d->road_temp_d / 10, abs(d->road_temp_d % 10));

	ui_set_hidden(ui_labelPSL, !(d->limiter && ((now / 250u) & 1u)));
	/* the original pages blink themselves (blinking used to come from the toggling limiter bit) */
	bool lim_blink = d->limiter && ((now / 250u) & 1u);
	bool pit_flash = d->in_pit && lim_blink;
	ui_set_hidden(ui_panelPSLActiveInPit1, !pit_flash);
	ui_set_hidden(ui_panelPSLActiveInPit2, !pit_flash);
	if (pit_flash) {
		ui_set_bg(ui_panelPSLActiveInPit1, lv_color_hex(0xFF00E6));
		ui_set_bg(ui_panelPSLActiveInPit2, lv_color_hex(0xFF00E6));
	}
	ui_set_hidden(ui_panelPitLimiterInPit, !d->in_pit);
	ui_set_hidden(ui_textPitLimiterCurrentSpeed, !d->in_pit);
	ui_set_hidden(ui_labelPitLimiterSpeedLimitMax, !d->in_pit);
	if (d->in_pit) {
		ui_set_textf(ui_labelPitLimiterSpeedLimitMax, "%c", gear_char(d->gear));
		ui_set_textf(ui_textPitLimiterCurrentSpeed, "%u", (unsigned) d->speed);
	}

	bool any;
	uint32_t fc = flag_hex(d->flags, &any);
	ui_set_bg(ui_containerFlag, lv_color_hex(fc));
	ui_set_hidden(ui_labelTC, !d->tc_active);
	ui_set_hidden(ui_labelTC1, !d->abs_active);

	uint32_t col;
	uint8_t val;
	if (check_change(d, &col, &val)) {
		s_change_ts = now;
		show_change(ui_panelSettingsChange, ui_labelSettingsChange, true, col, val);
		s_change_main = true;
	} else if (s_change_main && now - s_change_ts > CHANGE_PANEL_SHOW_TIME) {
		show_change(ui_panelSettingsChange, ui_labelSettingsChange, false, 0, 0);
		s_change_main = false;
	}
}

/* ---------------------------------------------------------------- SecondScreen */
static const char *const MM_1[8] = { "TC", "MAP", "RLGC", "WIPER", "FUN1", "PAGE", "CLUTCH", "SETTINGS" };
static const char *const MM_2[8] = { "ABS", "BBAL", "DASH", "LIGHT", "FUN2", "-", "SETUP", "-" };

void ui_orig_second_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	ui_set_text(ui_sstextMM1Setting, d->mode < 8 ? MM_1[d->mode] : "-");
	ui_set_text(ui_sstextMM2Setting, d->mode < 8 ? MM_2[d->mode] : "-");

	ui_fmt_laptime(buf, sizeof(buf), d->best_lap_ms);
	ui_set_text(ui_sstextFastestLap, buf);
	ui_fmt_laptime(buf, sizeof(buf), d->last_lap_ms);
	ui_set_text(ui_sstextLastLap, buf);

	ui_set_textf(ui_sstextRPM, "%u", (unsigned) d->rpm);
	ui_set_textf(ui_sstextGear, "%c", gear_char(d->gear));
	ui_set_textf(ui_sstextSpeed, "%u", (unsigned) d->speed);
	ui_set_textf(ui_sstextRPUR, "%u", (unsigned) d->abs);
	ui_set_textf(ui_sstextRPUL, "%u", (unsigned) d->tc);
	ui_set_textf(ui_sstextRPLL, "%u", (unsigned) d->bbal);
	if (d->map > 10) {
		ui_set_text(ui_sstextRPLR, "-");
	} else {
		ui_set_textf(ui_sstextRPLR, "%u", (unsigned) d->map);
	}
	lv_bar_set_value(ui_ssbarBrake, d->brake, LV_ANIM_ON);
	lv_bar_set_value(ui_ssbarThrottle, d->throttle, LV_ANIM_ON);

	fmt_delta(buf, sizeof(buf), d->delta_ms);
	ui_set_text(ui_sstextTimeDelta, buf);
	ui_sectorbar_update(&s_secbar, d->in_pit);   /* pit lane display sits below */
	ui_set_text_color(ui_sstextTimeDelta,
	                  lv_color_hex(d->delta_ms == 0 ? 0xFFFFFF : (d->delta_ms > 0 ? 0xFF0000 : 0x00FF00)));

	ui_set_textf(ui_sstextPOS, "%u", (unsigned) d->position);
	ui_set_textf(ui_sstextLAP, "%u", (unsigned) d->lap);
	ui_set_textf(ui_sstextFuelLaps, "%u.%u", (unsigned) (d->fuel_laps_d / 10u), (unsigned) (d->fuel_laps_d % 10u));
	ui_set_textf(ui_sstextFuelLiter, "%u.%u", (unsigned) (d->fuel_l_d / 10u), (unsigned) (d->fuel_l_d % 10u));

	/* the original pages blink themselves (blinking used to come from the toggling limiter bit) */
	bool lim_blink = d->limiter && ((now / 250u) & 1u);
	bool pit_flash = d->in_pit && lim_blink;
	ui_set_hidden(ui_sspanelPSLActiveInPit1, !pit_flash);
	ui_set_hidden(ui_sspanelPSLActiveInPit2, !pit_flash);
	if (pit_flash) {
		ui_set_bg(ui_sspanelPSLActiveInPit1, lv_color_hex(0xFF00E6));
		ui_set_bg(ui_sspanelPSLActiveInPit2, lv_color_hex(0xFF00E6));
	}
	ui_set_hidden(ui_sspanelPitLimiterInPit, !d->in_pit);
	ui_set_hidden(ui_sstextPitLimiterCurrentSpeed, !d->in_pit);
	ui_set_hidden(ui_sslabelPitLimiterSpeedLimitMax, !d->in_pit);
	if (d->in_pit) {
		ui_set_textf(ui_sslabelPitLimiterSpeedLimitMax, "%c", gear_char(d->gear));
		ui_set_textf(ui_sstextPitLimiterCurrentSpeed, "%u", (unsigned) d->speed);
	}

	bool any;
	uint32_t fc = flag_hex(d->flags, &any);
	ui_set_hidden(ui_sspanelFlag, !any);
	ui_set_bg(ui_sspanelFlag, lv_color_hex(fc));

	uint32_t col;
	uint8_t val;
	if (check_change(d, &col, &val)) {
		s_change_ts = now;
		show_change(ui_sspanelSettingsChange, ui_sslabelSettingsChange, true, col, val);
		s_change_second = true;
	} else if (s_change_second && now - s_change_ts > CHANGE_PANEL_SHOW_TIME) {
		show_change(ui_sspanelSettingsChange, ui_sslabelSettingsChange, false, 0, 0);
		s_change_second = false;
	}
}
