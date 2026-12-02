/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * SideLeds.hpp - colours of the side encoders and buttons, changeable via UDS, stored in flash
 *
 * One UDS DID per LED (or whole encoder), value u32 0x00RRGGBB (like SetLed(int, uint32_t)):
 *   0x1110 led_enc_thumb_l    0x1114 led_btn_l_top_0    0x1119 led_btn_r_top_0
 *   0x1112 led_enc_thumb_r    0x1115 led_btn_l_top_1    0x111A led_btn_r_top_1
 *                             0x1116 led_btn_l_top_2    0x111B led_btn_r_top_2
 *                             0x1117 led_btn_l_bot_0    0x111C led_btn_r_bot_0
 * BasicGT3: no side encoders, one button at the bottom of each side. Same DIDs as on the other
 * wheels; the missing ones (0x1111, 0x1113, 0x1118, 0x111D) do not exist here.
 * Writing (extended session + seed/key) changes the colour immediately, but only in RAM.
 *
 *   0x111F led_colors_save    read: 1 = colours differ from the stored state
 *                             write: 1 = save colours to flash
 *                                        2 = discard changes (stored state)
 *                                        3 = default colours (RAM only, save with 1)
 *
 * The colour values go to the strip unchanged: for the GRB LEDs (bottom right) swap G and R,
 * as before in the code.
 *
 *   SideLedsInit();                  // once after CWheelSystem::Init (loads from CNVStore)
 *   SideLedsApply(strips);           // in the LED task before Show()
 */
#ifndef SIDELEDS_HPP_
#define SIDELEDS_HPP_

class CVirtualLedStrip;

struct SSideLedStrips {
	CVirtualLedStrip *leftThumbEncoder;
	CVirtualLedStrip *rightThumbEncoder;
	CVirtualLedStrip *leftButtonsTop;
	CVirtualLedStrip *leftButtonsBot;
	CVirtualLedStrip *rightButtonsTop;
	CVirtualLedStrip *rightButtonsBot;
};

/** Load the stored colours (nothing stored: default colours) */
void SideLedsInit();

/** Write the current colours to the strips (without Show) */
void SideLedsApply(const SSideLedStrips &s);

#endif /* SIDELEDS_HPP_ */
