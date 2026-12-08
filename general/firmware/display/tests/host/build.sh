#!/bin/sh
# Copyright (c) 2024-2026 Jan Lenz
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#
# Free for personal and other noncommercial use. Commercial use requires permission.
# License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0

# Host tests without ESP32:  tests/host/build.sh && tests/host/build/test_pages (test_sectors, test_clutch, test_notify, test_trace)
set -e
cd "$(dirname "$0")"
mkdir -p build
g++ -std=gnu++17 -Wall -Istub -I../../src -I../../../../common/include test_pages.cpp ../../src/Telemetry.cpp -o build/test_pages
gcc -std=c11 -Wall -c ../../src/ui/sector_delta.c -o build/sector_delta.o
g++ -std=gnu++17 -Wall -I../../src test_sectors.cpp build/sector_delta.o -o build/test_sectors
gcc -std=c11 -Wall -c ../../src/ui/clutch_setup.c -o build/clutch_setup.o
g++ -std=gnu++17 -Wall -I../../src -I../../src/ui test_clutch.cpp build/clutch_setup.o -o build/test_clutch
gcc -std=c11 -Wall -c ../../src/ui/notify.c -o build/notify.o
g++ -std=gnu++17 -Wall -I../../src -I../../src/ui test_notify.cpp build/notify.o -o build/test_notify
gcc -std=c11 -Wall -c ../../src/ui/pedal_trace.c -o build/pedal_trace.o
g++ -std=gnu++17 -Wall -I../../src -I../../src/ui test_trace.cpp build/pedal_trace.o -o build/test_trace
echo "built: tests/host/build/test_pages, test_sectors, test_clutch, test_notify, test_trace"
