/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * WirelessDisplay_UI - sim racing dashboard: speed/rpm/gear/TC/ABS, a track map (placeholder -
 * see Dashboard.cpp) and four function buttons (lights/pit limiter/wipers/flash).
 *
 * Talks to the PC over the board's CH340-bridged UART0 (COM port) - no C6/ESP-NOW/dongle, and no
 * native USB either (this board's P4 USB-OTG pins don't reach a connector - confirmed on real
 * hardware). SimHub's own "Standard Serial protocol" (SimHubSerial.hpp) runs on that UART, driven
 * by vendor-message formulas in a SimHub Device Definition - no plugin, no Custom Serial Device.
 * That protocol now owns the UART, so there's no separate Serial.println debug channel while it's
 * running, and no USB HID joystick for the function buttons either - they're deferred for now
 * (WdwGamepad.hpp is unused).
 */
#include <Arduino.h>
#include "esp_log.h"
#include "hal/display_hw.h"
#include "hal/lvgl_port_v9.h"
#include "ui/ui_internal.h"
#include "UartLink.hpp"
#include "Dashboard.hpp"
#include "SimHubSerial.hpp"

#define GUI_PERIOD_MS 50

static UartLink uartLink; // no UART used here - just the telemetry decoder, fed from vendor messages
static lv_obj_t *s_mainScreen;
static uint32_t s_bootStartMs;
static bool s_bootDone;

// SimHub -> device vendor message: payload is one or more RwSlcan lines (same format the
// ESP-NOW/C6 path would have used), so UartLink's existing parser can be reused as-is.
static void OnVendorMessage(const uint8_t *data, size_t len)
{
    uartLink.FeedBytes(data, len);
}

static void BuildUi()
{
    lv_obj_t *screen = lv_obj_create(NULL); // own screen, swapped in once the boot animation is done
    lv_obj_set_style_bg_color(screen, C_BG, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    s_mainScreen = screen;

    Dashboard_Create(screen, &uartLink);
}

static void UpdateUi()
{
    Dashboard_Update(&uartLink);
}

static void TASK_UsbLink(void *)
{
    for (;;)
    {
        SimHubLink.poll();
        vTaskDelay(pdMS_TO_TICKS(1));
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

    // UART0 (-> CH340 -> COM port) is owned by the SimHub protocol from here on - no separate
    // debug Serial.println channel left on this board while it's running. Silence IDF's own
    // logging too (ESP_LOGx from our code and from vendored esp_lcd/touch driver code also write
    // to this same UART by default) so it can't inject stray bytes into the protocol stream.
    esp_log_level_set("*", ESP_LOG_NONE);

    SimHubLink.setVendorCallback(OnVendorMessage);
    SimHubLink.begin();

    display_hw_init();
    if (lvgl_port_lock(-1))
    {
        BuildUi(); // builds s_mainScreen, not shown yet - ready for when the boot animation ends
        lv_obj_t *boot = ui_boot_create();
        lv_screen_load(boot);
        ui_boot_start();
        s_bootStartMs = millis();
        lv_refr_now(NULL); // draw the boot screen's first frame now, not only on the next LVGL cycle
        lvgl_port_unlock();
    }
    delay(60); // only switch on once the first frame is on the panel
    display_set_brightness(WDW_BRIGHTNESS);

    xTaskCreatePinnedToCore(TASK_UsbLink, "usblink", 4096, nullptr, 3, nullptr, 0);
    xTaskCreatePinnedToCore(TASK_Gui, "gui", 8192, nullptr, 2, nullptr, 1);
}

void loop()
{
    vTaskDelay(pdMS_TO_TICKS(1000));
}
