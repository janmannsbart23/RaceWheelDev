/*
 * ui_page_b.c - style B "formula wheel": pitch black, full colour blocks, square
 *
 *   top:    15 shift light squares (green/red/blue), below a wide delta bar (±1 s)
 *   left:   TC (blue), ABS (yellow), position     centre: large gear, speed
 *   right:  BBAL (purple), MAP (red), fuel laps   bottom: last / best lap, lap
 */
#include "ui_internal.h"

#define B_GREEN   lv_color_hex(0x00D26A)
#define B_RED     lv_color_hex(0xFF1E1E)
#define B_BLUE    lv_color_hex(0x1F6BFF)
#define B_YELLOW  lv_color_hex(0xFFD400)
#define B_PURPLE  lv_color_hex(0xB400FF)
#define B_DARK    lv_color_hex(0x1A1A1A)
#define B_GREY    lv_color_hex(0x9A9A9A)
#define B_LIGHTS  15
#define B_DELTA_W 776
#define B_DELTA_RANGE_MS 1000

static lv_obj_t *s_page, *s_light[B_LIGHTS];
static lv_color_t s_light_on[B_LIGHTS], s_light_off[B_LIGHTS];
static lv_obj_t *s_dbar, *s_dval, *s_gear, *s_speed;
static lv_obj_t *s_tile[4], *s_tval[4], *s_tcap[4];
static lv_color_t s_tcol[4];
static lv_obj_t *s_pos, *s_fuel, *s_last, *s_best, *s_lap;

static lv_obj_t *block(int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t c) {
	return ui_box(s_page, x, y, w, h, c, 0);
}

static lv_obj_t *row_tile(int idx, int32_t x, int32_t y, const char *name, lv_color_t c, bool colored) {
	lv_obj_t *t = block(x, y, 200, 80, colored ? c : B_DARK);
	lv_obj_t *l = ui_label(t, &font_b_txt20, colored ? lv_color_black() : B_GREY, name);
	lv_obj_align(l, LV_ALIGN_LEFT_MID, 12, 0);
	lv_obj_t *v = ui_label(t, &font_b_num54, colored ? lv_color_black() : lv_color_white(), "-");
	lv_obj_align(v, LV_ALIGN_RIGHT_MID, -12, 2);
	if (idx >= 0) {
		s_tile[idx] = t;
		s_tval[idx] = v;
		s_tcap[idx] = l;
		s_tcol[idx] = c;
	}
	return v;
}

lv_obj_t *ui_page_b_create(lv_obj_t *scr) {
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, lv_color_black(), 0);

	/* Schaltlichter */
	for (int i = 0; i < B_LIGHTS; i++) {
		s_light_on[i] = i < 5 ? B_GREEN : (i < 10 ? B_RED : B_BLUE);
		s_light_off[i] = lv_color_mix(s_light_on[i], lv_color_black(), 40);
		s_light[i] = block(12 + i * 52, 12, 46, 22, s_light_off[i]);
	}

	/* delta bar */
	lv_obj_t *strip = block(12, 44, B_DELTA_W, 54, lv_color_hex(0x111111));
	s_dbar = ui_box(strip, B_DELTA_W / 2, 0, 0, 54, B_GREEN, 0);
	ui_box(strip, B_DELTA_W / 2 - 1, 0, 2, 54, lv_color_white(), 0);
	lv_obj_t *l = ui_label(strip, &font_b_txt20, B_GREY, "DELTA");
	lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 0);
	s_dval = ui_label(strip, &font_b_num54, B_GREEN, "0.000");
	lv_obj_align(s_dval, LV_ALIGN_RIGHT_MID, -14, 2);

	/* columns */
	row_tile(0, 12, 108, "TC", B_BLUE, true);
	row_tile(1, 12, 198, "ABS", B_YELLOW, true);
	s_pos = row_tile(-1, 12, 288, "POS", B_DARK, false);
	row_tile(2, 588, 108, "BBAL", B_PURPLE, true);
	row_tile(3, 588, 198, "MAP", B_RED, true);
	s_fuel = row_tile(-1, 588, 288, "FUEL", B_DARK, false);

	lv_obj_t *gb = block(222, 108, 356, 260, lv_color_hex(0x0A0A0A));
	lv_obj_set_style_border_width(gb, 3, 0);
	lv_obj_set_style_border_color(gb, lv_color_white(), 0);
	s_gear = ui_label(gb, &font_b_gear, lv_color_white(), "N");
	lv_obj_align(s_gear, LV_ALIGN_CENTER, 0, -18);
	s_speed = ui_label(gb, &font_b_txt30, B_GREY, "0 KM/H");
	lv_obj_align(s_speed, LV_ALIGN_BOTTOM_MID, 0, -6);

	/* bottom */
	lv_obj_t *t = block(12, 378, 303, 90, B_DARK);
	l = ui_label(t, &font_b_txt20, B_GREY, "LAST");
	lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 0);
	s_last = ui_label(t, &font_b_num40, lv_color_white(), "-");
	lv_obj_align(s_last, LV_ALIGN_RIGHT_MID, -14, 0);
	t = block(325, 378, 303, 90, B_DARK);
	l = ui_label(t, &font_b_txt20, B_PURPLE, "BEST");
	lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 0);
	s_best = ui_label(t, &font_b_num40, lv_color_hex(0xD580FF), "-");
	lv_obj_align(s_best, LV_ALIGN_RIGHT_MID, -14, 0);
	t = block(638, 378, 150, 90, B_DARK);
	l = ui_label(t, &font_b_txt20, B_GREY, "LAP");
	lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 0);
	s_lap = ui_label(t, &font_b_num40, lv_color_white(), "-");
	lv_obj_align(s_lap, LV_ALIGN_RIGHT_MID, -14, 0);
	return s_page;
}

