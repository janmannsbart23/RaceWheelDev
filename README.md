# RaceWheel – Entwicklungs-Repo

Firmware, Hardware und PC-Software aller RaceWheel-Lenkräder. Gepflegt wird hier, das öffentliche
Release (SelfbuildRaceWheel) und der Web-Flasher (SelfbuildRaceWheel_Flasher) werden daraus erzeugt.
Hervorgegangen aus dem Repo `RaceWheel` (archiviert, alte History dort).

```
PC (SimHub, Desktop-App, Web-Flasher) ──USB── Dongle ──ESP-NOW── Lenkrad ESP32-S3 ──CAN 500k── Lenkrad STM32G473
                                                         │                 └── Display ESP32-P4 (ADW)
                                                         └── WS2812-LED-Kette
```

## Aufbau

| Ordner | Inhalt |
|---|---|
| `wheels/BasicGT3`, `AdvancedGT3`, `AdvancedDisplayWheel`, `AdvancedDisplayWheelClutch` | aktive Lenkräder: `STM32/` (CubeIDE-Projekt), `Hardware/` (EasyEDA), `Mechanical/` |
| `wheels/M2Cup`, `wheels/BMWM2Comp` | eigene Lenkräder (M2 Cup Eigenbau, Umbau BMW-M2-Competition-Lenkrad), nicht im Release, eigene STM32_Library-Kopie |
| `wheels/legacy/GT3Wheel`, `wheels/legacy/DisplayWheel` | abgelöste Lenkräder, nur zum Nachschlagen |
| `general/firmware/wheel-esp` | Lenkrad-ESP32-S3: Funk, CAN-Gateway, LEDs, Gamepad (ein env je Lenkrad) |
| `general/firmware/display` | Dashboard AdvancedDisplayWheel (ESP32-P4, LVGL, PC-Simulator) |
| `general/firmware/dongle` | USB-Dongle (LilyGO T-Dongle-S3): SLCAN, Joystick, SimHub-LEDs |
| `general/firmware/wireless-display-*` | Wireless Display (ESP32-C6-Funk, UI, Flasher) – in Arbeit, noch nicht im Release |
| `general/common/include` | CAN-Schema `RaceWheelCan.h`, SLCAN-Helfer, Funk-Drosselung |
| `general/libs/STM32_Library`, `ESP32_Library` | gemeinsame Bibliotheken (Git-Submodule, Quellcode) |
| `general/pc/desktop-app` | Desktop-App (Electron): Firmware, Live-Test, Einstellungen, Diagnose für alle Lenkräder |
| `general/pc/webflasher` | Firmware-Updater im Browser (Web Serial) |
| `general/pc/simhub-profile`, `simhub-plugin` | SimHub-Geräte, LED-Profile, Custom-Serial-Skripte, Konfig-Plugin |
| `docs/` | Logos und Dokumentation, u. a. `settings-dids.md` (Einstellungen per UDS) |
| `tools/` | `release_sync_check.py` (Abgleich mit SelfbuildRaceWheel) |

Die Ordner liegen genauso wie im Release-Repo, relative Pfade sind in beiden gleich.

## Klonen

```bash
git clone --recursive https://github.com/janmannsbart23/RaceWheelDev.git
# schon geklont:
git submodule update --init
```

## Bauen

**ESP32** (VS Code + PlatformIO, pioarduino 55.03.39): Projektordner unter `general/firmware/` öffnen,
env wählen (`basicgt3`, `advancedgt3`, `advanceddisplay`; `adw_display` / `adw_display_r3`;
`lilygo-t-dongle-s3`). `ESP32_Library` wird über `symlink://../../libs/ESP32_Library` eingebunden.

**STM32** (STM32CubeIDE): `wheels/<Lenkrad>/STM32` als bestehendes Projekt importieren. Die Bibliothek
hängt als Linked Folder `STM32_Lib` → `general/libs/STM32_Library` im Projekt.

**UDS-Bootloader**: `general/libs/ESP32_Library/UdsBootloader` (PlatformIO).

## Release

1. Firmware bauen, Versionen hochzählen.
2. Änderungen nach SelfbuildRaceWheel übernehmen (gleiche Ordner) und prüfen:
   `python tools/release_sync_check.py`
3. Im Release-Repo `release-bin` aktualisieren und mit `general/pc/webflasher/tools/make_release.py`
   den Web-Flasher nach SelfbuildRaceWheel_Flasher erzeugen.

## Lizenz

Software: [PolyForm Noncommercial 1.0.0](LICENSE.md), Hardware: [CC BY-NC-SA 4.0](LICENSE-HARDWARE.md).
© 2024–2026 Jan Lenz
