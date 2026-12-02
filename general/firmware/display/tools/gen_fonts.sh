#!/bin/sh
# Copyright (c) 2024-2026 Jan Lenz
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#
# Free for personal and other noncommercial use. Commercial use requires permission.
# License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0

# Generates the LVGL fonts in src/ui/fonts from tools/fonts/*.ttf (Barlow Condensed, OFL).
# Requires: npm i -g lv_font_conv@1.5.2
set -e
cd "$(dirname "$0")"
OUT=../src/ui/fonts
F=fonts
ASCII=0x20-0x7E,0xB0
NUM="0x20,0x2B-0x3A,0x25"   # space + , - . / 0-9 : %
gen() { # name ttf size range
  lv_font_conv --no-compress --no-prefilter --bpp 4 --size "$3" --font "$F/$2" -r "$4" \
    --format lvgl --lv-include lvgl.h -o "$OUT/$1.c"
}
gen font_gear   BarlowCondensed-Black.ttf    250 "0x30-0x39,0x4E,0x52,0x2D"
gen font_popup  BarlowCondensed-Black.ttf    150 "$NUM,0x4E,0x52"
gen font_num_xl BarlowCondensed-Bold.ttf      96 "$NUM"
gen font_num_l  BarlowCondensed-Bold.ttf      64 "$NUM"
gen font_num_m  BarlowCondensed-Bold.ttf      44 "$ASCII"
gen font_txt_l  BarlowCondensed-Bold.ttf      32 "$ASCII"
gen font_txt_m  BarlowCondensed-SemiBold.ttf  22 "$ASCII"
gen font_txt_s  BarlowCondensed-SemiBold.ttf  16 "$ASCII"

# ---- style pages (A uses the Barlow fonts above)
GEAR="$NUM,0x4E,0x52"
# B formula wheel: Titillium Web
gen font_b_gear  TitilliumWeb-Black.ttf      230 "$GEAR"
gen font_b_num54 TitilliumWeb-Black.ttf       54 "$NUM,0x50"
gen font_b_num40 TitilliumWeb-Black.ttf       40 "$NUM"
gen font_b_txt30 TitilliumWeb-Bold.ttf        30 "$ASCII"
gen font_b_txt20 TitilliumWeb-Bold.ttf        20 "$ASCII"
# F night race/neon: Orbitron + Rajdhani
gen font_f_gear  Orbitron-Black.ttf          160 "$GEAR"
gen font_f_num48 Orbitron-Bold.ttf            48 "$NUM"
gen font_f_num32 Orbitron-Bold.ttf            32 "$NUM"
gen font_f_txt38 Rajdhani-Bold.ttf            38 "$ASCII"
gen font_f_txt15 Rajdhani-SemiBold.ttf        15 "$ASCII"
# H endurance: IBM Plex Sans Condensed
gen font_h_gear  IBMPlexSansCondensed-Bold.ttf   116 "$GEAR"
gen font_h_34    IBMPlexSansCondensed-Bold.ttf    34 "$ASCII"
gen font_h_24    IBMPlexSansCondensed-Bold.ttf    24 "$ASCII"
gen font_h_14    IBMPlexSansCondensed-Medium.ttf  14 "$ASCII"
# L delta traffic light: Saira Condensed
gen font_l_big   SairaCondensed-Black.ttf    200 "$GEAR"
gen font_l_num52 SairaCondensed-Black.ttf     52 "$NUM"
gen font_l_num30 SairaCondensed-Bold.ttf      30 "$NUM"
gen font_l_txt24 SairaCondensed-Bold.ttf      24 "$ASCII"
gen font_l_txt18 SairaCondensed-Bold.ttf      18 "$ASCII"
