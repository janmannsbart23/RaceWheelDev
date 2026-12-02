/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * SideLeds.cpp - see SideLeds.hpp
 */
#include "stm32g4xx_hal.h"   // before the LED classes (they check HAL_SPI_MODULE_ENABLED)
#include "SideLeds.hpp"
#include <cstdint>
#include <cstring>
#include <Lib/Peripheral/Light/CVirtualLedStrip.hpp>
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>
#include <Lib/System/CNVStore.hpp>

namespace eSideLed {
enum : uint8_t {
	ENC_THUMB_L, ENC_SIDE_L, ENC_THUMB_R, ENC_SIDE_R,     // whole encoder (SetAllLeds)
	BTN_L_TOP_0, BTN_L_TOP_1, BTN_L_TOP_2, BTN_L_BOT_0, BTN_L_BOT_1,
	BTN_R_TOP_0, BTN_R_TOP_1, BTN_R_TOP_2, BTN_R_BOT_0, BTN_R_BOT_1,
	COUNT
};
}

/** All colours, 0x00RRGGBB - byte-copyable so CNVStore can store it */
struct SSideLedConfig {
	uint32_t color[eSideLed::COUNT];
};

#define NV_ID_SIDE_LEDS 0x0100   // CNVStore-ID

static const SSideLedConfig DEFAULT_COLORS = { {
	0x0000FF, 0xFFFFFF, 0x00FF00, 0xFFFFFF,             // thumb left, side left, thumb right, side right
	0x550000, 0x000055, 0x005500, 0x00554A, 0x345500,   // top left 0..2, bottom left 0..1
	0x005500, 0x000055, 0x550000, 0x554A00, 0x550055,   // top right 0..2, bottom right 0..1 (GRB)
} };

static SSideLedConfig s_cfg = DEFAULT_COLORS;

/** Stored state (or defaults if nothing is stored) */
static SSideLedConfig StoredColors() {
	SSideLedConfig cfg = DEFAULT_COLORS;
	CNVStore::Instance().Get(NV_ID_SIDE_LEDS, cfg);
	return cfg;
}

void SideLedsInit() {
	s_cfg = StoredColors();
}

void SideLedsApply(const SSideLedStrips &s) {
	const uint32_t *c = s_cfg.color;   // u32 accesses are atomic, UDS writes from the CAN task
	s.leftThumbEncoder->SetAllLeds(c[eSideLed::ENC_THUMB_L]);
	s.leftSideEncoder->SetAllLeds(c[eSideLed::ENC_SIDE_L]);
	s.rightThumbEncoder->SetAllLeds(c[eSideLed::ENC_THUMB_R]);
	s.rightSideEncoder->SetAllLeds(c[eSideLed::ENC_SIDE_R]);
	s.leftButtonsTop->SetLed(0, c[eSideLed::BTN_L_TOP_0]);
	s.leftButtonsTop->SetLed(1, c[eSideLed::BTN_L_TOP_1]);
	s.leftButtonsTop->SetLed(2, c[eSideLed::BTN_L_TOP_2]);
	s.leftButtonsBot->SetLed(0, c[eSideLed::BTN_L_BOT_0]);
	s.leftButtonsBot->SetLed(1, c[eSideLed::BTN_L_BOT_1]);
	s.rightButtonsTop->SetLed(0, c[eSideLed::BTN_R_TOP_0]);
	s.rightButtonsTop->SetLed(1, c[eSideLed::BTN_R_TOP_1]);
	s.rightButtonsTop->SetLed(2, c[eSideLed::BTN_R_TOP_2]);   // in game: pit limiter indicator
	s.rightButtonsBot->SetLed(0, c[eSideLed::BTN_R_BOT_0]);
	s.rightButtonsBot->SetLed(1, c[eSideLed::BTN_R_BOT_1]);
}

// ------------------------------------------------------------------ UDS
static bool SetColor(uint8_t index, uint32_t rgb) {
	if (rgb > 0xFFFFFF) {
		return false;   // -> NRC requestOutOfRange
	}
	s_cfg.color[index] = rgb;   // RAM only, visible with the next SideLedsApply
	return true;
}

#define SIDE_LED_DID(did, index, name) \
	UDS_EXPOSE_GETSET(did, name, []() { return s_cfg.color[index]; }, \
			[](uint32_t v) { return SetColor(index, v); })

SIDE_LED_DID(0x1110, eSideLed::ENC_THUMB_L, "led_enc_thumb_l");
SIDE_LED_DID(0x1111, eSideLed::ENC_SIDE_L, "led_enc_side_l");
SIDE_LED_DID(0x1112, eSideLed::ENC_THUMB_R, "led_enc_thumb_r");
SIDE_LED_DID(0x1113, eSideLed::ENC_SIDE_R, "led_enc_side_r");
SIDE_LED_DID(0x1114, eSideLed::BTN_L_TOP_0, "led_btn_l_top_0");
SIDE_LED_DID(0x1115, eSideLed::BTN_L_TOP_1, "led_btn_l_top_1");
SIDE_LED_DID(0x1116, eSideLed::BTN_L_TOP_2, "led_btn_l_top_2");
SIDE_LED_DID(0x1117, eSideLed::BTN_L_BOT_0, "led_btn_l_bot_0");
SIDE_LED_DID(0x1118, eSideLed::BTN_L_BOT_1, "led_btn_l_bot_1");
SIDE_LED_DID(0x1119, eSideLed::BTN_R_TOP_0, "led_btn_r_top_0");
SIDE_LED_DID(0x111A, eSideLed::BTN_R_TOP_1, "led_btn_r_top_1");
SIDE_LED_DID(0x111B, eSideLed::BTN_R_TOP_2, "led_btn_r_top_2");
SIDE_LED_DID(0x111C, eSideLed::BTN_R_BOT_0, "led_btn_r_bot_0");
SIDE_LED_DID(0x111D, eSideLed::BTN_R_BOT_1, "led_btn_r_bot_1");

// Save only on command: 1 = save, 2 = discard, 3 = default colours (RAM)
UDS_EXPOSE_GETSET(0x111F, "led_colors_save",
		[]() {
			SSideLedConfig stored = StoredColors();
			return (uint8_t) (memcmp(&stored, &s_cfg, sizeof(s_cfg)) != 0 ? 1 : 0);
		},
		[](uint8_t v) {
			CNVStore &nv = CNVStore::Instance();
			switch (v) {
			case 1:   // UDS runs in the CAN task (like Persist) -> straight to flash, the response reports the result
				return nv.Set(NV_ID_SIDE_LEDS, s_cfg) && nv.CommitNow();
			case 2:
				s_cfg = StoredColors();
				return true;
			case 3:
				s_cfg = DEFAULT_COLORS;
				return true;
			default:
				return false;
			}
		});
