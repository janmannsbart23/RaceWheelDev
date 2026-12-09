/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_settings.c - multiswitch position 7 with three tabs (since 1.8.0), switched by holding the left
 * encoder push button for 1 s; turning the multiswitch to position 7 always starts with SETTINGS:
 *   SETTINGS  which notifications appear, banner time, display brightness. Two columns of five fields,
 *             the selected one has a cyan frame. Push = next field, turn = change (on/off: right = on).
 *   INFO      versions and state of the wheel nodes, radio and CAN figures (ui_page_info.c)
 *   TEST      every input of the wheel lights up while it is used (ui_page_test.c)
 * Changing a notification field shows an example banner. The firmware stores the values in NVS
 * (ui_settings_take) and sets the brightness. Also here: the settings themselves (ui_settings_*) and the
 * multiswitch strip at the bottom of the setup pages.
 */
#include <stdio.h>
#include <string.h>
#include "ui_internal.h"
#include "notify.h"

/* ---------------------------------------------------------------- settings */
static dash_settings_t s_set;
static bool s_set_init, s_set_dirty;

void ui_settings_defaults(dash_settings_t *s) {
	memset(s, 0, sizeof(*s));
	s->version = DASH_SETTINGS_VERSION;
	s->lap = DASH_LAP_EVERY;
	s->fuel_laps = 2;
	s->lap_invalid = 1;
	s->position = 1;
	s->tyre_hot = 110;
	s->brake_hot_10 = 80;
	s->flags = 1;
	s->link = 1;
	s->banner_s = 3;
	s->brightness = 100;
}

static void clamp(dash_settings_t *s) {
	if (s->lap > DASH_LAP_EVERY) s->lap = DASH_LAP_EVERY;
	if (s->fuel_laps > 5) s->fuel_laps = 5;
	s->lap_invalid = s->lap_invalid ? 1 : 0;
	s->position = s->position ? 1 : 0;
	s->flags = s->flags ? 1 : 0;
	s->link = s->link ? 1 : 0;
	if (s->tyre_hot && (s->tyre_hot < 80 || s->tyre_hot > 140)) s->tyre_hot = 110;
	if (s->brake_hot_10 && (s->brake_hot_10 < 30 || s->brake_hot_10 > 120)) s->brake_hot_10 = 80;
	if (s->banner_s < 2 || s->banner_s > 6) s->banner_s = 3;
	if (s->brightness < 10 || s->brightness > 100) s->brightness = 100;
	if (s->race_gear_view >= DASH_GEAR_VIEW_COUNT) s->race_gear_view = DASH_GEAR_VIEW_GEAR;
	if (s->race_tyre_view >= DASH_TYRE_VIEW_COUNT) s->race_tyre_view = DASH_TYRE_VIEW_TYRES;
	if (s->shift_cue >= DASH_SHIFT_COUNT) s->shift_cue = DASH_SHIFT_FRAME;
}

const dash_settings_t *ui_settings(void) {
	if (!s_set_init) {
		ui_settings_defaults(&s_set);
		s_set_init = true;
	}
	return &s_set;
}

void ui_settings_set(const dash_settings_t *s) {
	if (s->version != DASH_SETTINGS_VERSION) {
		ui_settings_defaults(&s_set);
	} else {
		s_set = *s;
		clamp(&s_set);
	}
	s_set_init = true;
}

void ui_settings_update(const dash_settings_t *s) {
	s_set = *s;
	s_set.version = DASH_SETTINGS_VERSION;
	clamp(&s_set);
	s_set_init = true;
	s_set_dirty = true;
}

bool ui_settings_take(dash_settings_t *out) {
	if (!s_set_dirty) {
		return false;
	}
	s_set_dirty = false;
	*out = s_set;
	return true;
}

/* ---------------------------------------------------------------- fields */
typedef enum {
	F_LAP, F_FUEL, F_INVALID, F_POSITION, F_TYRES,
	F_BRAKES, F_FLAGS, F_LINK, F_BANNER, F_BRIGHT, F_SHIFT,
	F_COUNT
} field_t;

static const char *const FIELD_NAME[F_COUNT] = {
	"LAP TIMES", "LOW FUEL", "LAP INVALID", "POSITION", "TYRES HOT",
	"BRAKES HOT", "FLAGS", "LINK LOST", "BANNER TIME", "BRIGHTNESS", "SHIFT CUE",
};
/* example banner while changing the field, -1 = none */
static const int FIELD_PREVIEW[F_COUNT] = {
	NT_BEST, NT_FUEL, NT_INVALID, NT_POSITION, NT_TYRES, NT_BRAKES, NT_FLAG, NT_LINK, NT_LAP, -1, -1,
};

