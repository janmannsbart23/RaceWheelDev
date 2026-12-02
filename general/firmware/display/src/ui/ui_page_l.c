/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_l.c - style L "delta traffic light": two thirds of the screen take the delta colour
 *
 *   left (520 px): green = faster than best, red = slower, grey = no delta;
 *                   huge delta, below it last / best lap
 *   right:         shift light, gear, speed/RPM, TC ABS BB MAP POS FUEL
 */
#include "ui_internal.h"

#define L_GREEN   lv_color_hex(0x2EE07A)
#define L_RED     lv_color_hex(0xFF3B30)
#define L_NEUTRAL lv_color_hex(0x3A3F45)
#define L_INK     lv_color_hex(0x06140B)
#define L_DIM     lv_color_hex(0x8A8A8A)
#define L_LEFT_W  520
#define L_SEGS    8

static lv_obj_t *s_page, *s_left, *s_word, *s_delta, *s_last, *s_best;
static lv_obj_t *s_left_caps[3];
static lv_obj_t *s_seg[L_SEGS], *s_gear, *s_speed, *s_rpm, *s_grid[6];

lv_obj_t *ui_page_l_create(lv_obj_t *scr) {
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, lv_color_hex(0x050505), 0);

	/* left: traffic light */
	s_left = ui_box(s_page, 0, 0, L_LEFT_W, UI_H, L_GREEN, 0);
	s_left_caps[0] = ui_label(s_left, &font_l_txt24, L_INK, "DELTA  -  BEST");
	lv_obj_set_style_text_letter_space(s_left_caps[0], 2, 0);
	lv_obj_set_pos(s_left_caps[0], 26, 20);
	s_word = ui_label(s_left, &font_l_txt24, L_INK, "");
	lv_obj_set_style_text_letter_space(s_word, 2, 0);
	lv_obj_align(s_word, LV_ALIGN_TOP_RIGHT, -26, 20);
	s_delta = ui_label(s_left, &font_l_big, L_INK, "0.00");
	lv_obj_align(s_delta, LV_ALIGN_LEFT_MID, 20, -10);

	s_left_caps[1] = ui_label(s_left, &font_l_txt18, L_INK, "LAST");
	lv_obj_set_pos(s_left_caps[1], 26, 384);
	s_last = ui_label(s_left, &font_l_num52, L_INK, "-");
	lv_obj_set_pos(s_last, 26, 400);
	s_left_caps[2] = ui_label(s_left, &font_l_txt18, L_INK, "BEST");
	lv_obj_set_width(s_left_caps[2], 240);
	lv_obj_set_style_text_align(s_left_caps[2], LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_pos(s_left_caps[2], L_LEFT_W - 266, 384);
	s_best = ui_label(s_left, &font_l_num52, L_INK, "-");
	lv_obj_set_width(s_best, 240);
	lv_obj_set_style_text_align(s_best, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_pos(s_best, L_LEFT_W - 266, 400);

	/* right */
	const int32_t rx = L_LEFT_W + 20;
	const int32_t rw = UI_W - L_LEFT_W - 40;
	int32_t sw = (rw - (L_SEGS - 1) * 4) / L_SEGS;
	for (int i = 0; i < L_SEGS; i++) {
		s_seg[i] = ui_box(s_page, rx + i * (sw + 4), 16, sw, 18, lv_color_hex(0x3A3A3A), 0);
	}
	s_gear = ui_label(s_page, &font_l_big, lv_color_white(), "N");
	lv_obj_set_pos(s_gear, rx - 4, 40);
	s_speed = ui_label(s_page, &font_l_num52, lv_color_white(), "0");
	lv_obj_set_width(s_speed, 130);
	lv_obj_set_style_text_align(s_speed, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_pos(s_speed, rx + rw - 130, 70);
	lv_obj_t *l = ui_label(s_page, &font_l_txt18, L_DIM, "KM/H");
	lv_obj_set_width(l, 130);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_pos(l, rx + rw - 130, 134);
	s_rpm = ui_label(s_page, &font_l_num30, lv_color_white(), "0");
	lv_obj_set_width(s_rpm, 130);
	lv_obj_set_style_text_align(s_rpm, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_pos(s_rpm, rx + rw - 130, 168);
	l = ui_label(s_page, &font_l_txt18, L_DIM, "RPM");
	lv_obj_set_width(l, 130);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_pos(l, rx + rw - 130, 204);

	static const char *const n[6] = { "TC", "ABS", "BB", "MAP", "POS", "FUEL" };
	int32_t cw = (rw - 14) / 2;
	for (int i = 0; i < 6; i++) {
		int32_t x = rx + (i % 2) * (cw + 14);
		int32_t y = 330 + (i / 2) * 44;
		lv_obj_t *c = ui_label(s_page, &font_l_txt24, L_DIM, n[i]);
		lv_obj_set_pos(c, x, y);
		s_grid[i] = ui_label(s_page, &font_l_txt24, lv_color_white(), "-");
		lv_obj_set_width(s_grid[i], cw);
		lv_obj_set_style_text_align(s_grid[i], LV_TEXT_ALIGN_RIGHT, 0);
		lv_obj_set_pos(s_grid[i], x, y);
	}
	return s_page;
}

void ui_page_l_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	int32_t ms = d->delta_ms;
	lv_color_t bg = ms < 0 ? L_GREEN : (ms > 0 ? L_RED : L_NEUTRAL);
	lv_color_t ink = ms == 0 ? lv_color_white() : L_INK;
	ui_set_bg(s_left, bg);
	ui_set_text(s_word, ms < 0 ? "FASTER" : (ms > 0 ? "SLOWER" : ""));
	lv_obj_align(s_word, LV_ALIGN_TOP_RIGHT, -26, 20);
	ui_fmt_delta(buf, sizeof(buf), ms, 2);
	ui_set_text(s_delta, buf);
	lv_obj_t *ink_objs[] = { s_word, s_delta, s_last, s_best, s_left_caps[0], s_left_caps[1], s_left_caps[2] };
	for (unsigned i = 0; i < sizeof(ink_objs) / sizeof(ink_objs[0]); i++) {
		ui_set_text_color(ink_objs[i], ink);
	}
	ui_fmt_laptime(buf, sizeof(buf), d->last_lap_ms);
	ui_set_text(s_last, buf);
	ui_fmt_laptime(buf, sizeof(buf), d->best_lap_ms);
	ui_set_text(s_best, buf);

	bool shift = d->rpm_pct >= 97;
	bool blink = (now / 70u) & 1u;
	for (int i = 0; i < L_SEGS; i++) {
		bool on = d->rpm_pct >= (uint8_t) ((i + 1) * 100 / L_SEGS);
		ui_set_bg(s_seg[i], shift ? (blink ? L_RED : lv_color_hex(0x3A3A3A)) : (on ? lv_color_white() : lv_color_hex(0x3A3A3A)));
	}
	char g[2] = { ui_gear_char(d->gear), 0 };
	ui_set_text(s_gear, g);
	ui_set_textf(s_speed, "%u", (unsigned) d->speed);
	ui_set_textf(s_rpm, "%u", (unsigned) d->rpm);

	bool slow = (now / 120u) & 1u;
	ui_set_textf(s_grid[0], "%u", (unsigned) d->tc);
	ui_set_textf(s_grid[1], "%u", (unsigned) d->abs);
	ui_set_textf(s_grid[2], "%u", (unsigned) d->bbal);
	ui_set_textf(s_grid[3], "%u", (unsigned) d->map);
	ui_set_textf(s_grid[4], "P%u", (unsigned) d->position);
	ui_set_textf(s_grid[5], "%u.%u", (unsigned) (d->fuel_l_d / 10u), (unsigned) (d->fuel_l_d % 10u));
	ui_set_text_color(s_grid[0], (d->tc_active && slow) ? L_GREEN : lv_color_white());
	ui_set_text_color(s_grid[1], (d->abs_active && slow) ? L_GREEN : lv_color_white());
}
