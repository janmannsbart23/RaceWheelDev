/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_a.c - style A "round gauge": large RPM arc like in a road car
 *
 *   centre: arc 0..9 (x1000) with red zone from 8, gear + speed inside the arc
 *   left:   delta, last / best lap, bottom position / lap - text only, no tiles
 *   right:  TC / ABS (accent colour) / BB / MAP, bottom fuel with bar
 */
#include "ui_internal.h"

#define A_BG      lv_color_hex(0x0C0C0E)
#define A_ACC     lv_color_hex(0xFF6A13)
#define A_DIM     lv_color_hex(0x8C8C94)
#define A_TRACK   lv_color_hex(0x232327)
#define A_CX      400
#define A_CY      252
#define A_R       186

static lv_obj_t *s_page, *s_arc, *s_gear, *s_speed, *s_rpm;
static lv_obj_t *s_delta, *s_last, *s_best, *s_pos, *s_lap;
static lv_obj_t *s_set[4], *s_set_cap[2], *s_fuel, *s_fuel_cap, *s_fuel_bar;
static lv_style_t s_red_items, s_red_main;

static lv_obj_t *cap(lv_obj_t *p, const char *t, int32_t x, int32_t y, lv_text_align_t al, int32_t w) {
	lv_obj_t *l = ui_label(p, &font_txt_s, A_DIM, t);
	lv_obj_set_style_text_letter_space(l, 2, 0);
	lv_obj_set_style_text_align(l, al, 0);
	lv_obj_set_width(l, w);
	lv_obj_set_pos(l, x, y);
	return l;
}

static lv_obj_t *val(lv_obj_t *p, const lv_font_t *f, lv_color_t c, int32_t x, int32_t y, lv_text_align_t al, int32_t w) {
	lv_obj_t *l = ui_label(p, f, c, "-");
	lv_obj_set_style_text_align(l, al, 0);
	lv_obj_set_width(l, w);
	lv_obj_set_pos(l, x, y);
	return l;
}

static lv_obj_t *arc(lv_obj_t *p, int32_t start, int32_t end, lv_color_t c, bool indicator) {
	lv_obj_t *a = lv_arc_create(p);
	lv_obj_remove_style_all(a);
	lv_obj_set_size(a, 2 * A_R + 16, 2 * A_R + 16);
	lv_obj_set_pos(a, A_CX - A_R - 8, A_CY - A_R - 8);
	lv_arc_set_bg_angles(a, start, end);
	lv_obj_set_style_arc_width(a, 16, LV_PART_MAIN);
	lv_obj_set_style_arc_color(a, c, LV_PART_MAIN);
	lv_obj_set_style_arc_opa(a, indicator ? LV_OPA_TRANSP : LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_arc_width(a, 16, LV_PART_INDICATOR);
	lv_obj_set_style_arc_color(a, A_ACC, LV_PART_INDICATOR);
	lv_obj_set_style_arc_rounded(a, true, LV_PART_INDICATOR);
	lv_obj_set_style_arc_opa(a, indicator ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_INDICATOR);
	lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
	lv_arc_set_range(a, 0, 100);
	lv_arc_set_value(a, 0);
	return a;
}

lv_obj_t *ui_page_a_create(lv_obj_t *scr) {
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, A_BG, 0);

	/* Arc: track, red zone (8..9 = 240..270° from the start), indicator */
	arc(s_page, 135, 45, A_TRACK, false);
	arc(s_page, 15, 45, lv_color_hex(0x5A1410), false);
	s_arc = arc(s_page, 135, 45, A_ACC, true);

	/* inner scale: 0..9, red from 8 */
	lv_obj_t *sc = lv_scale_create(s_page);
	lv_obj_set_size(sc, 340, 340);
	lv_obj_set_pos(sc, A_CX - 170, A_CY - 170);
	lv_scale_set_mode(sc, LV_SCALE_MODE_ROUND_INNER);
	lv_scale_set_range(sc, 0, 9);
	lv_scale_set_total_tick_count(sc, 19);
	lv_scale_set_major_tick_every(sc, 2);
	lv_scale_set_label_show(sc, true);
	lv_scale_set_angle_range(sc, 270);
	lv_scale_set_rotation(sc, 135);
	lv_obj_set_style_bg_opa(sc, LV_OPA_TRANSP, 0);
	lv_obj_set_style_arc_opa(sc, LV_OPA_TRANSP, LV_PART_MAIN);
	lv_obj_set_style_length(sc, 14, LV_PART_INDICATOR);
	lv_obj_set_style_line_width(sc, 3, LV_PART_INDICATOR);
	lv_obj_set_style_line_color(sc, lv_color_hex(0x6B6B73), LV_PART_INDICATOR);
	lv_obj_set_style_length(sc, 7, LV_PART_ITEMS);
	lv_obj_set_style_line_width(sc, 2, LV_PART_ITEMS);
	lv_obj_set_style_line_color(sc, lv_color_hex(0x3A3A40), LV_PART_ITEMS);
	lv_obj_set_style_text_font(sc, &font_txt_m, LV_PART_INDICATOR);
	lv_obj_set_style_text_color(sc, A_DIM, LV_PART_INDICATOR);
	lv_style_init(&s_red_main);
	lv_style_set_line_color(&s_red_main, lv_color_hex(0xFF3B30));
	lv_style_set_text_color(&s_red_main, lv_color_hex(0xFF3B30));
	lv_style_init(&s_red_items);
	lv_style_set_line_color(&s_red_items, lv_color_hex(0x8A1C16));
	lv_scale_section_t *sec = lv_scale_add_section(sc);
	lv_scale_section_set_range(sec, 8, 9);
	lv_scale_section_set_style(sec, LV_PART_INDICATOR, &s_red_main);
	lv_scale_section_set_style(sec, LV_PART_ITEMS, &s_red_items);

	/* centre */
	s_gear = val(s_page, &font_popup, lv_color_white(), 300, 140, LV_TEXT_ALIGN_CENTER, 200);
	s_speed = val(s_page, &font_num_l, C_TEXT, 300, 300, LV_TEXT_ALIGN_CENTER, 200);
	s_rpm = cap(s_page, "KM/H", 300, 376, LV_TEXT_ALIGN_CENTER, 200);

	/* links */
	cap(s_page, "DELTA", 24, 24, LV_TEXT_ALIGN_LEFT, 200);
	s_delta = val(s_page, &font_num_l, lv_color_hex(0x2EE07A), 24, 40, LV_TEXT_ALIGN_LEFT, 220);
	cap(s_page, "LAST", 24, 128, LV_TEXT_ALIGN_LEFT, 200);
	s_last = val(s_page, &font_txt_l, C_TEXT, 24, 144, LV_TEXT_ALIGN_LEFT, 200);
	cap(s_page, "BEST", 24, 196, LV_TEXT_ALIGN_LEFT, 200);
	s_best = val(s_page, &font_txt_l, lv_color_hex(0xC27DFF), 24, 212, LV_TEXT_ALIGN_LEFT, 200);
	cap(s_page, "POS", 24, 388, LV_TEXT_ALIGN_LEFT, 80);
	s_pos = val(s_page, &font_num_m, C_TEXT, 24, 404, LV_TEXT_ALIGN_LEFT, 90);
	cap(s_page, "LAP", 120, 388, LV_TEXT_ALIGN_LEFT, 80);
	s_lap = val(s_page, &font_num_m, C_TEXT, 120, 404, LV_TEXT_ALIGN_LEFT, 90);

	/* right */
	static const char *const n[4] = { "TC", "ABS", "BB", "MAP" };
	for (int i = 0; i < 4; i++) {
		int32_t x = 576 + (i % 2) * 108;
		int32_t y = 24 + (i / 2) * 76;
		lv_obj_t *c = cap(s_page, n[i], x, y, LV_TEXT_ALIGN_RIGHT, 100);
		if (i < 2) {
			lv_obj_set_style_text_color(c, A_ACC, 0);
			s_set_cap[i] = c;
		}
		s_set[i] = val(s_page, &font_num_m, C_TEXT, x, y + 16, LV_TEXT_ALIGN_RIGHT, 100);
	}
	s_fuel_cap = cap(s_page, "FUEL", 576, 370, LV_TEXT_ALIGN_RIGHT, 200);
	s_fuel = val(s_page, &font_num_m, C_TEXT, 576, 386, LV_TEXT_ALIGN_RIGHT, 200);
	s_fuel_bar = ui_hbar(s_page, 576, 444, 200, 6, A_TRACK, A_ACC);
	return s_page;
}