static bool is_on(field_t f) {
	const dash_settings_t *s = ui_settings();
	switch (f) {
	case F_LAP: return s->lap != DASH_LAP_OFF;
	case F_FUEL: return s->fuel_laps != 0;
	case F_INVALID: return s->lap_invalid;
	case F_POSITION: return s->position;
	case F_TYRES: return s->tyre_hot != 0;
	case F_BRAKES: return s->brake_hot_10 != 0;
	case F_FLAGS: return s->flags;
	case F_LINK: return s->link;
	case F_SHIFT: return s->shift_cue != DASH_SHIFT_OFF;
	default: return true;
	}
}

static void field_text(field_t f, char *buf, size_t len) {
	const dash_settings_t *s = ui_settings();
	switch (f) {
	case F_LAP: snprintf(buf, len, "%s", s->lap == DASH_LAP_EVERY ? "EVERY LAP" : s->lap == DASH_LAP_BEST ? "BEST ONLY" : "OFF"); break;
	case F_FUEL:
		if (s->fuel_laps == 0) snprintf(buf, len, "OFF");
		else snprintf(buf, len, "%u LAP%s", (unsigned) s->fuel_laps, s->fuel_laps == 1 ? "" : "S");
		break;
	case F_TYRES:
		if (s->tyre_hot == 0) snprintf(buf, len, "OFF");
		else snprintf(buf, len, "> %u\xC2\xB0" "C", (unsigned) s->tyre_hot);
		break;
	case F_BRAKES:
		if (s->brake_hot_10 == 0) snprintf(buf, len, "OFF");
		else snprintf(buf, len, "> %u\xC2\xB0" "C", (unsigned) s->brake_hot_10 * 10u);
		break;
	case F_BANNER: snprintf(buf, len, "%u S", (unsigned) s->banner_s); break;
	case F_BRIGHT: snprintf(buf, len, "%u %%", (unsigned) s->brightness); break;
	case F_SHIFT:
		snprintf(buf, len, "%s", s->shift_cue == DASH_SHIFT_OFF ? "OFF" : s->shift_cue == DASH_SHIFT_BLINK ? "FRAME + FLASH" : "FRAME");
		break;
	default: snprintf(buf, len, "%s", is_on(f) ? "ON" : "OFF"); break;
	}
}

static int step_list(int v, int steps, int off, int lo, int hi, int step) {
	/* 0 = off, then lo..hi in steps */
	int idx = v == off ? 0 : (v - lo) / step + 1;
	int n = (hi - lo) / step + 2;
	idx += steps;
	if (idx < 0) idx = 0;
	if (idx > n - 1) idx = n - 1;
	return idx == 0 ? off : lo + (idx - 1) * step;
}

static int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

/* shift cue turned in the order OFF - FRAME - FRAME + FLASH (stored values: DASH_SHIFT_*) */
static const uint8_t SHIFT_ORDER[DASH_SHIFT_COUNT] = { DASH_SHIFT_OFF, DASH_SHIFT_FRAME, DASH_SHIFT_BLINK };
static uint8_t shift_step(uint8_t v, int steps) {
	int idx = 0;
	for (int i = 0; i < (int) DASH_SHIFT_COUNT; i++) {
		if (SHIFT_ORDER[i] == v) idx = i;
	}
	return SHIFT_ORDER[clampi(idx + steps, 0, DASH_SHIFT_COUNT - 1)];
}

static void change(field_t f, int steps) {
	dash_settings_t *s = &s_set;
	ui_settings();
	switch (f) {
	case F_LAP: s->lap = (uint8_t) clampi(s->lap + steps, 0, DASH_LAP_EVERY); break;
	case F_FUEL: s->fuel_laps = (uint8_t) clampi(s->fuel_laps + steps, 0, 5); break;
	case F_INVALID: s->lap_invalid = steps > 0; break;
	case F_POSITION: s->position = steps > 0; break;
	case F_TYRES: s->tyre_hot = (uint8_t) step_list(s->tyre_hot, steps, 0, 90, 130, 5); break;
	case F_BRAKES: s->brake_hot_10 = (uint8_t) step_list(s->brake_hot_10, steps, 0, 40, 100, 5); break;
	case F_FLAGS: s->flags = steps > 0; break;
	case F_LINK: s->link = steps > 0; break;
	case F_BANNER: s->banner_s = (uint8_t) clampi(s->banner_s + steps, 2, 6); break;
	case F_BRIGHT: s->brightness = (uint8_t) clampi(s->brightness + steps * 10, 10, 100); break;
	case F_SHIFT: s->shift_cue = shift_step(s->shift_cue, steps); break;
	default: break;
	}
	s_set_dirty = true;
}

