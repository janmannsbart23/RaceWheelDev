/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_f.c - style F "night race / neon": dark blue, glowing outlines in cyan and magenta
 *
 *   edges:  RPM as two vertical light columns     centre: gear in a glowing ring, speed, RPM
 *   left:   delta (glowing frame), last / best lap, position / lap
 *   right:  TC / ABS (cyan), BB / MAP (magenta), fuel with bar
 *
 * Glow = shadow (LVGL draws it in software, the shadow cache helps when the size stays the same).
 */
#include "ui_internal.h"

#define F_C1      lv_color_hex(0x00E5FF)
#define F_C2      lv_color_hex(0xFF2BD6)
#define F_TEXT    lv_color_hex(0xE8ECFF)
#define F_DIM     lv_color_hex(0x7F88B8)
#define F_TRACK   lv_color_hex(0x121734)
#define F_GOOD    lv_color_hex(0x3DFFA0)

static lv_obj_t *s_page, *s_bar[2], *s_ring, *s_gear, *s_speed, *s_rpm;
static lv_obj_t *s_delta, *s_last, *s_best, *s_pos, *s_lap;
static lv_obj_t *s_box[4], *s_val[4], *s_fuel, *s_fuel_cap, *s_fuel_bar;

static void glow(lv_obj_t *o, lv_color_t c, int32_t w, lv_opa_t opa) {
	lv_obj_set_style_shadow_width(o, w, 0);
	lv_obj_set_style_shadow_color(o, c, 0);
	lv_obj_set_style_shadow_opa(o, opa, 0);
}

static lv_obj_t *outline(int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t c) {
	lv_obj_t *b = ui_box(s_page, x, y, w, h, c, 12);
	lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(b, 2, 0);
	lv_obj_set_style_border_color(b, c, 0);
	glow(b, c, 14, LV_OPA_40);
	return b;
}

static lv_obj_t *cap(lv_obj_t *p, const char *t, int32_t x, int32_t y, lv_color_t c) {
	lv_obj_t *l = ui_label(p, &font_f_txt15, c, t);
	lv_obj_set_style_text_letter_space(l, 3, 0);
	lv_obj_set_pos(l, x, y);
	return l;
}

