/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */
#include "Dashboard.hpp"
#include "ui/ui_internal.h"
#include "WdwGamepad.hpp"

// Bits in the standalone USB joystick's report (WdwGamepad, 1-based like real HID button
// numbers) - this is a separate device from any wheel, bind these in SimHub/the game like any
// other controller button.
#define BTN_LIGHTS 1
#define BTN_PIT_LIMITER 2
#define BTN_WIPERS 3
#define BTN_FLASH 4

typedef struct
{
    lv_obj_t *btn;
    int button;
    const char *label;
} FuncButton;

static lv_obj_t *s_speedVal, *s_rpmVal, *s_gearVal, *s_linkLabel;
static lv_obj_t *s_tcTile, *s_tcVal, *s_absTile, *s_absVal;
static lv_obj_t *s_mapCar;
static FuncButton s_buttons[4];
static uint8_t s_buttonMask;

static void SetButton(int button1based, bool pressed)
{
    uint8_t bit = (uint8_t)(1u << (button1based - 1));
    s_buttonMask = pressed ? (s_buttonMask | bit) : (s_buttonMask & ~bit);
    DashboardGamepad.send(s_buttonMask);
}

static void OnFuncButton(lv_event_t *e)
{
    FuncButton *fb = (FuncButton *)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e));
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED)
    {
        SetButton(fb->button, true);
    }
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    {
        SetButton(fb->button, false);
    }
}

static lv_obj_t *MakeTelemetryCard(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, const char *caption, lv_obj_t **outValueLabel)
{
    lv_obj_t *tile = ui_tile(parent, x, y, w, h);

    lv_obj_t *cap = ui_label(tile, &font_txt_s, C_TEXT_MUTED, caption);
    lv_obj_align(cap, LV_ALIGN_TOP_LEFT, 14, 10);

    lv_obj_t *val = ui_label(tile, &font_txt_l, C_TEXT, "--");
    lv_obj_align(val, LV_ALIGN_BOTTOM_LEFT, 14, -10);
    *outValueLabel = val;
    return tile;
}

static lv_obj_t *MakeFuncButton(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, FuncButton *fb)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_style_bg_color(btn, C_TILE, 0);
    lv_obj_set_style_bg_color(btn, C_BLUE, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btn, C_LINE, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_radius(btn, 10, 0);
    fb->btn = btn;
    lv_obj_set_user_data(btn, fb);
    lv_obj_add_event_cb(btn, OnFuncButton, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(btn, OnFuncButton, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(btn, OnFuncButton, LV_EVENT_PRESS_LOST, nullptr);

    lv_obj_t *label = ui_label(btn, &font_txt_l, C_TEXT, fb->label);
    lv_obj_center(label);
    return btn;
}

// Track map: a generic oval outline (not any real circuit - see README) with one placeholder car
// dot at the start/finish mark. There is no telemetry source for live opponent/car positions yet
// (SimHub does not send one over the existing link) - wire that up here once it exists:
// Dashboard_Update() is where the dot's position would be recomputed from live data each tick.
static void BuildTrackMap(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *card = ui_tile(parent, x, y, w, h);

    lv_obj_t *caption = ui_label(card, &font_txt_s, C_TEXT_MUTED, "STRECKENKARTE");
    lv_obj_align(caption, LV_ALIGN_TOP_LEFT, 14, 10);

    int32_t ow = w - 80, oh = h - 120;
    lv_obj_t *oval = lv_obj_create(card);
    lv_obj_remove_style_all(oval);
    lv_obj_align(oval, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_size(oval, ow, oh);
    lv_obj_set_style_radius(oval, oh / 2, 0);
    lv_obj_set_style_bg_opa(oval, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(oval, C_LINE, 0);
    lv_obj_set_style_border_width(oval, 3, 0);
    lv_obj_remove_flag(oval, LV_OBJ_FLAG_SCROLLABLE);

    // start/finish mark, bottom centre of the oval
    lv_obj_t *startLine = ui_box(oval, ow / 2 - 2, oh - 14, 4, 14, C_TEXT_DIM, 0);
    LV_UNUSED(startLine);

    s_mapCar = ui_box(oval, ow / 2 - 8, oh - 16, 16, 16, C_YELLOW, 8);

    lv_obj_t *hint = ui_label(card, &font_txt_s, C_TEXT_MUTED, "wartet auf Telemetrie (keine Positionsdaten)");
    lv_obj_align(hint, LV_ALIGN_TOP_RIGHT, -14, 10);
}

void Dashboard_Create(lv_obj_t *parent, UartLink *link)
{
    MakeTelemetryCard(parent, 24, 24, 184, 110, "SPEED KM/H", &s_speedVal);
    MakeTelemetryCard(parent, 222, 24, 184, 110, "RPM", &s_rpmVal);
    MakeTelemetryCard(parent, 420, 24, 112, 110, "GEAR", &s_gearVal);
    s_tcTile = MakeTelemetryCard(parent, 546, 24, 184, 110, "TC", &s_tcVal);
    s_absTile = MakeTelemetryCard(parent, 744, 24, 184, 110, "ABS", &s_absVal);

    s_linkLabel = ui_label(parent, &font_txt_s, C_TEXT_MUTED, "warte auf SimHub ...");
    lv_obj_align(s_linkLabel, LV_ALIGN_TOP_LEFT, 24, 136);

    BuildTrackMap(parent, 24, 158, 486, 390);

    s_buttons[0].button = BTN_LIGHTS;
    s_buttons[0].label = "LICHT";
    s_buttons[1].button = BTN_PIT_LIMITER;
    s_buttons[1].label = "PIT\nLIMITER";
    s_buttons[2].button = BTN_WIPERS;
    s_buttons[2].label = "WISCHER";
    s_buttons[3].button = BTN_FLASH;
    s_buttons[3].label = "FLASH";

    int32_t bx = 534, by = 158, bw = 233, bh = 186, gap = 20;
    MakeFuncButton(parent, bx, by, bw, bh, &s_buttons[0]);
    MakeFuncButton(parent, bx + bw + gap, by, bw, bh, &s_buttons[1]);
    MakeFuncButton(parent, bx, by + bh + gap, bw, bh, &s_buttons[2]);
    MakeFuncButton(parent, bx + bw + gap, by + bh + gap, bw, bh, &s_buttons[3]);
}

void Dashboard_Update(UartLink *link)
{
    const WdwTelemetry &t = link->GetTelemetry();
    bool connected = link->IsConnected();

    ui_set_textf(s_speedVal, "%u", (unsigned)t.speedKmh);
    ui_set_textf(s_rpmVal, "%u", (unsigned)t.rpm);
    char gearBuf[2] = {t.gear ? t.gear : '-', 0};
    ui_set_text(s_gearVal, gearBuf);

    ui_set_text(s_linkLabel, connected ? "SimHub verbunden" : "warte auf SimHub ...");
    ui_set_text_color(s_linkLabel, connected ? C_GREEN : C_TEXT_MUTED);

    ui_set_textf(s_tcVal, "%u", (unsigned)t.tcLevel);
    ui_set_bg(s_tcTile, t.tcActive ? C_ACC_TC : C_TILE);
    ui_set_textf(s_absVal, "%u", (unsigned)t.absLevel);
    ui_set_bg(s_absTile, t.absActive ? C_ACC_ABS : C_TILE);

    // s_mapCar stays at the start/finish placeholder until a real position source exists - see
    // BuildTrackMap()'s comment.
}
