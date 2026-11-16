/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * WirelessDisplay_UI - first bring-up: a status line (telemetry + radio link) and four on-screen
 * buttons wired to RW_CAN_HID_BUTTONS bits 1..4, so pressing them shows up at the dongle exactly
 * like a wheel button (see WirelessDisplay_Radio and GeneralSoftware/Display_ESPNowSender).
 *
 * Wire two free P4 GPIOs to the C6's CN5 TXD/RXD (see WirelessDisplay_Radio/platformio.ini) and
 * adjust UART_LINK_RX_PIN/TX_PIN below to match.
 */
#include <Arduino.h>
#include "hal/display_hw.h"
#include "hal/lvgl_port_v9.h"
#include "ui/ui_internal.h"
#include "UartLink.hpp"

#ifndef UART_LINK_RX_PIN
#define UART_LINK_RX_PIN 45 // free GPIO wired to the C6's CN5 TXD - adjust to your wiring
#endif
#ifndef UART_LINK_TX_PIN
#define UART_LINK_TX_PIN 46 // free GPIO wired to the C6's CN5 RXD - adjust to your wiring
#endif

#define GUI_PERIOD_MS 50

static UartLink uartLink;
static lv_obj_t *s_statusLabel;
static lv_obj_t *s_mainScreen;
static uint32_t s_bootStartMs;
static bool s_bootDone;

static void OnButtonEvent(lv_event_t *e)
{
    int button = (int)(intptr_t)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED)
    {
        uartLink.SetButton(button, true);
    }
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    {
        uartLink.SetButton(button, false);
    }
}

static void BuildUi()
{
    Serial.println("[main] BuildUi() enter");
    lv_obj_t *screen = lv_obj_create(NULL); // own screen, swapped in once the boot animation is done
    s_mainScreen = screen;

    s_statusLabel = lv_label_create(screen);
    lv_obj_set_pos(s_statusLabel, 20, 20);
    lv_label_set_text(s_statusLabel, "WirelessDisplay - waiting for radio link ...");

    static const char *names[4] = {"Btn 1", "Btn 2", "Btn 3", "Btn 4"};
    for (int i = 0; i < 4; i++)
    {
        lv_obj_t *btn = lv_button_create(screen);
        lv_obj_set_size(btn, 180, 120);
        lv_obj_set_pos(btn, 40 + i * 220, 300);
        lv_obj_add_event_cb(btn, OnButtonEvent, LV_EVENT_PRESSED, (void *)(intptr_t)(i + 1));
        lv_obj_add_event_cb(btn, OnButtonEvent, LV_EVENT_RELEASED, (void *)(intptr_t)(i + 1));
        lv_obj_add_event_cb(btn, OnButtonEvent, LV_EVENT_PRESS_LOST, (void *)(intptr_t)(i + 1));

        lv_obj_t *label = lv_label_create(btn);
        lv_label_set_text(label, names[i]);
        lv_obj_center(label);
    }
}

static void UpdateUi()
{
    const WdwTelemetry &t = uartLink.GetTelemetry();
    char buf[96];
    snprintf(buf, sizeof(buf), "%s  |  %u km/h  %u rpm  gear %c",
             uartLink.IsConnected() ? "radio link OK" : "no telemetry yet",
             (unsigned)t.speedKmh, (unsigned)t.rpm, t.gear ? t.gear : '-');
    lv_label_set_text(s_statusLabel, buf);
}

static void TASK_Link(void *)
{
    for (;;)
    {
        uartLink.Poll();
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

static void TASK_Gui(void *)
{
    TickType_t wake = xTaskGetTickCount();
    for (;;)
    {
        if (lvgl_port_lock(-1))
        {
            if (!s_bootDone && ui_boot_done(millis() - s_bootStartMs))
            {
                s_bootDone = true;
                lv_screen_load_anim(s_mainScreen, LV_SCR_LOAD_ANIM_NONE, 0, 0, true); // true = delete the boot screen
            }
            UpdateUi();
            lvgl_port_unlock();
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(GUI_PERIOD_MS));
    }
}

void setup()
{
    display_backlight_off(); // before anything else: the panel is still uninitialised (white)
    Serial.begin(115200);
    Serial.println("WirelessDisplay_UI (ESP32-P4)");

    uartLink.Begin(UART_LINK_RX_PIN, UART_LINK_TX_PIN);

    display_hw_init();
    Serial.println("[main] display_hw_init() returned");
    if (lvgl_port_lock(-1))
    {
        BuildUi(); // builds s_mainScreen, not shown yet - ready for when the boot animation ends
        lv_obj_t *boot = ui_boot_create();
        lv_screen_load(boot);
        ui_boot_start();
        s_bootStartMs = millis();
        lv_refr_now(NULL); // draw the boot screen's first frame now, not only on the next LVGL cycle
        lvgl_port_unlock();
        Serial.println("[main] boot screen started");
    }
    else
    {
        Serial.println("[main] lvgl_port_lock() failed!");
    }
    delay(60); // only switch on once the first frame is on the panel
    display_set_brightness(WDW_BRIGHTNESS);
    Serial.println("[main] backlight on");

    xTaskCreatePinnedToCore(TASK_Link, "link", 4096, nullptr, 3, nullptr, 0);
    xTaskCreatePinnedToCore(TASK_Gui, "gui", 8192, nullptr, 2, nullptr, 1);
}

void loop()
{
    vTaskDelay(pdMS_TO_TICKS(1000));
}
