/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_boot.c - splash screen: JL logo zooms/fades in, a line runs out, the lettering appears
 *
 * Timeline (ms, from the first frame):
 *     0.. 900 glow             0.. 850 logo (zoom 80 -> 100 %, easing out)
 *   500..1100 line           800..1300 lettering (fades in and slides up 12 px)
 *  1650..1950 everything fades out, done from 1950
 * Then ui.c switches to the dashboard without a cross-fade; its page fades in by itself.
 *
 * Smoother than up to 1.4.0:
 *   - the glow is a pre-rendered gradient image (img/glow_boot.c) instead of a 220 px wide LVGL shadow,
 *     which was recomputed in every frame without a shadow cache
 *   - zoom without overshoot and with a smaller range, longer ease-out curves
 *   - animations start only once the first frame is up (before that the display start blocks)
 *   - during start LVGL draws up to 60 instead of 30 frames per second
 *   - no cross-fade of two screens at the end (cost both screens plus blending every frame)
 */
#include "ui_internal.h"

#ifndef WDW_FW_VERSION
#define WDW_FW_VERSION "dev"
#endif
#ifndef WDW_BOOT_TITLE
#define WDW_BOOT_TITLE "WIRELESS DISPLAY"
#endif

#define BOOT_START_DELAY_MS 120   /* wait for the first frame */
#define BOOT_FADE_OUT_MS    1650
#define BOOT_DONE_MS        (BOOT_START_DELAY_MS + 1950)
#define BOOT_REFR_PERIOD_MS 16
#define DASH_REFR_PERIOD_MS LV_DEF_REFR_PERIOD

static lv_obj_t *s_scr, *s_logo, *s_line, *s_title, *s_sub, *s_glow;

static void anim_scale_cb(void *obj, int32_t v) { lv_image_set_scale((lv_obj_t *) obj, (uint32_t) v); }
static void anim_opa_cb(void *obj, int32_t v) { lv_obj_set_style_opa((lv_obj_t *) obj, (lv_opa_t) v, 0); }
static void anim_ty_cb(void *obj, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *) obj, v, 0); }
static void anim_w_cb(void *obj, int32_t v) {
	lv_obj_set_width((lv_obj_t *) obj, v);
	lv_obj_set_x((lv_obj_t *) obj, (UI_W - v) / 2);
}

static void anim(lv_obj_t *o, lv_anim_exec_xcb_t cb, int32_t from, int32_t to, uint32_t delay, uint32_t dur,
                 lv_anim_path_cb_t path) {
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, o);
	lv_anim_set_exec_cb(&a, cb);
	lv_anim_set_values(&a, from, to);
	lv_anim_set_delay(&a, BOOT_START_DELAY_MS + delay);
	lv_anim_set_duration(&a, dur);
	lv_anim_set_path_cb(&a, path);
	lv_anim_start(&a);
}

/* fade out at the end: starts at the current opacity */
static void fade_out(lv_obj_t *o) {
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, o);
	lv_anim_set_exec_cb(&a, anim_opa_cb);
	lv_anim_set_values(&a, 255, 0);
	lv_anim_set_delay(&a, BOOT_START_DELAY_MS + BOOT_FADE_OUT_MS);
	lv_anim_set_duration(&a, 300);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
	lv_anim_set_early_apply(&a, false);
	lv_anim_start(&a);
}

static void set_refr_period(uint32_t ms) {
	lv_display_t *d = lv_display_get_default();
	lv_timer_t *t = d ? lv_display_get_refr_timer(d) : NULL;
	if (t) {
		lv_timer_set_period(t, ms);
	}
}

lv_obj_t *ui_boot_create(void) {
	s_scr = lv_obj_create(NULL);
	lv_obj_remove_style_all(s_scr);
	lv_obj_set_style_bg_color(s_scr, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
	lv_obj_remove_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

	/* soft glow behind the logo (pre-rendered gradient, tinted) */
	s_glow = lv_image_create(s_scr);
	lv_image_set_src(s_glow, &glow_boot);
	lv_obj_set_style_image_recolor(s_glow, lv_color_hex(0x1A4C8C), 0);
	lv_obj_set_style_image_recolor_opa(s_glow, LV_OPA_COVER, 0);
	lv_obj_set_pos(s_glow, UI_W / 2 - 200, 200 - 200);

	s_logo = lv_image_create(s_scr);
	lv_image_set_src(s_logo, &logo_jl);
	lv_obj_set_style_image_recolor(s_logo, C_TEXT, 0);
	lv_obj_set_style_image_recolor_opa(s_logo, LV_OPA_COVER, 0);
	lv_obj_align(s_logo, LV_ALIGN_TOP_MID, 0, 200 - 235 / 2 - 10);

	s_line = ui_box(s_scr, UI_W / 2, 346, 0, 4, C_RED, 2);
	lv_obj_set_style_bg_grad_color(s_line, C_BLUE, 0);
	lv_obj_set_style_bg_grad_dir(s_line, LV_GRAD_DIR_HOR, 0);

	s_title = ui_label(s_scr, &font_txt_l, C_TEXT, WDW_BOOT_TITLE);
	lv_obj_set_style_text_letter_space(s_title, 4, 0);
	lv_obj_align(s_title, LV_ALIGN_TOP_MID, 0, 364);

	s_sub = ui_label(s_scr, &font_txt_s, C_TEXT_MUTED, "RACEWHEEL  |  FW " WDW_FW_VERSION);
	lv_obj_align(s_sub, LV_ALIGN_BOTTOM_MID, 0, -18);

	return s_scr;
}

void ui_boot_start(void) {
	lv_obj_set_style_opa(s_logo, LV_OPA_TRANSP, 0);
	lv_obj_set_style_opa(s_title, LV_OPA_TRANSP, 0);
	lv_obj_set_style_opa(s_sub, LV_OPA_TRANSP, 0);
	lv_obj_set_style_opa(s_glow, LV_OPA_TRANSP, 0);
	lv_image_set_scale(s_logo, 205);
	lv_obj_set_style_translate_y(s_title, 12, 0);
	set_refr_period(BOOT_REFR_PERIOD_MS);

	anim(s_glow, anim_opa_cb, 0, 255, 0, 900, lv_anim_path_ease_out);
	anim(s_logo, anim_opa_cb, 0, 255, 0, 600, lv_anim_path_ease_out);
	anim(s_logo, anim_scale_cb, 205, 256, 0, 850, lv_anim_path_ease_out);
	anim(s_line, anim_w_cb, 0, 440, 500, 600, lv_anim_path_ease_in_out);
	anim(s_title, anim_opa_cb, 0, 255, 800, 500, lv_anim_path_ease_out);
	anim(s_title, anim_ty_cb, 12, 0, 800, 500, lv_anim_path_ease_out);
	anim(s_sub, anim_opa_cb, 0, 255, 1000, 450, lv_anim_path_ease_out);

	fade_out(s_glow);
	fade_out(s_logo);
	fade_out(s_line);
	fade_out(s_title);
	fade_out(s_sub);
}

bool ui_boot_done(uint32_t elapsed_ms) {
	if (elapsed_ms >= BOOT_DONE_MS) {
		set_refr_period(DASH_REFR_PERIOD_MS);
		return true;
	}
	return false;
}