/* ---------------------------------------------------------------- input */
#define TAB_HOLD_MS 1000u
typedef enum { TAB_SETTINGS, TAB_INFO, TAB_TEST, TAB_COUNT } tab_t;

static field_t s_field;
static tab_t s_tab;
static uint16_t s_last_enc;
static bool s_enc_init, s_push_prev, s_was_active, s_long_fired, s_test_reset;
static uint32_t s_push_ms, s_preview_ms;

void ui_page_settings_track(const dash_data_t *d, uint32_t now, bool active) {
	if (!active) {
		s_enc_init = false;
		s_was_active = false;
		s_push_prev = d->enc_push;
		s_long_fired = d->enc_push;   /* a push held while turning to position 7 does not switch the tab */
		return;
	}
	if (!s_was_active) {
		s_was_active = true;
		s_tab = TAB_SETTINGS;
	}
	if (d->enc_push && !s_push_prev) {
		s_push_ms = now;
		s_long_fired = false;
	}
	if (d->enc_push && !s_long_fired && now - s_push_ms >= TAB_HOLD_MS) {
		s_long_fired = true;   /* hold 1 s: next tab */
		s_tab = (tab_t) ((s_tab + 1) % TAB_COUNT);
		s_test_reset = true;
	}
	if (!d->enc_push && s_push_prev && !s_long_fired && s_tab == TAB_SETTINGS) {
		s_field = (field_t) ((s_field + 1) % F_COUNT);
	}
	s_push_prev = d->enc_push;
	if (!s_enc_init) {
		s_enc_init = true;
		s_last_enc = d->enc_count;
		return;
	}
	int steps = (int16_t) (uint16_t) (d->enc_count - s_last_enc);
	s_last_enc = d->enc_count;
	if (steps == 0 || s_tab != TAB_SETTINGS) {
		return;
	}
	change(s_field, steps);
	/* example banner, not for every single step */
	if (FIELD_PREVIEW[s_field] >= 0 && is_on(s_field) && now - s_preview_ms >= 1500u) {
		s_preview_ms = now;
		ui_notify_preview(FIELD_PREVIEW[s_field]);
	}
}

/* ---------------------------------------------------------------- page */
#define ST_COL_W 368
#define ST_ROW_H 46      /* left 5 fields (notifications), right 6 (more notifications, display) */
#define ST_ROW_GAP 10
#define ST_LEFT  5
#define ST_X0    24
#define ST_X1    (UI_W - 24 - ST_COL_W)
#define ST_Y0    74

static lv_obj_t *s_page, *s_tile[F_COUNT], *s_name[F_COUNT], *s_val[F_COUNT], *s_footer;
static lv_obj_t *s_title, *s_tabs[TAB_COUNT], *s_view[TAB_COUNT], *s_hint_l, *s_hint_r;
static const char *const TAB_NAME[TAB_COUNT] = { "SETTINGS", "INFO", "TEST" };
static const char *const TAB_TITLE[TAB_COUNT] = { "SETTINGS", "SYSTEM INFO", "BUTTON TEST" };