void ui_page_b_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	bool shift = d->rpm_pct >= 97;
	bool blink = (now / 70u) & 1u;
	for (int i = 0; i < B_LIGHTS; i++) {
		bool on = d->rpm_pct >= (uint8_t) ((i + 1) * 100 / B_LIGHTS);
		lv_color_t c = shift ? (blink ? B_BLUE : lv_color_black()) : (on ? s_light_on[i] : s_light_off[i]);
		ui_set_bg(s_light[i], c);
	}

	int32_t ms = d->delta_ms;
	int32_t half = B_DELTA_W / 2;
	int32_t w = (int32_t) ((int64_t) (ms < 0 ? -ms : ms) * half / B_DELTA_RANGE_MS);
	if (w > half) w = half;
	lv_color_t dc = ms > 0 ? B_RED : B_GREEN;
	lv_obj_set_width(s_dbar, w);
	lv_obj_set_x(s_dbar, ms > 0 ? half : half - w);
	ui_set_bg(s_dbar, dc);
	ui_fmt_delta(buf, sizeof(buf), ms, 3);
	ui_set_text(s_dval, buf);
	ui_set_text_color(s_dval, ms == 0 ? lv_color_white() : dc);
	lv_obj_align(s_dval, LV_ALIGN_RIGHT_MID, -14, 2);

	char g[2] = { ui_gear_char(d->gear), 0 };
	ui_set_text(s_gear, g);
	ui_set_textf(s_speed, "%u KM/H", (unsigned) d->speed);

	const uint8_t v[4] = { d->tc, d->abs, d->bbal, d->map };
	const bool act[4] = { d->tc_active, d->abs_active, false, false };
	bool slow = (now / 120u) & 1u;
	for (int i = 0; i < 4; i++) {
		ui_set_textf(s_tval[i], "%u", (unsigned) v[i]);
		ui_set_bg(s_tile[i], (act[i] && slow) ? lv_color_white() : s_tcol[i]);
	}
	ui_set_textf(s_pos, "P%u", (unsigned) d->position);
	ui_set_textf(s_fuel, "%u.%u", (unsigned) (d->fuel_laps_d / 10u), (unsigned) (d->fuel_laps_d % 10u));
	ui_fmt_laptime(buf, sizeof(buf), d->last_lap_ms);
	ui_set_text(s_last, buf);
	ui_fmt_laptime(buf, sizeof(buf), d->best_lap_ms);
	ui_set_text(s_best, buf);
	ui_set_textf(s_lap, "%u", (unsigned) d->lap);
	(void) s_tcap;
}