lv_obj_t *ui_page_f_create(lv_obj_t *scr) {
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, lv_color_hex(0x13183A), 0);
	lv_obj_set_style_bg_grad_color(s_page, lv_color_hex(0x070A1A), 0);
	lv_obj_set_style_bg_grad_dir(s_page, LV_GRAD_DIR_VER, 0);

	/* RPM columns */
	for (int i = 0; i < 2; i++) {
		s_bar[i] = ui_vbar(s_page, i ? UI_W - 34 : 16, 20, 18, 440, F_TRACK, F_C1);
		lv_obj_set_style_bg_grad_color(s_bar[i], F_C2, LV_PART_INDICATOR);
		lv_obj_set_style_bg_grad_dir(s_bar[i], LV_GRAD_DIR_VER, LV_PART_INDICATOR);
		lv_obj_set_style_bg_main_stop(s_bar[i], 60, LV_PART_INDICATOR);
	}

	/* glowing ring with gear */
	s_ring = ui_box(s_page, 270, 70, 260, 260, F_C1, 130);
	lv_obj_set_style_bg_opa(s_ring, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(s_ring, 4, 0);
	lv_obj_set_style_border_color(s_ring, F_C1, 0);
	glow(s_ring, F_C1, 28, LV_OPA_80);
	s_gear = ui_label(s_ring, &font_f_gear, F_TEXT, "N");
	lv_obj_align(s_gear, LV_ALIGN_CENTER, 0, 2);
	s_speed = ui_label(s_page, &font_f_num48, F_TEXT, "0");
	lv_obj_set_width(s_speed, 260);
	lv_obj_set_style_text_align(s_speed, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_pos(s_speed, 270, 346);
	s_rpm = ui_label(s_page, &font_f_txt15, F_DIM, "KM/H");
	lv_obj_set_style_text_letter_space(s_rpm, 4, 0);
	lv_obj_set_width(s_rpm, 260);
	lv_obj_set_style_text_align(s_rpm, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_pos(s_rpm, 270, 408);

	/* links */
	lv_obj_t *db = outline(56, 36, 190, 82, F_C1);
	cap(db, "DELTA", 12, 6, F_DIM);
	s_delta = ui_label(db, &font_f_num32, F_GOOD, "0.000");
	lv_obj_set_pos(s_delta, 12, 30);
	cap(s_page, "LAST", 68, 134, F_DIM);
	s_last = ui_label(s_page, &font_f_txt38, F_TEXT, "-");
	lv_obj_set_pos(s_last, 68, 150);
	cap(s_page, "BEST", 68, 206, F_C2);
	s_best = ui_label(s_page, &font_f_txt38, lv_color_hex(0xFF9CF0), "-");
	lv_obj_set_pos(s_best, 68, 222);
	cap(s_page, "POS", 68, 290, F_DIM);
	s_pos = ui_label(s_page, &font_f_txt38, F_TEXT, "-");
	lv_obj_set_pos(s_pos, 68, 306);
	cap(s_page, "LAP", 150, 290, F_DIM);
	s_lap = ui_label(s_page, &font_f_txt38, F_TEXT, "-");
	lv_obj_set_pos(s_lap, 150, 306);

	/* right */
	static const char *const n[4] = { "TC", "ABS", "BB", "MAP" };
	for (int i = 0; i < 4; i++) {
		lv_color_t c = i < 2 ? F_C1 : F_C2;
		s_box[i] = outline(554 + (i % 2) * 101, 36 + (i / 2) * 88, 89, 76, c);
		cap(s_box[i], n[i], 10, 6, F_DIM);
		s_val[i] = ui_label(s_box[i], &font_f_num32, F_TEXT, "-");
		lv_obj_set_pos(s_val[i], 10, 30);
	}
	s_fuel_cap = cap(s_page, "FUEL", 556, 224, F_DIM);
	s_fuel = ui_label(s_page, &font_f_txt38, F_TEXT, "-");
	lv_obj_set_pos(s_fuel, 556, 240);
	s_fuel_bar = ui_hbar(s_page, 556, 290, 188, 6, F_TRACK, F_C2);
	glow(s_fuel_bar, F_C2, 10, LV_OPA_60);
	return s_page;
}

void ui_page_f_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	bool shift = d->rpm_pct >= 97;
	bool blink = (now / 70u) & 1u;
	for (int i = 0; i < 2; i++) {
		lv_bar_set_value(s_bar[i], d->rpm_pct, LV_ANIM_OFF);
	}
	lv_color_t rc = shift && blink ? F_C2 : F_C1;
	lv_obj_set_style_border_color(s_ring, rc, 0);
	lv_obj_set_style_shadow_color(s_ring, rc, 0);

	char g[2] = { ui_gear_char(d->gear), 0 };
	ui_set_text(s_gear, g);
	ui_set_textf(s_speed, "%u", (unsigned) d->speed);
	ui_set_textf(s_rpm, "KM/H  -  %u RPM", (unsigned) d->rpm);

	ui_fmt_delta(buf, sizeof(buf), d->delta_ms, 3);
	ui_set_text(s_delta, buf);
	ui_set_text_color(s_delta, d->delta_ms > 0 ? lv_color_hex(0xFF5577) : (d->delta_ms < 0 ? F_GOOD : F_TEXT));
	ui_fmt_laptime(buf, sizeof(buf), d->last_lap_ms);
	ui_set_text(s_last, buf);
	ui_fmt_laptime(buf, sizeof(buf), d->best_lap_ms);
	ui_set_text(s_best, buf);
	ui_set_textf(s_pos, "P%u", (unsigned) d->position);
	ui_set_textf(s_lap, "%u", (unsigned) d->lap);

	const uint8_t v[4] = { d->tc, d->abs, d->bbal, d->map };
	const bool act[4] = { d->tc_active, d->abs_active, false, false };
	bool slow = (now / 120u) & 1u;
	for (int i = 0; i < 4; i++) {
		ui_set_textf(s_val[i], "%u", (unsigned) v[i]);
		lv_obj_set_style_bg_opa(s_box[i], (act[i] && slow) ? LV_OPA_50 : LV_OPA_TRANSP, 0);
	}
	ui_set_textf(s_fuel_cap, "FUEL  -  %u.%u LAPS", (unsigned) (d->fuel_laps_d / 10u), (unsigned) (d->fuel_laps_d % 10u));
	ui_set_textf(s_fuel, "%u.%u L", (unsigned) (d->fuel_l_d / 10u), (unsigned) (d->fuel_l_d % 10u));
	uint32_t pct = d->fuel_laps_d >= 150 ? 100u : (uint32_t) d->fuel_laps_d * 100u / 150u;
	lv_bar_set_value(s_fuel_bar, (int32_t) pct, LV_ANIM_OFF);
}
