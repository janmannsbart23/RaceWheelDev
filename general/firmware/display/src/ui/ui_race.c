/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_race.c - RACE page (page 0): all values at a glance
 *
 *   left:   delta, last / best lap, fuel, position / lap
 *   centre: gear (ui_common.c), speed, multiswitch
 *   right:  TC / ABS / MAP / BB, tyres (temperature + pressure; tap: brake temperature)
 */
#include <stdlib.h>
#include "ui_internal.h"

#define DELTA_RANGE_MS  2000    /* full bar = +-2 s */


static lv_obj_t *s_page;

/* links */
static lv_obj_t *s_delta_tile, *s_delta_val, *s_delta_bar, *s_sec[SECTOR_MAX];
static lv_obj_t *s_last_tile, *s_last_val;
static lv_obj_t *s_best_tile, *s_best_val;
static lv_obj_t *s_fuel_tile, *s_fuel_val, *s_fuel_laps;
static lv_obj_t *s_pos_tile, *s_pos_val, *s_lap_val;

/* centre */
static lv_obj_t *s_speed_val, *s_speed_unit, *s_mode_tile, *s_mode_val;

/* right */
typedef struct {
	lv_obj_t *tile;
	lv_obj_t *value;
	lv_color_t accent;
} setting_tile_t;
static setting_tile_t s_set[4];   /* TC, ABS, BB, MAP */

static lv_obj_t *s_tyre_tile, *s_tyre_head, *s_tyre_val[4], *s_tyre_press[4], *s_tyre_zone[4][3], *s_ambient;
static uint8_t s_tyre_mode;       /* 0 tyres, 1 brake temperature */

/* ---------------------------------------------------------------- Layout */
static lv_obj_t *tile_caption(lv_obj_t *tile, const char *text) {
	lv_obj_t *l = ui_label(tile, &font_txt_s, C_TEXT_DIM, text);
	lv_obj_set_pos(l, 12, 6);
	return l;
}

static void make_setting(int idx, int32_t x, int32_t y, const char *name, lv_color_t accent) {
	setting_tile_t *s = &s_set[idx];
	s->accent = accent;
	s->tile = ui_tile(s_page, x, y, 121, 96);
	ui_box(s->tile, 10, 0, 101, 4, accent, 2);
	lv_obj_t *l = ui_label(s->tile, &font_txt_m, accent, name);
	lv_obj_set_pos(l, 10, 8);
	s->value = ui_label(s->tile, &font_num_l, C_TEXT, "-");
	lv_obj_align(s->value, LV_ALIGN_BOTTOM_RIGHT, -10, 6);
}

static void tyre_clicked(lv_event_t *e) {
	(void) e;
	s_tyre_mode ^= 1u;
}

/* Tyre tile 250 x 200, order FL FR RL RR: three stripes per tyre (inner / middle / outer, like a
 * thermal camera), outer is at the car's edge; next to it temperature (average of the three zones) and pressure */
static void tyre_create(void) {
	const int32_t W = UI_COL_W;
	static const int32_t zx[4] = { 84, W - 84 - 38, 84, W - 84 - 38 };
	static const int32_t zy[4] = { 36, 36, 102, 102 };
	for (int i = 0; i < 4; i++) {
		for (int z = 0; z < 3; z++) {
			s_tyre_zone[i][z] = ui_box(s_tyre_tile, zx[i] + z * 13, zy[i], 12, 54, C_OFF, 3);
		}
		bool left = (i % 2) == 0;
		s_tyre_val[i] = ui_label(s_tyre_tile, &font_txt_l, C_TEXT, "-");
		lv_obj_align(s_tyre_val[i], left ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT, left ? 14 : -14, zy[i] - 4);
		s_tyre_press[i] = ui_label(s_tyre_tile, &font_txt_s, C_TEXT_DIM, "-");
		lv_obj_align(s_tyre_press[i], left ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT, left ? 14 : -14, zy[i] + 34);
	}
}

