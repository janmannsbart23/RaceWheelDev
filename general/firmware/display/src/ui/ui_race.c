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
 *   top:    info strip (since 1.10.0, where the RPM bar was): position / lap, gaps ahead / behind (red when the
 *           lap is invalid), session time or laps left + track temperature
 *   left:   delta + predicted lap, last / best lap, fuel
 *   centre: gear (ui_common.c), speed, multiswitch
 *   right:  TC / ABS / MAP / BB, tyres (temperature + pressure; tap: brake temperature -> pedals of the last 5 s,
 *           dots show the view, since 1.11.0), air temperature
 *
 * Gaps and session time come from 0x20E (SimHub CAN_0x20E.js), the predicted lap is best lap + live delta.
 *
 * No RPM bar: the shift light is shown by the real LEDs directly above the display.
 */
#include <stdlib.h>
#include "ui_internal.h"

#define DELTA_RANGE_MS  2000    /* full bar = +-2 s */
#define STRIP_Y         12      /* info strip at the top */
#define STRIP_H         40
#define FUEL_LOW_D      20      /* fuel for less than 2.0 laps -> orange */
#define GAP_CLOSE_CS    100     /* gap below 1.0 s: ahead green (attack), behind orange (defend) */
#define PRED_MAX_DELTA  10000   /* |delta| from 10 s on no predicted lap (meaningless, and the delta text gets wide) */


static lv_obj_t *s_page;

/* links */
static lv_obj_t *s_delta_tile, *s_delta_val, *s_delta_bar, *s_sec[SECTOR_MAX];
static lv_obj_t *s_pred_cap, *s_pred_val;
static lv_obj_t *s_last_tile, *s_last_val;
static lv_obj_t *s_best_tile, *s_best_val;
static lv_obj_t *s_fuel_tile, *s_fuel_val, *s_fuel_laps;

/* info strip */
static lv_obj_t *s_pos_tile, *s_pos_val, *s_lap_val;
static lv_obj_t *s_gap_tile, *s_ahead_val, *s_behind_val, *s_invalid;
static lv_obj_t *s_sess_tile, *s_sess_cap, *s_sess_val, *s_track_val;

/* centre */
static lv_obj_t *s_speed_val, *s_speed_unit, *s_mode_tile, *s_mode_val;

/* right */
typedef struct {
	lv_obj_t *tile;
	lv_obj_t *value;
	lv_color_t accent;
} setting_tile_t;
static setting_tile_t s_set[4];   /* TC, ABS, BB, MAP */

static lv_obj_t *s_tyre_tile, *s_tyre_head, *s_tyre_val[4], *s_tyre_press[4], *s_tyre_zone[4][3], *s_air_val;
static lv_obj_t *s_tyre_view, *s_tyre_ped, *s_tyre_dots;
static ui_minitrace_t s_tyre_trace;
static uint8_t s_tyre_shown = 0xFF;   /* view currently shown (DASH_TYRE_VIEW_*) */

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

/* tap: tyres -> brake temperature -> pedals; a setting, so it stays after a restart */
static void tyre_clicked(lv_event_t *e) {
	(void) e;
	dash_settings_t s = *ui_settings();
	s.race_tyre_view = (uint8_t) ((s.race_tyre_view + 1u) % DASH_TYRE_VIEW_COUNT);
	ui_settings_update(&s);
}

/* Tyre tile 250 x 200, order FL FR RL RR: three stripes per tyre (inner / middle / outer, like a
 * thermal camera), outer is at the car's edge; next to it temperature (average of the three zones) and pressure.
 * Track temperature moved to the info strip, air temperature to the caption row (1.10.0), so the stripes
 * use the full height. */
