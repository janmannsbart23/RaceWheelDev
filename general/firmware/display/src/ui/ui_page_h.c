/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_h.c - style H "endurance / strategy": lots of data, gear deliberately small
 *
 *   top:    gear + speed | delta history (last 30 s) | lap list, fuel, consumption, "BOX IN"
 *   centre: tyres as colour fields by brake temperature | position, lap, stint, air, track, limiter
 *   bottom: TC, ABS, BB, MAP, multiswitch
 *
 * What does not come over CAN, the display computes itself (ui_page_h_track, always running):
 *   lap list      store the last lap time on every lap change
 *   consumption   litres at lap start minus litres at lap end, average of the last 3 laps
 *   stint         time since leaving the pit lane (or since telemetry is present)
 *   BOX IN        full laps the fuel still lasts
 */
#include <string.h>
#include "ui_internal.h"

#define H_BG      lv_color_hex(0x0E1318)
#define H_TILE    lv_color_hex(0x18202A)
#define H_LINE    lv_color_hex(0x2C3744)
#define H_TEXT    lv_color_hex(0xE6EBF0)
#define H_DIM     lv_color_hex(0x8794A3)
#define H_GOOD    lv_color_hex(0x3DDC84)
#define H_BAD     lv_color_hex(0xFF6B6B)
#define H_PURPLE  lv_color_hex(0xC58BFF)
#define H_BOX     lv_color_hex(0xFFC940)

#define H_CHART_POINTS 60
#define H_CHART_STEP_MS 500
#define H_CHART_RANGE 1000      /* ±1 s */
#define H_HIST 4

static lv_obj_t *s_page, *s_gear, *s_speed, *s_dval, *s_chart;
static lv_chart_series_t *s_ser;
static lv_obj_t *s_hist_lap[H_HIST], *s_hist_time[H_HIST];
static lv_obj_t *s_fuel_l, *s_fuel_laps, *s_cons, *s_boxin, *s_box;
static lv_obj_t *s_tyre[4], *s_tyre_p[4], *s_tyre_t[4];
static lv_obj_t *s_info[6];
static lv_obj_t *s_set[5];

/* tracked values */
static struct {
	uint8_t lap;
	bool lap_valid;
	uint8_t hist_lap[H_HIST];
	uint32_t hist_ms[H_HIST];
	uint8_t hist_n;
	uint16_t fuel_at_lap_start;       /* Liter x10 */
	uint16_t cons[3];                 /* litres x100 per lap */
	uint8_t cons_n;
	uint32_t stint_start;
	bool was_in_pit;
	bool had_telemetry;
	uint32_t last_sample;
} H;

static lv_obj_t *tile(int32_t x, int32_t y, int32_t w, int32_t h) {
	return ui_box(s_page, x, y, w, h, H_TILE, 6);
}

static lv_obj_t *lab(lv_obj_t *p, const lv_font_t *f, lv_color_t c, const char *t, int32_t x, int32_t y) {
	lv_obj_t *l = ui_label(p, f, c, t);
	lv_obj_set_pos(l, x, y);
	return l;
}

static lv_obj_t *lab_r(lv_obj_t *p, const lv_font_t *f, lv_color_t c, int32_t x, int32_t y, int32_t w) {
	lv_obj_t *l = ui_label(p, f, c, "-");
	lv_obj_set_width(l, w);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_pos(l, x, y);
	return l;
}

