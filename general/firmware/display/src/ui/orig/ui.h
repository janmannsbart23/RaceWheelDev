/*
 * ui.h (orig) - remainder of the SquareLine header for the two original dashboards
 *
 * The files in this folder are taken unchanged from AdvancedDisplayWheel/ESP32/Display/
 * lvgl_v9_sw_rotation (SquareLine Studio 1.5.4). Only change: ui_MainScreen/ui_SecondScreen
 * are created as children of ui_orig_parent (a page in the dashboard) instead of their own screen.
 * The data is set by ui_orig.c (one level up).
 */
#ifndef _SQUARELINE_PROJECT_UI_H
#define _SQUARELINE_PROJECT_UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"
#include "ui_helpers.h"
#include "ui_MainScreen.h"
#include "ui_SecondScreen.h"

/* parent object for ui_MainScreen_screen_init()/ui_SecondScreen_screen_init() */
extern lv_obj_t *ui_orig_parent;

LV_IMG_DECLARE(ui_img_logo_small_75px_png);

LV_FONT_DECLARE(ui_font_FATMR14);
LV_FONT_DECLARE(ui_font_FATMR160);
LV_FONT_DECLARE(ui_font_FATMR18);
LV_FONT_DECLARE(ui_font_FATMR28);
LV_FONT_DECLARE(ui_font_FATMR34);
LV_FONT_DECLARE(ui_font_FATMR40);
LV_FONT_DECLARE(ui_font_FATMR50);
LV_FONT_DECLARE(ui_font_Font100);
LV_FONT_DECLARE(ui_font_Font180);

#ifdef __cplusplus
}
#endif

#endif
