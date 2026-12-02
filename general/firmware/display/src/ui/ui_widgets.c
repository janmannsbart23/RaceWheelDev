/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_widgets.c - small helpers for tiles, labels and animations
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "ui_internal.h"

lv_obj_t *ui_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, int32_t radius) {
	lv_obj_t *o = lv_obj_create(parent);
	lv_obj_remove_style_all(o);
	lv_obj_set_pos(o, x, y);
	lv_obj_set_size(o, w, h);
	lv_obj_set_style_bg_color(o, bg, 0);
	lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
	lv_obj_set_style_radius(o, radius, 0);
	lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
	return o;
}

lv_obj_t *ui_tile(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h) {
	lv_obj_t *o = ui_box(parent, x, y, w, h, C_TILE, 10);
	lv_obj_set_style_bg_grad_color(o, lv_color_hex(0x0E1116), 0);
	lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
	lv_obj_set_style_border_color(o, C_LINE, 0);
	lv_obj_set_style_border_width(o, 1, 0);
	lv_obj_set_style_border_opa(o, LV_OPA_60, 0);
	return o;
}

lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text) {
	lv_obj_t *l = lv_label_create(parent);
	lv_obj_set_style_text_font(l, font, 0);
	lv_obj_set_style_text_color(l, color, 0);
	lv_label_set_text(l, text);
	return l;
}

void ui_set_text(lv_obj_t *label, const char *text) {
	const char *old = lv_label_get_text(label);
	if (old == NULL || strcmp(old, text) != 0) {
		lv_label_set_text(label, text);
	}
}

void ui_set_textf(lv_obj_t *label, const char *fmt, ...) {
	char buf[48];
	va_list ap;
	va_start(ap, fmt);
	lv_vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	ui_set_text(label, buf);
}

void ui_set_hidden(lv_obj_t *obj, bool hidden) {
	if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) != hidden) {
		if (hidden) {
			lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
		} else {
			lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
		}
	}
}

void ui_set_bg(lv_obj_t *obj, lv_color_t c) {
	if (!lv_color_eq(lv_obj_get_style_bg_color(obj, 0), c)) {
		lv_obj_set_style_bg_color(obj, c, 0);
	}
}

void ui_set_text_color(lv_obj_t *obj, lv_color_t c) {
	if (!lv_color_eq(lv_obj_get_style_text_color(obj, 0), c)) {
		lv_obj_set_style_text_color(obj, c, 0);
	}
}

void ui_fmt_laptime(char *buf, size_t len, uint32_t ms) {
	if (ms == 0 || ms >= 100u * 60u * 1000u) {
		lv_snprintf(buf, len, "-:--.---");
		return;
	}
	uint32_t min = ms / 60000u;
	uint32_t sec = (ms / 1000u) % 60u;
	uint32_t milli = ms % 1000u;
	lv_snprintf(buf, len, "%u:%02u.%03u", (unsigned) min, (unsigned) sec, (unsigned) milli);
}

/* ---------------------------------------------------------------- Animations */
static void anim_opa_cb(void *obj, int32_t v) {
	lv_obj_set_style_opa((lv_obj_t *) obj, (lv_opa_t) v, 0);
}

static void anim_hide_ready(lv_anim_t *a) {
	lv_obj_add_flag((lv_obj_t *) a->var, LV_OBJ_FLAG_HIDDEN);
}

void ui_fade(lv_obj_t *obj, bool in, uint32_t time_ms, uint32_t delay_ms) {
	/* if a fade in the same direction is already running, do not restart it (called cyclically) */
	lv_anim_t *run = lv_anim_get(obj, anim_opa_cb);
	if (run != NULL && run->end_value == (in ? LV_OPA_COVER : LV_OPA_TRANSP)) {
		return;
	}
	if (run == NULL && in && !lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_style_opa(obj, 0) == LV_OPA_COVER) {
		return;
	}
	lv_anim_delete(obj, anim_opa_cb);
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, obj);
	lv_anim_set_exec_cb(&a, anim_opa_cb);
	lv_anim_set_duration(&a, time_ms);
	lv_anim_set_delay(&a, delay_ms);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
	if (in) {
		if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) {
			lv_obj_set_style_opa(obj, LV_OPA_TRANSP, 0);
			lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
		}
		lv_anim_set_values(&a, lv_obj_get_style_opa(obj, 0), LV_OPA_COVER);
	} else {
		if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) {
			return;
		}
		lv_anim_set_values(&a, lv_obj_get_style_opa(obj, 0), LV_OPA_TRANSP);
		lv_anim_set_completed_cb(&a, anim_hide_ready);
	}
	lv_anim_start(&a);
}