lv_obj_t *ui_page_h_create(lv_obj_t *scr) {
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, H_BG, 0);

	/* Gang */
	lv_obj_t *t = tile(10, 10, 150, 150);
	s_gear = ui_label(t, &font_h_gear, H_TEXT, "N");
	lv_obj_align(s_gear, LV_ALIGN_CENTER, 0, -12);
	s_speed = ui_label(t, &font_h_14, H_DIM, "0 km/h");
	lv_obj_align(s_speed, LV_ALIGN_BOTTOM_MID, 0, -8);

	/* delta history */
	t = tile(168, 10, 394, 150);
	lab(t, &font_h_14, H_DIM, "DELTA TO BEST  (LAST 30 S)", 12, 8);
	s_dval = lab_r(t, &font_h_24, H_GOOD, 250, 4, 132);
	s_chart = lv_chart_create(t);
	lv_obj_remove_style_all(s_chart);
	lv_obj_set_pos(s_chart, 12, 40);
	lv_obj_set_size(s_chart, 370, 100);
	lv_chart_set_type(s_chart, LV_CHART_TYPE_LINE);
	lv_chart_set_point_count(s_chart, H_CHART_POINTS);
	lv_chart_set_range(s_chart, LV_CHART_AXIS_PRIMARY_Y, -H_CHART_RANGE, H_CHART_RANGE);
	lv_chart_set_update_mode(s_chart, LV_CHART_UPDATE_MODE_SHIFT);
	lv_chart_set_div_line_count(s_chart, 3, 0);
	lv_obj_set_style_line_color(s_chart, H_LINE, LV_PART_MAIN);
	lv_obj_set_style_line_width(s_chart, 1, LV_PART_MAIN);
	lv_obj_set_style_line_width(s_chart, 3, LV_PART_ITEMS);
	lv_obj_set_style_width(s_chart, 0, LV_PART_INDICATOR);
	lv_obj_set_style_height(s_chart, 0, LV_PART_INDICATOR);
	s_ser = lv_chart_add_series(s_chart, H_GOOD, LV_CHART_AXIS_PRIMARY_Y);
	lv_chart_set_all_value(s_chart, s_ser, 0);

	/* lap list, fuel */
	t = tile(570, 10, 220, 396);
	lab(t, &font_h_14, H_DIM, "LAP TIMES", 12, 8);
	for (int i = 0; i < H_HIST; i++) {
		s_hist_lap[i] = lab(t, &font_h_24, H_DIM, "", 12, 30 + i * 32);
		s_hist_time[i] = lab_r(t, &font_h_24, H_TEXT, 80, 30 + i * 32, 128);
		lv_label_set_text(s_hist_time[i], "");
	}
	ui_box(t, 12, 166, 196, 1, H_LINE, 0);
	lab(t, &font_h_14, H_DIM, "FUEL", 12, 176);
	s_fuel_l = lab(t, &font_h_24, H_TEXT, "-", 12, 196);
	s_fuel_laps = lab_r(t, &font_h_24, H_TEXT, 90, 196, 118);
	lab(t, &font_h_14, H_DIM, "Usage", 12, 232);
	s_cons = lab_r(t, &font_h_14, H_DIM, 90, 232, 118);
	s_box = ui_box(t, 12, 330, 196, 54, H_BOX, 6);
	lv_obj_t *bl = ui_label(s_box, &font_h_24, H_BG, "BOX IN");
	lv_obj_align(bl, LV_ALIGN_LEFT_MID, 10, 0);
	s_boxin = ui_label(s_box, &font_h_34, H_BG, "-");
	lv_obj_align(s_boxin, LV_ALIGN_RIGHT_MID, -10, 0);

	/* tyres */
	t = tile(10, 168, 150, 238);
	lab(t, &font_h_14, H_DIM, "TYRES / BRAKES", 8, 6);
	for (int i = 0; i < 4; i++) {
		s_tyre[i] = ui_box(t, 8 + (i % 2) * 70, 30 + (i / 2) * 102, 64, 96, lv_color_hex(0x1E6B45), 4);
		s_tyre_p[i] = ui_label(s_tyre[i], &font_h_24, H_TEXT, "-");
		lv_obj_align(s_tyre_p[i], LV_ALIGN_TOP_MID, 0, 12);
		s_tyre_t[i] = ui_label(s_tyre[i], &font_h_14, H_TEXT, "-");
		lv_obj_align(s_tyre_t[i], LV_ALIGN_BOTTOM_MID, 0, -14);
	}

	/* Info-Raster */
	t = tile(168, 168, 394, 238);
	static const char *const cap[6] = { "POSITION", "LAP", "STINT", "AIR", "TRACK", "LIMITER" };
	for (int i = 0; i < 6; i++) {
		int32_t x = 12 + (i % 3) * 126;
		int32_t y = 12 + (i / 3) * 112;
		lab(t, &font_h_14, H_DIM, cap[i], x, y);
		s_info[i] = lab(t, i < 3 ? &font_h_34 : &font_h_24, H_TEXT, "-", x, y + 20);
	}

	/* bottom */
	static const char *const sn[5] = { "TC", "ABS", "BB", "MAP", "MODE" };
	static const uint32_t sc[5] = { 0x5AA0FF, 0xFFB547, 0xC58BFF, 0xFF6B6B, 0x8794A3 };
	for (int i = 0; i < 5; i++) {
		lv_obj_t *c = tile(10 + i * 157, 414, 149, 56);
		lv_obj_t *l = ui_label(c, &font_h_14, lv_color_hex(sc[i]), sn[i]);
		lv_obj_align(l, LV_ALIGN_LEFT_MID, 12, 0);
		s_set[i] = ui_label(c, i < 4 ? &font_h_34 : &font_h_24, H_TEXT, "-");
		lv_obj_align(s_set[i], LV_ALIGN_RIGHT_MID, -12, 0);
	}
	return s_page;
}

