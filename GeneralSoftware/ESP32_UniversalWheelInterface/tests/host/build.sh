#!/bin/sh
# Copyright (c) 2024-2026 Jan Lenz
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#
# Free for personal and other noncommercial use. Commercial use requires permission.
# License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0

# Host tests of the LED parts and the update display (g++ on the PC), one run per wheel:
#   ./build.sh
# ESP32_Library lives next to RaceWheel (C:\GIT\ESP32_Library), otherwise set LIB=...
# test_leds needs the library sources, test_update only its headers.
set -e
cd "$(dirname "$0")"
LIB=${LIB:-../../../../../ESP32_Library/src}
DONGLE=${DONGLE:-../../../Display_ESPNowSender/src}
COMMON=${COMMON:-../../../Common}
mkdir -p build
for v in WHEEL_BASICGT3 WHEEL_ADVANCEDGT3 WHEEL_ADVANCEDDISPLAY; do
    if [ -f $LIB/Lib/Peripheral/Light/CWS2812Strip.cpp ]; then
        g++ -std=gnu++17 -O1 -g -Wall -I$LIB -I../../src -DWHEEL_VARIANT=$v test_leds.cpp ../../src/WheelLeds.cpp ../../src/WheelLedIntro.cpp \
            $LIB/Lib/Peripheral/Light/CWS2812Strip.cpp $LIB/Lib/Platform/Platform.cpp $DONGLE/SimHubLedForward.cpp -o build/test_leds_$v
        ./build/test_leds_$v
    fi
    g++ -std=gnu++17 -O1 -g -Wall -I$LIB -I../../src -I$COMMON -DWHEEL_VARIANT=$v test_update.cpp ../../src/UpdateMonitor.cpp \
        ../../src/WheelUpdateLeds.cpp -o build/test_update_$v
    ./build/test_update_$v
done
[ -f $LIB/Lib/Peripheral/Light/CWS2812Strip.cpp ] || echo "test_leds skipped: needs the ESP32_Library sources (LIB=.../ESP32_Library/src)"
