# RaceWheel Config Plugin (SimHub)

Ersetzt die bisherige SimHub "Custom Serial Device"-Konfiguration
(`../../../GeneralSoftware/Simhub Profile/SerialDevice.txt`) UND die komplette
Konfigurationsoberfläche für die Taster-Farben — alles lebt jetzt in einer
einzigen SimHub-Plugin-Seite, keine separate App/Website mehr nötig. Das
Plugin übernimmt den COM-Port des Dongles komplett selbst. Ab Plugin 2.0.0
(„Wireless CAN“) ist der Dongle ein **SLCAN-Adapter** für den Lenkrad-CAN:
Telemetrie, LED-Farben, Tasten und Firmware-Updates laufen als CAN-Frames
(Schema: `GeneralSoftware/Common/RaceWheelCan.h` bzw. `RaceWheelCan.cs`).
Dafür nötig: Dongle `Display_ESPNowSender` 2.0.0 und Lenkrad `Wheel_ESP` 2.0.0.

## Bauen

1. Visual Studio 2022 installieren (Community reicht), Workload **".NET
   Desktop Development"** dabei auswählen.
2. `RaceWheelConfigPlugin.sln` in diesem Ordner öffnen.
3. Build (Strg+Shift+B). Ein Post-Build-Schritt kopiert die DLL automatisch
   nach `%SIMHUB_INSTALL_PATH%` (SimHub-Installationsordner) — diese
   Umgebungsvariable ist auf diesem Rechner bereits gesetzt.

## Debuggen

- Rechtsklick auf das Projekt → Eigenschaften → Debug → "Start external
  program" auf `C:\Program Files (x86)\SimHub\SimHubWPF.exe` setzen, dann F5.
  SimHub startet, das Plugin wird automatisch geladen (liegt ja im
  Installationsordner) und du kannst Breakpoints setzen.

## Wichtig: alte Serial-Device-Konfiguration deaktivieren

Damit nicht zwei SimHub-Komponenten gleichzeitig denselben COM-Port öffnen
wollen: In SimHub unter "Additional Serial Devices" das Profil
`RaceWheel.shsds` (bzw. das dort konfigurierte Custom Serial Device)
**deaktivieren oder löschen**, sobald das Plugin läuft und denselben Port
bedient.

## Benutzung

Im linken SimHub-Menü auf **"RaceWheel Config"** klicken. Oben Lenkrad
auswählen (aktuell BasicGT3 oder AdvancedDisplayWheel), Foto wählen (oder das
mitgelieferte Standardbild bei AdvancedDisplayWheel verwenden), Marker auf die
Taster ziehen, per Klick auf einen Marker/Swatch eine Farbe wählen (öffnet den
normalen Windows-Farbwähler), "Push to Wheel" klicken. Foto, Marker-Positionen
und Farben werden automatisch pro Lenkrad gespeichert (SimHub-Plugin-Settings)
und beim nächsten SimHub-Start wiederhergestellt.

- **BasicGT3** (`mode: fixed` in `WheelProfiles.cs`): feste, mit der Firmware
  verdrahtete Slots (siehe Tabelle dort). Push funktioniert real.
- **AdvancedDisplayWheel** (`mode: freeform`): noch keine Firmware-Anbindung,
  reine Planung — beliebig viele Marker anlegen/umbenennen/entfernen, "Push"
  zeigt nur einen Hinweis statt etwas an die Hardware zu senden.

Ein weiteres Lenkrad als reines Planungsprofil hinzufügen: einen neuen Eintrag
in `WheelProfiles.All` (`WheelProfiles.cs`) mit `Freeform = true` ergänzen,
optional ein Referenzbild unter `Assets/` als eingebettete Ressource
hinzufügen (`DefaultImageResourceSuffix` setzen, Datei in der `.csproj` als
`EmbeddedResource` eintragen).

## Auf dem Draht (CAN über SLCAN)

Das Plugin öffnet den Kanal (`S6` = 500 kbit/s, `O`) und sendet/empfängt
`t`/`T`-Zeilen. Belegung siehe `RaceWheelCan.cs`:

| ID | Richtung | Inhalt |
|---|---|---|
| 0x201..0x208 | PC → STM32 | Telemetrie aus dem Telemetrie-Skript (JSON wie bisher → `RaceWheelCan.EncodeTelemetry`, gleiche Umrechnung wie die alte Wheel_ESP-Firmware) |
| 0x210 | PC → STM32 | LED-Farbe, ein Frame je Slot: Slot, R, G, B |
| 0x220 / 0x221 | Lenkrad → PC | Tastenmaske (64 Bit LE) / Kupplung, Multiswitch, Seite, Bitepoint, Lenkrad-Variante |
| 0x222 / 0x223 | Dongle → PC | Funkstatus + MAC des Lenkrads / eigene MAC, FW-Version |
| 0x224 | PC → Dongle | Byte 0 = 1: Lenkrad vergessen, neu koppeln |
| 0x1144F5/6/701 | → PC | Heartbeats STM32 / Lenkrad-ESP / Dongle (Version, Bootloader-Bit) |
| 0x114405/6/701 | PC ↔ | UDS (Anfrage, Antwort +0x40) |

Die alten Display-ESPs und Flaggen bekommen die Telemetrie weiter als
`telemetryData_t` – der Dongle baut sie aus den CAN-Frames wieder auf.

**Der COM-Port gehört dem Plugin, solange SimHub läuft.** Das UDS Tool
(Interface „SLCAN“, 500 kbit/s, Scan 0x11440500–0x114407FF) nur bei
geschlossenem SimHub oder abgewähltem Port benutzen.

## Reiter „Firmware“

- **Verbindung:** Dongle (Version, MAC, gekoppeltes Lenkrad, Funk ok), Lenkrad-ESP und STM32
  (aus den Heartbeats: App oder UDS-Bootloader, Version).
- **Lenkrad neu koppeln** (Dongle vergisst das Lenkrad), **Lenkrad-ESP / STM32 neu starten** (UDS `11 01`).
- **Update starten** – per UDS über den Dongle, wie das UDS Tool:
  - `firmware.bin` (`Wheel_ESP/.pio/build/<lenkrad>/firmware.bin`) → Lenkrad-ESP. Version und
    Ziel-Lenkrad stehen in der Datei; passt das Lenkrad nicht, fragt das Plugin nach.
  - `.hex` / `.srec` der Lenkrad-App (ab 0x08008000, höchstens 164 KB) → STM32.
  - Ablauf: Silent-Broadcast → `10 02` (App startet ihren UDS-Bootloader) → Seed/Key →
    `34` → `36`-Blöcke (3 Wiederholungen je Block) → `37` mit CRC-32 → `11 01`.
  - Während des Updates ruht die Telemetrie.
- Das erste Flashen (ESP-UDS-Bootloader, Wheel_ESP 2.0.0, Dongle 2.0.0) geht nur per USB.

## Tests ohne SimHub

```
cd tests
./build.sh && mono build/CoreTests.exe     # SLCAN, ISO-TP/UDS, Seed/Key (RFC 4493), HEX/SREC, Telemetrie
python3 e2e_flash.py                       # Flash über SLCAN gegen den echten STM32-Bootloader (Host-Simulation)
```

Unter Windows statt `mcs`/`mono` die Dateien mit `csc` aus .NET Framework 4.x übersetzen.
