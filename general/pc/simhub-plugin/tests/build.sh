#!/bin/sh
# Baut die Kern-Tests des Plugins ohne SimHub (Mono: mcs; Windows: csc aus .NET Framework 4.x).
# NEWTONSOFT=<Pfad zu Newtonsoft.Json.dll> (SimHub-Ordner oder NuGet), Vorgabe: Mono-GAC
set -e
cd "$(dirname "$0")"
NJ=${NEWTONSOFT:-$(ls /usr/lib/mono/gac/Newtonsoft.Json/*/Newtonsoft.Json.dll 2>/dev/null | head -1)}
P=../RaceWheelConfigPlugin
mkdir -p build
cp "$NJ" build/
mcs -nologo -langversion:7.2 -out:build/CoreTests.exe -r:build/Newtonsoft.Json.dll -r:System.dll -r:System.Core.dll \
    CoreTests.cs $P/RaceWheelCan.cs $P/SlcanLink.cs $P/UdsClient.cs $P/FirmwareFile.cs $P/UdsFlasher.cs
echo "OK: build/CoreTests.exe"