lv_obj_t *ui_race_create(lv_obj_t *scr) {
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, C_BG, 0);
	lv_obj_set_style_bg_opa(s_page, LV_OPA_TRANSP, 0);

	const int32_t lx = UI_M;
	const int32_t lw = UI_COL_W;

	/* Delta */
	s_delta_tile = ui_tile(s_page, lx, UI_TOP, lw, 108);
	tile_caption(s_delta_tile, "DELTA");
	s_delta_val = ui_label(s_delta_tile, &font_num_l, C_TEXT, "0.000");
	lv_obj_align(s_delta_val, LV_ALIGN_TOP_RIGHT, -12, 8);
	/* delta bar (+-2 s), below it three marks for the sectors */
	{
		lv_obj_t *track = ui_box(s_delta_tile, 12, 108 - 26, lw - 24, 6, C_OFF, 3);
		ui_box(track, (lw - 24) / 2 - 1, 0, 2, 6, C_TEXT_MUTED, 0);
		s_delta_bar = ui_box(track, (lw - 24) / 2, 0, 0, 6, C_GREEN, 3);
		int32_t sw = (lw - 24 - 2 * 6) / 3;
		for (int i = 0; i < SECTOR_MAX; i++) {
			s_sec[i] = ui_box(s_delta_tile, 12 + i * (sw + 6), 108 - 14, sw, 5, C_OFF, 2);
		}
	}

	/* lap times */
	s_last_tile = ui_tile(s_page, lx, 176, lw, 76);
	tile_caption(s_last_tile, "LAST LAP");
	s_last_val = ui_label(s_last_tile, &font_num_m, C_TEXT, "-:--.---");
	lv_obj_align(s_last_val, LV_ALIGN_BOTTOM_RIGHT, -12, 0);

	s_best_tile = ui_tile(s_page, lx, 260, lw, 76);
	lv_obj_t *bc = tile_caption(s_best_tile, "BEST LAP");
	lv_obj_set_style_text_color(bc, C_PURPLE, 0);
	s_best_val = ui_label(s_best_tile, &font_num_m, C_PURPLE, "-:--.---");
	lv_obj_align(s_best_val, LV_ALIGN_BOTTOM_RIGHT, -12, 0);

	/* Sprit */
	s_fuel_tile = ui_tile(s_page, lx, 344, lw, 60);
	tile_caption(s_fuel_tile, "FUEL");
	s_fuel_laps = ui_label(s_fuel_tile, &font_txt_s, C_TEXT_DIM, "- LAPS");
	lv_obj_align(s_fuel_laps, LV_ALIGN_BOTTOM_LEFT, 12, -6);
	s_fuel_val = ui_label(s_fuel_tile, &font_txt_l, C_TEXT, "- L");
	lv_obj_align(s_fuel_val, LV_ALIGN_RIGHT_MID, -12, 0);

	/* position / lap */
	s_pos_tile = ui_tile(s_page, lx, 412, lw, 56);
	lv_obj_t *pc = ui_label(s_pos_tile, &font_txt_s, C_TEXT_DIM, "POS");
	lv_obj_align(pc, LV_ALIGN_LEFT_MID, 12, 0);
	s_pos_val = ui_label(s_pos_tile, &font_txt_l, C_TEXT, "-");
	lv_obj_align(s_pos_val, LV_ALIGN_LEFT_MID, 50, 0);
	ui_box(s_pos_tile, lw / 2, 12, 1, 32, C_LINE, 0);
	lv_obj_t *lc = ui_label(s_pos_tile, &font_txt_s, C_TEXT_DIM, "LAP");
	lv_obj_align(lc, LV_ALIGN_LEFT_MID, lw / 2 + 12, 0);
	s_lap_val = ui_label(s_pos_tile, &font_txt_l, C_TEXT, "-");
	lv_obj_align(s_lap_val, LV_ALIGN_LEFT_MID, lw / 2 + 50, 0);

	/* centre: speed + multiswitch */
	s_speed_val = ui_label(s_page, &font_num_l, C_TEXT, "0");
	lv_obj_set_style_text_align(s_speed_val, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_width(s_speed_val, 150);
	lv_obj_set_pos(s_speed_val, UI_MID_X + 10, 348);
	s_speed_unit = ui_label(s_page, &font_txt_m, C_TEXT_DIM, "KM/H");
	lv_obj_set_pos(s_speed_unit, UI_MID_X + 168, 388);

	s_mode_tile = ui_tile(s_page, UI_MID_X + 16, 426, UI_MID_W - 32, 42);
	lv_obj_set_style_radius(s_mode_tile, 21, 0);
	s_mode_val = ui_label(s_mode_tile, &font_txt_m, C_TEXT, "-");
	lv_obj_center(s_mode_val);

	/* right: settings */
	make_setting(0, UI_RIGHT_X, UI_TOP, "TC", C_ACC_TC);
	make_setting(1, UI_RIGHT_X + 129, UI_TOP, "ABS", C_ACC_ABS);
	/* MAP left, BB right - matching the encoder colours in position 1 (left red, right yellow) */
	make_setting(3, UI_RIGHT_X, UI_TOP + 104, "MAP", C_ACC_MAP);
	make_setting(2, UI_RIGHT_X + 129, UI_TOP + 104, "BB", C_ACC_BB);

	/* tyres */
	s_tyre_tile = ui_tile(s_page, UI_RIGHT_X, 268, UI_COL_W, 200);
	lv_obj_add_flag(s_tyre_tile, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_add_event_cb(s_tyre_tile, tyre_clicked, LV_EVENT_CLICKED, NULL);
	s_tyre_head = tile_caption(s_tyre_tile, "TYRES");
	tyre_create();
	s_ambient = ui_label(s_tyre_tile, &font_txt_s, C_TEXT_DIM, "AIR -   TRACK -");
	lv_obj_align(s_ambient, LV_ALIGN_BOTTOM_MID, 0, -8);

	ui_common_create(s_page);   /* RPM bar + gear belong to this page */
	return s_page;
}

void ui_race_intro(uint32_t delay_ms) {
	lv_obj_t *order[] = { s_delta_tile, s_set[0].tile, s_last_tile, s_set[1].tile, s_best_tile, s_set[2].tile,
	                      s_fuel_tile, s_set[3].tile, s_pos_tile, s_tyre_tile, s_mode_tile };
	for (unsigned i = 0; i < sizeof(order) / sizeof(order[0]); i++) {
		ui_intro(order[i], delay_ms + i * 45u);
	}
	ui_common_intro(delay_ms);
	ui_intro(s_speed_val, delay_ms + 200);
	ui_intro(s_speed_unit, delay_ms + 200);
}

/* ---------------------------------------------------------------- Update */
static lv_color_t brake_temp_color(uint16_t t) {
	if (t == 0) return C_TEXT;
	if (t < 150) return C_BLUE;
	if (t < 650) return C_GREEN;
	if (t < 850) return C_ORANGE;
	return C_RED;
}

static void fmt_delta(char *buf, size_t len, int32_t ms) {
	if (ms > 99999) ms = 99999;
	if (ms < -99999) ms = -99999;
	uint32_t a = (uint32_t) abs(ms);
	lv_snprintf(buf, len, "%s%u.%03u", ms > 0 ? "+" : (ms < 0 ? "-" : ""), (unsigned) (a / 1000u), (unsigned) (a % 1000u));
}

/* Tyre temperature: cold blue, warm green, too hot yellow/red (adjust limits per game/car) */
#define TYRE_COLD   65
#define TYRE_WARM   80
#define TYRE_HOT    105
#define TYRE_LIMIT  115
static lv_color_t tyre_temp_color(uint8_t t) {
	if (t == 0) return C_TEXT_DIM;
	if (t < TYRE_COLD) return C_BLUE;
	if (t < TYRE_WARM) return C_CYAN;
	if (t <= TYRE_HOT) return C_GREEN;
	if (t <= TYRE_LIMIT) return C_YELLOW;
	return C_RED;
}

static void tyre_update(const dash_data_t *d) {
	ui_set_text(s_tyre_head, s_tyre_mode == 0 ? "TYRES  \xC2\xB0" "C / BAR" : "BRAKES  \xC2\xB0" "C");
	for (int i = 0; i < 4; i++) {
		/* displayed temperature = average of the known zones */
		unsigned sum = 0, n = 0;
		for (int z = 0; z < 3; z++) {
			if (d->tyre_temp[i][z]) {
				sum += d->tyre_temp[i][z];
				n++;
			}
		}
		uint8_t t = n ? (uint8_t) ((sum + n / 2) / n) : 0;
		lv_color_t c = tyre_temp_color(t);
		uint16_t p = d->tyre_press_c[i];
		if (s_tyre_mode == 1) {
			ui_set_textf(s_tyre_val[i], "%u", (unsigned) d->brake_temp[i]);
			c = brake_temp_color(d->brake_temp[i]);
		} else if (t) {
			ui_set_textf(s_tyre_val[i], "%u\xC2\xB0", (unsigned) t);
		} else {
			ui_set_text(s_tyre_val[i], "-");
		}
		ui_set_textf(s_tyre_press[i], "%u.%02u", (unsigned) (p / 100u), (unsigned) (p % 100u));
		ui_set_text_color(s_tyre_val[i], c);
		for (int z = 0; z < 3; z++) {
			/* stripes left to right: left of the car outer | middle | inner, right mirrored */
			int zone = (i % 2) == 0 ? 2 - z : z;
			uint8_t zt = d->tyre_temp[i][zone];
			ui_set_bg(s_tyre_zone[i][z], tyre_temp_color(zt ? zt : t));
		}
	}
}

/* sector marks in the delta tile (logic: sector_delta.c) */
static void sector_update(uint32_t now) {
	const sector_delta_t *sd = ui_sectors();
	for (int i = 0; i < SECTOR_MAX; i++) {
		lv_obj_t *o = s_sec[i];
		if (!sd->visible || i >= sd->count) {
			ui_set_bg(o, C_OFF);
			lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
			continue;
		}
		const sector_view_t *v = &sd->view[i];
		lv_color_t c = v->color == SECTOR_C_BEST ? C_PURPLE
		             : v->color == SECTOR_C_FASTER ? C_GREEN
		             : v->color == SECTOR_C_SLOWER ? C_YELLOW
		             : v->color == SECTOR_C_INVALID ? C_TEXT_MUTED : C_OFF;
		lv_opa_t opa = LV_OPA_COVER;
		if (v->state == SECTOR_EMPTY) {
			c = C_OFF;
		} else if (v->state == SECTOR_OLD) {
			opa = LV_OPA_30;                                     /* previous lap: faded */
		} else if (v->state == SECTOR_LIVE) {
			opa = ((now / 300u) & 1u) ? LV_OPA_COVER : LV_OPA_50;  /* in progress: pulsing */
		}
		ui_set_bg(o, c);
		lv_obj_set_style_bg_opa(o, opa, 0);
	}
}

static void update_setting(int idx, uint8_t value, bool active, bool selected, uint32_t now) {
	setting_tile_t *s = &s_set[idx];
	ui_set_textf(s->value, "%u", (unsigned) value);
	bool flash = active && ((now / 120u) & 1u);
	ui_set_bg(s->tile, flash ? s->accent : C_TILE);
	lv_obj_set_style_bg_grad_color(s->tile, flash ? s->accent : lv_color_hex(0x0E1116), 0);
	ui_set_text_color(s->value, flash ? C_BG : C_TEXT);
	lv_obj_set_style_border_color(s->tile, selected ? s->accent : C_LINE, 0);
	lv_obj_set_style_border_opa(s->tile, selected ? LV_OPA_COVER : LV_OPA_60, 0);
	lv_obj_set_style_border_width(s->tile, selected ? 2 : 1, 0);
}

void ui_race_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	ui_common_update(d, now);

	/* Delta */
	fmt_delta(buf, sizeof(buf), d->delta_ms);
	ui_set_text(s_delta_val, buf);
	lv_color_t dc = d->delta_ms > 0 ? C_RED : (d->delta_ms < 0 ? C_GREEN : C_TEXT);
	ui_set_text_color(s_delta_val, dc);
	if (s_delta_bar) {
		int32_t half = (UI_COL_W - 24) / 2;
		int32_t w = (int32_t) ((int64_t) (d->delta_ms < 0 ? -d->delta_ms : d->delta_ms) * half / DELTA_RANGE_MS);
		if (w > half) w = half;
		lv_obj_set_width(s_delta_bar, w);
		lv_obj_set_x(s_delta_bar, d->delta_ms > 0 ? half : half - w);
		ui_set_bg(s_delta_bar, dc);
	}

	ui_fmt_laptime(buf, sizeof(buf), d->last_lap_ms);
	ui_set_text(s_last_val, buf);
	/* last lap = personal best -> purple */
	ui_set_text_color(s_last_val, (d->last_lap_ms != 0 && d->last_lap_ms <= d->best_lap_ms) ? C_PURPLE : C_TEXT);
	ui_fmt_laptime(buf, sizeof(buf), d->best_lap_ms);
	ui_set_text(s_best_val, buf);

	ui_set_textf(s_fuel_val, "%u.%u L", (unsigned) (d->fuel_l_d / 10u), (unsigned) (d->fuel_l_d % 10u));
	ui_set_textf(s_fuel_laps, "%u.%u LAPS", (unsigned) (d->fuel_laps_d / 10u), (unsigned) (d->fuel_laps_d % 10u));
	ui_set_text_color(s_fuel_val, (d->fuel_laps_d > 0 && d->fuel_laps_d < 20) ? C_ORANGE : C_TEXT);

	ui_set_textf(s_pos_val, "%u", (unsigned) d->position);
	ui_set_textf(s_lap_val, "%u", (unsigned) d->lap);

	ui_set_textf(s_speed_val, "%u", (unsigned) d->speed);
	ui_set_text(s_mode_val, ui_mode_name(d->mode, 0));

	update_setting(0, d->tc, d->tc_active, d->mode == 0, now);
	update_setting(1, d->abs, d->abs_active, d->mode == 0, now);
	update_setting(2, d->bbal, false, d->mode == 1, now);
	update_setting(3, d->map, false, d->mode == 1, now);

	/* tyres (tap: brake temperature) */
	tyre_update(d);
	sector_update(now);
	ui_set_textf(s_ambient, "AIR %d.%d\xC2\xB0   TRACK %d.%d\xC2\xB0", d->air_temp_d / 10, abs(d->air_temp_d % 10),
	             d->road_temp_d / 10, abs(d->road_temp_d % 10));
}