/* ---------------------------------------------------------------- tracking (always) */
void ui_page_h_track(const dash_data_t *d, uint32_t now) {
	if (!d->telemetry_ok) {
		return;
	}
	if (!H.had_telemetry) {
		H.had_telemetry = true;
		H.stint_start = now;
		H.lap = d->lap;
		H.lap_valid = true;
		H.fuel_at_lap_start = d->fuel_l_d;
	}
	/* the stint starts when leaving the pit lane */
	if (H.was_in_pit && !d->in_pit) {
		H.stint_start = now;
	}
	H.was_in_pit = d->in_pit;

	if (d->lap != H.lap) {
		if (d->lap == H.lap + 1 && d->last_lap_ms != 0) {
			memmove(&H.hist_lap[1], &H.hist_lap[0], H_HIST - 1);
			memmove(&H.hist_ms[1], &H.hist_ms[0], (H_HIST - 1) * sizeof(uint32_t));
			H.hist_lap[0] = H.lap;
			H.hist_ms[0] = d->last_lap_ms;
			if (H.hist_n < H_HIST) H.hist_n++;
			/* consumption only without refuelling (fuel went down) */
			if (H.fuel_at_lap_start > d->fuel_l_d) {
				uint16_t used = (uint16_t) ((H.fuel_at_lap_start - d->fuel_l_d) * 10u);
				memmove(&H.cons[1], &H.cons[0], 2 * sizeof(uint16_t));
				H.cons[0] = used;
				if (H.cons_n < 3) H.cons_n++;
			}
		}
		H.lap = d->lap;
		H.fuel_at_lap_start = d->fuel_l_d;
	}
}

static lv_color_t brake_col(uint16_t t) {
	if (t == 0) return lv_color_hex(0x2C3744);
	if (t < 150) return lv_color_hex(0x1E4D7A);
	if (t < 650) return lv_color_hex(0x1E6B45);
	if (t < 850) return lv_color_hex(0x8A5A12);
	return lv_color_hex(0x8A1E1E);
}