#define TYRE_ZONE_H 70
static void tyre_create(void) {
	const int32_t W = UI_COL_W;
	static const int32_t zx[4] = { 84, W - 84 - 38, 84, W - 84 - 38 };
	static const int32_t zy[4] = { 36, 36, 118, 118 };
	/* tyres / brakes: one container, so the pedal view can replace it */
	s_tyre_view = ui_box(s_tyre_tile, 0, 0, W - 2, 198, C_BG, 0);
	lv_obj_set_style_bg_opa(s_tyre_view, LV_OPA_TRANSP, 0);
	for (int i = 0; i < 4; i++) {
		for (int z = 0; z < 3; z++) {
			s_tyre_zone[i][z] = ui_box(s_tyre_view, zx[i] + z * 13, zy[i], 12, TYRE_ZONE_H, C_OFF, 3);
		}
		bool left = (i % 2) == 0;
		s_tyre_val[i] = ui_label(s_tyre_view, &font_txt_l, C_TEXT, "-");
		lv_obj_align(s_tyre_val[i], left ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT, left ? 14 : -14, zy[i] + 2);
		s_tyre_press[i] = ui_label(s_tyre_view, &font_txt_s, C_TEXT_DIM, "-");
		lv_obj_align(s_tyre_press[i], left ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT, left ? 14 : -14, zy[i] + 44);
	}
	/* pedals of the last 5 s */
	s_tyre_ped = ui_box(s_tyre_tile, 0, 0, W - 2, 198, C_BG, 0);
	lv_obj_set_style_bg_opa(s_tyre_ped, LV_OPA_TRANSP, 0);
	ui_minitrace_create(&s_tyre_trace, s_tyre_ped, 10, 32, W - 22, 116);
	/* dots in the caption row, left of the air temperature */
	s_tyre_dots = ui_dots_create(s_tyre_tile, DASH_TYRE_VIEW_COUNT);
	lv_obj_set_pos(s_tyre_dots, 136, 12);
}

/* one field of the info strip: caption left, value next to it (caption returned via *cap if wanted) */
static lv_obj_t *strip_pair(lv_obj_t *tile, int32_t x, const char *caption, lv_obj_t **cap) {
	lv_obj_t *c = ui_label(tile, &font_txt_s, C_TEXT_DIM, caption);
	lv_obj_align(c, LV_ALIGN_LEFT_MID, x, 0);
	lv_obj_t *v = ui_label(tile, &font_txt_l, C_TEXT, "-");
	lv_obj_align_to(v, c, LV_ALIGN_OUT_RIGHT_MID, 8, 0);
	if (cap) {
		*cap = c;
	}
	return v;
}

static void strip_create(void) {
	const int32_t half = UI_COL_W / 2;

	/* left: position / lap (before 1.10.0 at the bottom of the left column) */
	s_pos_tile = ui_tile(s_page, UI_M, STRIP_Y, UI_COL_W, STRIP_H);
	s_pos_val = strip_pair(s_pos_tile, 12, "POS", NULL);
	ui_box(s_pos_tile, half, 8, 1, STRIP_H - 16, C_LINE, 0);
	s_lap_val = strip_pair(s_pos_tile, half + 12, "LAP", NULL);

	/* centre: gaps to the cars ahead / behind (0x20E); a red cover "LAP INVALID" while the lap is invalid */
	s_gap_tile = ui_tile(s_page, UI_MID_X, STRIP_Y, UI_MID_W, STRIP_H);
	s_ahead_val = strip_pair(s_gap_tile, 10, "AHEAD", NULL);
	ui_box(s_gap_tile, UI_MID_W / 2, 8, 1, STRIP_H - 16, C_LINE, 0);
	s_behind_val = strip_pair(s_gap_tile, UI_MID_W / 2 + 10, "BEHIND", NULL);
	s_invalid = ui_box(s_gap_tile, -1, -1, UI_MID_W, STRIP_H, C_RED, 10);
	lv_obj_t *il = ui_label(s_invalid, &font_txt_m, C_TEXT, "LAP INVALID");
	lv_obj_center(il);
	lv_obj_add_flag(s_invalid, LV_OBJ_FLAG_HIDDEN);

	/* right: session time (or laps) left, track temperature */
	s_sess_tile = ui_tile(s_page, UI_RIGHT_X, STRIP_Y, UI_COL_W, STRIP_H);
	s_sess_val = strip_pair(s_sess_tile, 12, "TIME", &s_sess_cap);
	ui_box(s_sess_tile, half, 8, 1, STRIP_H - 16, C_LINE, 0);
	s_track_val = strip_pair(s_sess_tile, half + 12, "TRACK", NULL);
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
	/* predicted lap (best lap + live delta) left below the caption */
	s_pred_cap = ui_label(s_delta_tile, &font_txt_s, C_TEXT_DIM, "PREDICTED");
	lv_obj_set_pos(s_pred_cap, 12, 28);
	s_pred_val = ui_label(s_delta_tile, &font_txt_m, C_TEXT, "-");
	lv_obj_set_pos(s_pred_val, 12, 46);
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

	/* fuel: takes over the room of the old position / lap tile, laps left as large as the litres */
	s_fuel_tile = ui_tile(s_page, lx, 344, lw, 124);
	tile_caption(s_fuel_tile, "FUEL");
	s_fuel_val = ui_label(s_fuel_tile, &font_num_m, C_TEXT, "- L");
	lv_obj_align(s_fuel_val, LV_ALIGN_TOP_RIGHT, -12, 6);
	ui_box(s_fuel_tile, 12, 62, lw - 24, 1, C_LINE, 0);
	lv_obj_t *fl = ui_label(s_fuel_tile, &font_txt_s, C_TEXT_DIM, "LAPS LEFT");
	lv_obj_set_pos(fl, 12, 72);
	s_fuel_laps = ui_label(s_fuel_tile, &font_num_m, C_TEXT, "-");
	lv_obj_align(s_fuel_laps, LV_ALIGN_BOTTOM_RIGHT, -12, 2);

	strip_create();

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
	s_air_val = ui_label(s_tyre_tile, &font_txt_s, C_TEXT_DIM, "AIR -");
	lv_obj_align(s_air_val, LV_ALIGN_TOP_RIGHT, -12, 6);
	tyre_create();

	ui_common_create(s_page);   /* gear tile belongs to this page */
	return s_page;
}

