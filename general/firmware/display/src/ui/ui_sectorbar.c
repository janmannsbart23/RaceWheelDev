/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_sectorbar.c - bar S1..S3 with the sector deltas (logic: sector_delta.c, always tracked in ui.c)
 *
 * Used by Original Second (page 1) and F1 (page 4). Look per page via ui_sectorbar_style_t.
 *   done     filled with the result colour (purple = new sector best, green = faster, yellow = slower)
 *   live     black with a frame in the colour of the current state
 *   dimmed   result of the previous lap until the sector is driven again
 *   grey     lap invalid / sector not seen from the start
 */
#include "ui_internal.h"

#define GREY_BG   0x5A5A5A
#define GREY_TEXT 0xC8C8C8

void ui_sectorbar_create(ui_sectorbar_t *b, lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                         int32_t gap, const ui_sectorbar_style_t *st) {
	static const char *const names[SECTOR_MAX] = { "S1", "S2", "S3" };
	b->st = st;
	for (int i = 0; i < SECTOR_MAX; i++) {
		lv_obj_t *o = ui_box(parent, x + i * (w + gap), y, w, h, lv_color_hex(st->empty_bg), st->radius);
		lv_obj_set_style_border_width(o, 0, 0);
		b->box[i] = o;
		b->name[i] = ui_label(o, st->font_name, lv_color_hex(st->dim_text), names[i]);
		lv_obj_align(b->name[i], LV_ALIGN_LEFT_MID, 10, 0);
		b->val[i] = ui_label(o, st->font_val, lv_color_hex(st->dim_text), "-");
		lv_obj_align(b->val[i], LV_ALIGN_RIGHT_MID, -10, st->val_dy);
		lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
	}
}

static uint32_t result_hex(const ui_sectorbar_style_t *st, uint8_t color) {
	switch (color) {
	case SECTOR_C_BEST: return st->best;
	case SECTOR_C_FASTER: return st->faster;
	case SECTOR_C_SLOWER: return st->slower;
	default: return GREY_BG;
	}
}

bool ui_sectorbar_update(ui_sectorbar_t *b, bool hide) {
	const sector_delta_t *sd = ui_sectors();
	const ui_sectorbar_style_t *st = b->st;
	bool visible = sd->visible && !hide;
	for (int i = 0; i < SECTOR_MAX; i++) {
		lv_obj_t *o = b->box[i];
		if (!visible || i >= sd->count) {
			ui_set_hidden(o, true);
			continue;
		}
		ui_set_hidden(o, false);
		const sector_view_t *v = &sd->view[i];
		uint32_t c = result_hex(st, v->color);
		uint32_t bg, fg;
		int32_t border = 0;
		switch (v->state) {
		case SECTOR_LIVE:
			bg = 0x000000;
			fg = v->color == SECTOR_C_INVALID ? GREY_TEXT : c;
			border = 3;
			break;
		case SECTOR_DONE:
			bg = c;
			fg = v->color == SECTOR_C_BEST ? 0xFFFFFF : (v->color == SECTOR_C_INVALID ? GREY_TEXT : 0x000000);
			break;
		case SECTOR_OLD:
			bg = st->old_bg;
			fg = v->color == SECTOR_C_INVALID ? 0x8A8A8A : c;
			break;
		default:
			bg = st->empty_bg;
			fg = st->dim_text;
			break;
		}
		ui_set_bg(o, lv_color_hex(bg));
		lv_obj_set_style_border_width(o, border, 0);
		lv_obj_set_style_border_color(o, lv_color_hex(c), 0);
		ui_set_text_color(b->name[i], lv_color_hex(fg));
		ui_set_text_color(b->val[i], lv_color_hex(fg));
		if (v->state == SECTOR_EMPTY) {
			ui_set_text(b->val[i], "-");
		} else {
			int32_t ms = v->delta_ms;
			uint32_t a = (uint32_t) (ms < 0 ? -ms : ms);
			if (a > 9999u) {
				a = 9999u;
			}
			ui_set_textf(b->val[i], "%c%u.%03u", ms < 0 ? '-' : '+', (unsigned) (a / 1000u), (unsigned) (a % 1000u));
		}
	}
	return visible;
}
