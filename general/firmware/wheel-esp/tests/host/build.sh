#!/bin/sh
# Copyright (c) 2024-2026 Jan Lenz
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#
# Free for personal and other noncommercial use. Commercial use requires permission.
# License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0

# Host tests of the LED parts and the update display (g++ on the PC), one run per wheel:
#   ./build.sh
# ESP32_Library: submodule general/libs/ESP32_Library, otherwise set LIB=...
# test_leds needs the library sources, test_update only its headers.
set -e
cd "$(dirname "$0")"
LIB=${LIB:-../../../../libs/ESP32_Library/src}
DONGLE=${DONGLE:-../../../dongle/src}
COMMON=${COMMON:-../../../../common/include}
mkdir -p build
for v in WHEEL_BASICGT3 WHEEL_ADVANCEDGT3 WHEEL_ADVANCEDDISPLAY; do
    if [ -f $LIB/Lib/Peripheral/Light/CWS2812Strip.cpp ]; then
        g++ -std=gnu++17 -O1 -g -Wall -I$LIB -I../../src -DWHEEL_VARIANT=$v test_leds.cpp ../../src/WheelLeds.cpp ../../src/WheelLedColors.cpp ../../src/WheelLedIntro.cpp \
            $LIB/Lib/Peripheral/Light/CWS2812Strip.cpp $LIB/Lib/Platform/Platform.cpp $DONGLE/SimHubLedForward.cpp -o build/test_leds_$v
        ./build/test_leds_$v
    fi
    g++ -std=gnu++17 -O1 -g -Wall -I$LIB -I../../src -I$COMMON -DWHEEL_VARIANT=$v test_update.cpp ../../src/UpdateMonitor.cpp \
        ../../src/WheelUpdateLeds.cpp -o build/test_update_$v
    ./build/test_update_$v
    # settings DIDs (WheelSettings.cpp, WheelLedConfig.cpp): Arduino/Preferences come from stub/
    g++ -std=gnu++17 -O1 -g -Wall -Istub -I$LIB -I../../src -DWHEEL_VARIANT=$v test_settings.cpp ../../src/WheelSettings.cpp \
        ../../src/WheelLedColors.cpp ../../src/WheelLedConfig.cpp \
        ../../src/Gamepad.cpp ../../src/CImpulsEncoder.cpp $LIB/Lib/Protocols/UDS/CUdsDidRegistry.cpp $LIB/Lib/Platform/Platform.cpp \
        -o build/test_settings_$v
    ./build/test_settings_$v
done
[ -f $LIB/Lib/Peripheral/Light/CWS2812Strip.cpp ] || echo "test_leds skipped: needs the ESP32_Library sources (LIB=.../ESP32_Library/src)"