lv_obj_t *ui_page_settings_create(lv_obj_t *scr) {
	ui_settings();
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, C_BG, 0);
	/* tab SETTINGS */
	s_view[TAB_SETTINGS] = ui_box(s_page, 0, 0, UI_W, UI_H, C_BG, 0);
	lv_obj_set_style_bg_opa(s_view[TAB_SETTINGS], LV_OPA_TRANSP, 0);
	lv_obj_t *v = s_view[TAB_SETTINGS];
	lv_obj_t *c0 = ui_label(v, &font_txt_s, C_CYAN, "NOTIFICATIONS");
	lv_obj_set_pos(c0, ST_X0 + 2, 62);
	lv_obj_t *c1 = ui_label(v, &font_txt_s, C_CYAN, "MORE NOTIFICATIONS  /  DISPLAY");
	lv_obj_set_pos(c1, ST_X1 + 2, 62);

	for (int i = 0; i < F_COUNT; i++) {
		int32_t x = i < ST_LEFT ? ST_X0 : ST_X1;
		int32_t y = ST_Y0 + 8 + (i < ST_LEFT ? i : i - ST_LEFT) * (ST_ROW_H + ST_ROW_GAP);
		s_tile[i] = ui_tile(v, x, y, ST_COL_W, ST_ROW_H);
		s_name[i] = ui_label(s_tile[i], &font_txt_m, C_TEXT_DIM, FIELD_NAME[i]);
		lv_obj_align(s_name[i], LV_ALIGN_LEFT_MID, 16, 0);
		s_val[i] = ui_label(s_tile[i], &font_txt_l, C_TEXT, "-");
		lv_obj_align(s_val[i], LV_ALIGN_RIGHT_MID, -16, 0);
	}
	/* tabs INFO and TEST */
	s_view[TAB_INFO] = ui_page_info_create(s_page);
	s_view[TAB_TEST] = ui_page_test_create(s_page);

	/* header: title, tab chips; bottom: hints and the multiswitch pill */
	s_title = ui_label(s_page, &font_txt_l, C_TEXT, "SETTINGS");
	lv_obj_set_style_text_letter_space(s_title, 2, 0);
	lv_obj_set_pos(s_title, 24, 14);
	int32_t x = UI_W - 24;
	for (int i = TAB_COUNT - 1; i >= 0; i--) {
		int32_t w = i == TAB_SETTINGS ? 112 : 76;
		x -= w;
		s_tabs[i] = ui_box(s_page, x, 16, w, 30, C_TILE_HI, 15);
		lv_obj_t *l = ui_label(s_tabs[i], &font_txt_m, C_TEXT_DIM, TAB_NAME[i]);
		lv_obj_center(l);
		x -= 8;
	}
	ui_box(s_page, 24, 58, UI_W - 48, 2, C_LINE, 1);
	s_hint_l = ui_label(s_page, &font_txt_s, C_TEXT_DIM, "");
	lv_obj_set_style_text_letter_space(s_hint_l, 1, 0);
	lv_obj_set_pos(s_hint_l, 24, UI_H - 38);
	s_hint_r = ui_label(s_page, &font_txt_s, C_TEXT_DIM, "HOLD PUSH 1 S:  NEXT TAB");
	lv_obj_set_style_text_letter_space(s_hint_r, 1, 0);
	lv_obj_align(s_hint_r, LV_ALIGN_BOTTOM_RIGHT, -24, -22);
	s_footer = ui_ms_footer_create(s_page);
	return s_page;
}

static void select_frame(lv_obj_t *o, bool sel) {
	lv_obj_set_style_border_color(o, sel ? C_CYAN : C_LINE, 0);
	lv_obj_set_style_border_width(o, sel ? 3 : 1, 0);
	lv_obj_set_style_border_opa(o, sel ? LV_OPA_COVER : LV_OPA_60, 0);
}

void ui_page_settings_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	if (s_test_reset) {
		s_test_reset = false;
		ui_page_test_reset(d);
	}
	for (int i = 0; i < TAB_COUNT; i++) {
		bool on = i == (int) s_tab;
		ui_set_hidden(s_view[i], !on);
		ui_set_bg(s_tabs[i], on ? C_CYAN : C_TILE_HI);
		ui_set_text_color(lv_obj_get_child(s_tabs[i], 0), on ? C_BG : C_TEXT_DIM);
	}
	ui_set_text(s_title, TAB_TITLE[s_tab]);
	ui_set_text(s_hint_l, s_tab == TAB_SETTINGS ? "PUSH  NEXT FIELD     TURN  CHANGE" : "");
	ui_ms_footer_update(s_footer, d->mode);
	if (s_tab == TAB_INFO) {
		ui_page_info_update(d, now);
		return;
	}
	if (s_tab == TAB_TEST) {
		ui_page_test_update(d, now);
		return;
	}
	for (int i = 0; i < F_COUNT; i++) {
		field_t f = (field_t) i;
		bool sel = f == s_field;
		field_text(f, buf, sizeof(buf));
		ui_set_text(s_val[i], buf);
		lv_obj_align(s_val[i], LV_ALIGN_RIGHT_MID, -16, 0);
		ui_set_text_color(s_val[i], !is_on(f) ? C_TEXT_MUTED : (sel ? C_CYAN : C_TEXT));
		ui_set_text_color(s_name[i], sel ? C_TEXT : C_TEXT_DIM);
		select_frame(s_tile[i], sel);
	}
}

/* ---------------------------------------------------------------- multiswitch position */
/* same pill as on the RACE page (ui_race.c: mode tile), bottom centre */
#define MF_W 220
#define MF_H 42

lv_obj_t *ui_ms_footer_create(lv_obj_t *parent) {
	lv_obj_t *f = ui_tile(parent, (UI_W - MF_W) / 2, UI_H - MF_H - 10, MF_W, MF_H);
	lv_obj_set_style_radius(f, MF_H / 2, 0);
	lv_obj_t *l = ui_label(f, &font_txt_m, C_TEXT, "-");
	lv_obj_center(l);
	return f;
}

void ui_ms_footer_update(lv_obj_t *footer, uint8_t mode) {
	lv_obj_t *l = lv_obj_get_child(footer, 0);
	ui_set_text(l, ui_mode_name(mode, 0));
	lv_obj_center(l);
}