void ui_race_intro(uint32_t delay_ms) {
	lv_obj_t *order[] = { s_pos_tile, s_gap_tile, s_sess_tile, s_delta_tile, s_set[0].tile, s_last_tile, s_set[1].tile,
	                      s_best_tile, s_set[2].tile, s_fuel_tile, s_set[3].tile, s_tyre_tile, s_mode_tile };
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

static void tyre_update(const dash_data_t *d, uint32_t now) {
	uint8_t view = ui_settings()->race_tyre_view;
	if (view != s_tyre_shown) {
		s_tyre_shown = view;
		ui_set_hidden(s_tyre_view, view == DASH_TYRE_VIEW_PEDALS);
		ui_set_hidden(s_tyre_ped, view != DASH_TYRE_VIEW_PEDALS);
		ui_set_hidden(s_air_val, view == DASH_TYRE_VIEW_PEDALS);
		ui_dots_set(s_tyre_dots, view);
		ui_minitrace_hidden(&s_tyre_trace);
		ui_set_text(s_tyre_head, view == DASH_TYRE_VIEW_TYRES ? "TYRES  \xC2\xB0" "C / BAR"
		                       : view == DASH_TYRE_VIEW_BRAKES ? "BRAKES  \xC2\xB0" "C" : "PEDALS  5 S");
	}
	if (view == DASH_TYRE_VIEW_PEDALS) {
		ui_minitrace_update(&s_tyre_trace, ui_trace(), d, now);
		return;
	}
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
		if (view == DASH_TYRE_VIEW_BRAKES) {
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

/* temperature x10 -> "24.1°" (also -0.5) */
static void set_temp(lv_obj_t *l, const char *prefix, int16_t t_d) {
	unsigned a = (unsigned) abs(t_d);
	ui_set_textf(l, "%s%s%u.%u\xC2\xB0", prefix, t_d < 0 ? "-" : "", a / 10u, a % 10u);
}

/* gap in 1/100 s -> "0.87", "12.3", "99+"; colour when closer than GAP_CLOSE_CS */
static void set_gap(lv_obj_t *l, bool ok, uint16_t cs, lv_color_t close) {
	if (!ok || cs == DASH_GAP_NONE) {
		ui_set_text(l, "-");
		ui_set_text_color(l, C_TEXT_DIM);
		return;
	}
	if (cs < 1000u) {
		ui_set_textf(l, "%u.%02u", (unsigned) (cs / 100u), (unsigned) (cs % 100u));
	} else if (cs < 10000u) {
		ui_set_textf(l, "%u.%u", (unsigned) (cs / 100u), (unsigned) (cs % 100u / 10u));
	} else {
		ui_set_text(l, "99+");
	}
	ui_set_text_color(l, cs < GAP_CLOSE_CS ? close : C_TEXT);
}

static void strip_update(const dash_data_t *d) {
	ui_set_textf(s_pos_val, "%u", (unsigned) d->position);
	ui_set_textf(s_lap_val, "%u", (unsigned) d->lap);

	/* gaps (0x20E); invalid lap (0x20C) covers them */
	set_gap(s_ahead_val, d->race_info_ok, d->gap_ahead_cs, C_GREEN);
	set_gap(s_behind_val, d->race_info_ok, d->gap_behind_cs, C_ORANGE);
	ui_set_hidden(s_invalid, !(d->sector_ok && d->lap_invalid));

	/* session: time left, otherwise laps left (lap races), otherwise "-" */
	if (d->race_info_ok && d->session_left_s != DASH_GAP_NONE) {
		unsigned s = d->session_left_s;
		ui_set_text(s_sess_cap, "TIME");
		if (s >= 3600u) {
			ui_set_textf(s_sess_val, "%u:%02uh", s / 3600u, s / 60u % 60u);
		} else {
			ui_set_textf(s_sess_val, "%u:%02u", s / 60u, s % 60u);
		}
		ui_set_text_color(s_sess_val, s < 300u ? C_ORANGE : C_TEXT);
	} else if (d->race_info_ok && d->session_laps_left != DASH_LAPS_NONE) {
		ui_set_text(s_sess_cap, "LAPS");
		ui_set_textf(s_sess_val, "%u", (unsigned) d->session_laps_left);
		ui_set_text_color(s_sess_val, d->session_laps_left <= 1u ? C_ORANGE : C_TEXT);
	} else {
		ui_set_text(s_sess_cap, "TIME");
		ui_set_text(s_sess_val, "-");
		ui_set_text_color(s_sess_val, C_TEXT_DIM);
	}

	set_temp(s_track_val, "", d->road_temp_d);
	set_temp(s_air_val, "AIR ", d->air_temp_d);
}

/* predicted lap = best lap + live delta (the delta refers to the session best lap, CAN_0x207.js) */
static void pred_update(const dash_data_t *d) {
	int32_t dm = d->delta_ms;
	bool ok = d->best_lap_ms != 0 && dm > -PRED_MAX_DELTA && dm < PRED_MAX_DELTA && !d->in_pit;
	ui_set_hidden(s_pred_cap, !ok);
	ui_set_hidden(s_pred_val, !ok);
	if (ok) {
		char buf[24];
		ui_fmt_laptime(buf, sizeof(buf), (uint32_t) ((int32_t) d->best_lap_ms + dm));
		ui_set_text(s_pred_val, buf);
		ui_set_text_color(s_pred_val, dm < 0 ? C_GREEN : C_TEXT);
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
	ui_set_textf(s_fuel_laps, "%u.%u", (unsigned) (d->fuel_laps_d / 10u), (unsigned) (d->fuel_laps_d % 10u));
	bool fuel_low = d->fuel_laps_d > 0 && d->fuel_laps_d < FUEL_LOW_D;
	ui_set_text_color(s_fuel_val, fuel_low ? C_ORANGE : C_TEXT);
	ui_set_text_color(s_fuel_laps, fuel_low ? C_ORANGE : C_TEXT);

	strip_update(d);
	pred_update(d);

	ui_set_textf(s_speed_val, "%u", (unsigned) d->speed);
	ui_set_text(s_mode_val, ui_mode_name(d->mode, 0));

	update_setting(0, d->tc, d->tc_active, d->mode == 0, now);
	update_setting(1, d->abs, d->abs_active, d->mode == 0, now);
	update_setting(2, d->bbal, false, d->mode == 1, now);
	update_setting(3, d->map, false, d->mode == 1, now);

	/* tyres (tap: brake temperature) */
	tyre_update(d, now);
	sector_update(now);
}