static void anim_ty_cb(void *obj, int32_t v) {
	lv_obj_set_style_translate_y((lv_obj_t *) obj, v, 0);
}

void ui_intro(lv_obj_t *obj, uint32_t delay_ms) {
	lv_obj_set_style_opa(obj, LV_OPA_TRANSP, 0);
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, obj);
	lv_anim_set_delay(&a, delay_ms);
	lv_anim_set_duration(&a, 380);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
	lv_anim_set_exec_cb(&a, anim_opa_cb);
	lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
	lv_anim_start(&a);
	lv_anim_set_exec_cb(&a, anim_ty_cb);
	lv_anim_set_values(&a, 24, 0);
	lv_anim_start(&a);
}

/* ---------------------------------------------------------------- Multiswitch */
/* multiswitch of the display wheels (wheel ESP 1.6.0): FUN3/FUN4 dropped, PAGE on 5, setup pages on 6/7 */
static const char *const MODE_NAMES[8][2] = {
	{ "TC", "ABS" },   { "MAP", "BBAL" }, { "RLGC", "DASH" },  { "WIPER", "LIGHT" },
	{ "FUN1", "FUN2" }, { "PAGE", "-" },   { "CLUTCH", "SETUP" }, { "SETTINGS", "" },
};
static const char *const MODE_SHORT[8] = {
	"TC / ABS", "MAP / BBAL", "RLGC / DASH", "WIPER / LIGHT", "FUN1 / FUN2", "PAGE", "CLUTCH SETUP", "SETTINGS",
};

const char *ui_mode_short(uint8_t mode) {
	return mode < 8 ? MODE_SHORT[mode] : "-";
}

const char *ui_mode_name(uint8_t mode, int part) {
	static char both[24];
	if (mode > 7) {
		return "-";
	}
	if (part == 1) {
		return MODE_NAMES[mode][0];
	}
	if (part == 2) {
		return MODE_NAMES[mode][1];
	}
	if (MODE_NAMES[mode][1][0] == 0) {
		return MODE_NAMES[mode][0];
	}
	lv_snprintf(both, sizeof(both), "%s  |  %s", MODE_NAMES[mode][0], MODE_NAMES[mode][1]);
	return both;
}

/* ---------------------------------------------------------------- Helpers of the style pages */
char ui_gear_char(char g) {
	if (g == 0) return '-';
	if (g == '0') return 'N';
	return g;
}

void ui_fmt_delta(char *buf, size_t len, int32_t ms, int decimals) {
	if (ms > 99999) ms = 99999;
	if (ms < -99999) ms = -99999;
	uint32_t a = (uint32_t) (ms < 0 ? -ms : ms);
	const char *sign = ms > 0 ? "+" : (ms < 0 ? "-" : "");
	if (decimals == 2) {
		if (a > 9990) a = 9990;   /* fits into the large display */
		lv_snprintf(buf, len, "%s%u.%02u", sign, (unsigned) (a / 1000u), (unsigned) ((a % 1000u) / 10u));
	} else {
		lv_snprintf(buf, len, "%s%u.%03u", sign, (unsigned) (a / 1000u), (unsigned) (a % 1000u));
	}
}

static lv_obj_t *bar_common(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, lv_color_t fg) {
	lv_obj_t *b = lv_bar_create(parent);
	lv_obj_remove_style_all(b);
	lv_obj_set_pos(b, x, y);
	lv_obj_set_size(b, w, h);
	lv_bar_set_range(b, 0, 100);
	int32_t r = (w < h ? w : h) / 2;
	lv_obj_set_style_bg_color(b, bg, LV_PART_MAIN);
	lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_radius(b, r, LV_PART_MAIN);
	lv_obj_set_style_bg_color(b, fg, LV_PART_INDICATOR);
	lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR);
	lv_obj_set_style_radius(b, r, LV_PART_INDICATOR);
	lv_obj_remove_flag(b, LV_OBJ_FLAG_CLICKABLE);
	return b;
}

lv_obj_t *ui_vbar(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, lv_color_t fg) {
	return bar_common(parent, x, y, w, h, bg, fg);   /* LVGL: taller than wide = vertical */
}

lv_obj_t *ui_hbar(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, lv_color_t fg) {
	return bar_common(parent, x, y, w, h, bg, fg);
}
