#!/bin/sh
# Copyright (c) 2024-2026 Jan Lenz
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#
# Free for personal and other noncommercial use. Commercial use requires permission.
# License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0

# Host tests of the portable dongle parts (g++ on the PC)
#   ./build.sh && ./build/test_dongle && ./build/test_simhub && ./build/test_ledforward
# ESP32_Library lives next to RaceWheel (C:\GIT\ESP32_Library), otherwise set LIB=...
set -e
cd "$(dirname "$0")"
LIB=${LIB:-../../../../libs/ESP32_Library/src}
mkdir -p build
g++ -std=gnu++17 -O1 -g -Wall -I../../../Common test_dongle.cpp -o build/test_dongle
FILES=$(find $LIB/Lib -name "*.cpp" | grep -v -e CCanTwai -e Wireless -e USB)
g++ -std=gnu++17 -O1 -g -Wall -Wno-unused-parameter -DUDS_HOST_TEST -I$LIB -I$LIB/../tests/host/stub \
    test_simhub.cpp ../../src/SimHubLeds.cpp $FILES -o build/test_simhub
g++ -std=gnu++17 -O1 -g -Wall -I$LIB test_ledforward.cpp ../../src/SimHubLedForward.cpp -o build/test_ledforward
echo "OK: build/test_dongle, build/test_simhub, build/test_ledforward"
