/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_notify.c - notification banner at the top (800 x 80): slides in, stays for the banner time of the
 * settings, slides out, then the next one. Accent colour left and as a line at the bottom, small title,
 * large text, value on the right. Logic: notify.c.
 */
#include "ui_internal.h"
#include "notify.h"

#define NB_H      80
#define NB_ANIM   220u

static notify_t s_nt;
static lv_obj_t *s_ban, *s_acc, *s_line, *s_title, *s_text, *s_value;
static bool s_showing;
static uint32_t s_until;
static bool s_preview;   /* a preview may be shown although banners are not allowed right now */

static void anim_y_cb(void *obj, int32_t v) {
	lv_obj_set_style_translate_y((lv_obj_t *) obj, v, 0);
}

static void anim_hidden(lv_anim_t *a) {
	lv_obj_add_flag((lv_obj_t *) a->var, LV_OBJ_FLAG_HIDDEN);
}

static void slide(bool in) {
	lv_anim_delete(s_ban, anim_y_cb);
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, s_ban);
	lv_anim_set_exec_cb(&a, anim_y_cb);
	lv_anim_set_duration(&a, NB_ANIM);
	if (in) {
		lv_obj_remove_flag(s_ban, LV_OBJ_FLAG_HIDDEN);
		lv_anim_set_values(&a, -NB_H - 4, 0);
		lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
	} else {
		lv_anim_set_values(&a, lv_obj_get_style_translate_y(s_ban, 0), -NB_H - 4);
		lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
		lv_anim_set_completed_cb(&a, anim_hidden);
	}
	lv_anim_start(&a);
}

void ui_notify_create(lv_obj_t *scr) {
	nt_reset(&s_nt);
	s_ban = ui_box(scr, 0, 0, UI_W, NB_H, lv_color_hex(0x0B0E12), 0);
	lv_obj_set_style_bg_opa(s_ban, LV_OPA_COVER, 0);
	lv_obj_set_style_shadow_width(s_ban, 24, 0);
	lv_obj_set_style_shadow_color(s_ban, lv_color_black(), 0);
	lv_obj_set_style_shadow_opa(s_ban, LV_OPA_80, 0);
	s_acc = ui_box(s_ban, 0, 0, 12, NB_H, C_PURPLE, 0);
	s_line = ui_box(s_ban, 0, NB_H - 3, UI_W, 3, C_PURPLE, 0);
	s_title = ui_label(s_ban, &font_txt_m, C_PURPLE, "");
	lv_obj_set_style_text_letter_space(s_title, 2, 0);
	lv_obj_set_pos(s_title, 32, 6);
	s_text = ui_label(s_ban, &font_num_m, C_TEXT, "");
	lv_obj_set_pos(s_text, 32, 28);
	s_value = ui_label(s_ban, &font_num_m, C_TEXT, "");
	lv_obj_align(s_value, LV_ALIGN_TOP_RIGHT, -28, 28);
	lv_obj_set_style_translate_y(s_ban, -NB_H - 4, 0);
	lv_obj_add_flag(s_ban, LV_OBJ_FLAG_HIDDEN);
}

static void show(const nt_msg_t *m, uint32_t now) {
	lv_color_t c = lv_color_hex(m->color);
	ui_set_bg(s_acc, c);
	ui_set_bg(s_line, c);
	ui_set_text_color(s_title, c);
	ui_set_text(s_title, m->title);
	ui_set_text(s_text, m->text);
	ui_set_text(s_value, m->value);
	ui_set_text_color(s_value, lv_color_hex(m->value_color ? m->value_color : m->color));
	lv_obj_align(s_value, LV_ALIGN_TOP_RIGHT, -28, 28);
	uint8_t secs = ui_settings()->banner_s;
	if (secs < 1 || secs > 9) secs = 3;
	s_until = now + NB_ANIM + secs * 1000u;
	if (!s_showing) {
		slide(true);
	}
	s_showing = true;
}

void ui_notify_preview(int kind) {
	nt_preview(&s_nt, (nt_kind_t) kind);
	s_preview = true;
}

void ui_notify_update(const dash_data_t *d, uint32_t now, bool allowed) {
	nt_update(&s_nt, d, ui_settings(), now);
	if (!allowed && !s_preview) {
		/* setup pages, update, start: nothing piles up, a banner that is up slides away */
		nt_msg_t drop;
		while (nt_pop(&s_nt, &drop)) {
		}
		if (s_showing) {
			s_showing = false;
			slide(false);
		}
		return;
	}
	if (s_showing && (int32_t) (now - s_until) < 0) {
		return;
	}
	nt_msg_t m;
	if (nt_pop(&s_nt, &m)) {
		show(&m, now);   /* next one directly, without sliding out in between */
		return;
	}
	s_preview = false;
	if (s_showing) {
		s_showing = false;
		slide(false);
	}
}