void ui_page_h_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	char g[2] = { ui_gear_char(d->gear), 0 };
	ui_set_text(s_gear, g);
	ui_set_textf(s_speed, "%u km/h  %u", (unsigned) d->speed, (unsigned) d->rpm);
	ui_set_text_color(s_gear, (d->rpm_pct >= 97 && ((now / 70u) & 1u)) ? lv_color_hex(0x5AA0FF) : H_TEXT);

	ui_fmt_delta(buf, sizeof(buf), d->delta_ms, 3);
	ui_set_text(s_dval, buf);
	lv_color_t dc = d->delta_ms > 0 ? H_BAD : H_GOOD;
	ui_set_text_color(s_dval, d->delta_ms == 0 ? H_TEXT : dc);
	if (now - H.last_sample >= H_CHART_STEP_MS) {
		H.last_sample = now;
		int32_t v = d->delta_ms;
		if (v > H_CHART_RANGE) v = H_CHART_RANGE;
		if (v < -H_CHART_RANGE) v = -H_CHART_RANGE;
		lv_chart_set_next_value(s_chart, s_ser, -v);   /* faster = up */
		lv_chart_set_series_color(s_chart, s_ser, dc);
	}

	for (int i = 0; i < H_HIST; i++) {
		if (i < H.hist_n) {
			ui_set_textf(s_hist_lap[i], "L%u", (unsigned) H.hist_lap[i]);
			ui_fmt_laptime(buf, sizeof(buf), H.hist_ms[i]);
			ui_set_text(s_hist_time[i], buf);
			bool best = H.hist_ms[i] != 0 && H.hist_ms[i] <= d->best_lap_ms;
			ui_set_text_color(s_hist_time[i], best ? H_PURPLE : H_TEXT);
		} else {
			ui_set_text(s_hist_lap[i], "");
			ui_set_text(s_hist_time[i], "");
		}
	}

	ui_set_textf(s_fuel_l, "%u.%u L", (unsigned) (d->fuel_l_d / 10u), (unsigned) (d->fuel_l_d % 10u));
	ui_set_textf(s_fuel_laps, "%u.%u laps", (unsigned) (d->fuel_laps_d / 10u), (unsigned) (d->fuel_laps_d % 10u));
	if (H.cons_n > 0) {
		uint32_t sum = 0;
		for (int i = 0; i < H.cons_n; i++) sum += H.cons[i];
		uint32_t avg = sum / H.cons_n;   /* L x100 */
		ui_set_textf(s_cons, "%u.%02u L/lap", (unsigned) (avg / 100u), (unsigned) (avg % 100u));
	} else {
		ui_set_text(s_cons, "-");
	}
	unsigned box_in = d->fuel_laps_d / 10u;
	ui_set_textf(s_boxin, "%u", box_in);
	ui_set_bg(s_box, box_in <= 1 ? H_BAD : H_BOX);

	for (int i = 0; i < 4; i++) {
		ui_set_textf(s_tyre_p[i], "%u.%02u", (unsigned) (d->tyre_press_c[i] / 100u), (unsigned) (d->tyre_press_c[i] % 100u));
		ui_set_textf(s_tyre_t[i], "%u\xC2\xB0", (unsigned) d->brake_temp[i]);
		ui_set_bg(s_tyre[i], brake_col(d->brake_temp[i]));
	}

	ui_set_textf(s_info[0], "P%u", (unsigned) d->position);
	ui_set_textf(s_info[1], "%u", (unsigned) d->lap);
	uint32_t st = H.had_telemetry ? (now - H.stint_start) / 1000u : 0;
	ui_set_textf(s_info[2], "%u:%02u", (unsigned) (st / 60u), (unsigned) (st % 60u));
	ui_set_textf(s_info[3], "%d.%d \xC2\xB0" "C", d->air_temp_d / 10, (d->air_temp_d < 0 ? -d->air_temp_d : d->air_temp_d) % 10);
	ui_set_textf(s_info[4], "%d.%d \xC2\xB0" "C", d->road_temp_d / 10, (d->road_temp_d < 0 ? -d->road_temp_d : d->road_temp_d) % 10);
	ui_set_text(s_info[5], d->limiter ? "ON" : "OFF");
	ui_set_text_color(s_info[5], d->limiter ? H_BOX : H_DIM);

	const uint8_t v[4] = { d->tc, d->abs, d->bbal, d->map };
	const bool act[4] = { d->tc_active, d->abs_active, false, false };
	bool slow = (now / 120u) & 1u;
	for (int i = 0; i < 4; i++) {
		ui_set_textf(s_set[i], "%u", (unsigned) v[i]);
		ui_set_text_color(s_set[i], (act[i] && slow) ? H_BOX : H_TEXT);
	}
	ui_set_text(s_set[4], ui_mode_name(d->mode, 1));
}