void ui_page_a_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	bool shift = d->rpm_pct >= 97;
	bool blink = (now / 70u) & 1u;
	lv_arc_set_value(s_arc, d->rpm_pct);
	lv_obj_set_style_arc_color(s_arc, shift ? (blink ? C_BLUE : C_RED) : A_ACC, LV_PART_INDICATOR);

	char g[2] = { ui_gear_char(d->gear), 0 };
	ui_set_text(s_gear, g);
	ui_set_textf(s_speed, "%u", (unsigned) d->speed);
	ui_set_textf(s_rpm, "KM/H  %u", (unsigned) d->rpm);

	ui_fmt_delta(buf, sizeof(buf), d->delta_ms, 3);
	ui_set_text(s_delta, buf);
	ui_set_text_color(s_delta, d->delta_ms > 0 ? C_RED : (d->delta_ms < 0 ? lv_color_hex(0x2EE07A) : C_TEXT));
	ui_fmt_laptime(buf, sizeof(buf), d->last_lap_ms);
	ui_set_text(s_last, buf);
	ui_fmt_laptime(buf, sizeof(buf), d->best_lap_ms);
	ui_set_text(s_best, buf);
	ui_set_textf(s_pos, "P%u", (unsigned) d->position);
	ui_set_textf(s_lap, "%u", (unsigned) d->lap);

	const uint8_t v[4] = { d->tc, d->abs, d->bbal, d->map };
	const bool act[2] = { d->tc_active, d->abs_active };
	bool slow = (now / 120u) & 1u;
	for (int i = 0; i < 4; i++) {
		ui_set_textf(s_set[i], "%u", (unsigned) v[i]);
		if (i < 2) {
			ui_set_text_color(s_set[i], (act[i] && slow) ? A_ACC : C_TEXT);
		}
	}
	ui_set_textf(s_fuel_cap, "FUEL  %u.%u LAPS", (unsigned) (d->fuel_laps_d / 10u), (unsigned) (d->fuel_laps_d % 10u));
	ui_set_textf(s_fuel, "%u.%u L", (unsigned) (d->fuel_l_d / 10u), (unsigned) (d->fuel_l_d % 10u));
	/* bar: fuel laps, full = 15 laps */
	uint32_t pct = d->fuel_laps_d >= 150 ? 100u : (uint32_t) d->fuel_laps_d * 100u / 150u;
	lv_bar_set_value(s_fuel_bar, (int32_t) pct, LV_ANIM_OFF);
	(void) s_set_cap;
}
