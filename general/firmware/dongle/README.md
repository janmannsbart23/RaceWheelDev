# dongle (früher Display_ESPNowSender) – USB-Dongle (5.5.0, Arduino-Core 3.x)

LilyGO T-Dongle-S3 am PC. Gemeinsamer Code in `general/common/include`:
`RaceWheelCan.h` (CAN-IDs), `RwSlcan.h` (SLCAN-Zeile <-> `RwCanFrame`, USB-Seite).
Funk: `EspNowCanBus` aus der ESP32_Library (`general/libs/ESP32_Library`, ab 2.0.0) – dieselbe Klasse wie
im Lenkrad-ESP und im UDS-Bootloader.

```
PC ──USB (SLCAN)── Dongle ──ESP-NOW (je Paket eine SLCAN-Zeile)── Lenkrad-ESP ──CAN── STM32
```

| Richtung | Was passiert |
|---|---|
| Telemetrie (SimHub) | SimHub schickt die Telemetrie als SLCAN-Zeilen 0x201..0x208 (`general/pc/simhub-profile/SerialDevice_CAN/`), die per ESP-NOW ans Lenkrad gehen – ab 5.5.0 nur bei Änderung, sonst alle 250 ms (`TELEMETRY_REFRESH_MS`); der Lenkrad-ESP hält den letzten Stand und schickt ihn ohnehin zyklisch an den STM32. Die alte JSON-Zeile `{...}` wird weiter verstanden (→ `telemetryData_t`-Broadcast). |
| PC → Funk | Gültige SLCAN-Frame-Zeilen (`t…`/`T…`) vom USB werden unverändert per ESP-NOW gesendet (Antwort `z`/`Z`). Andere Befehle (`O`, `C`, `S6` …) werden nur mit `\r` bestätigt – der Kanal ist immer offen, 500 kbit/s. |
| Funk → PC | Jedes ESP-NOW-Paket wird auf SLCAN-Format geprüft; gültige Frames gehen als SLCAN-Zeile an den PC und durch die `switch`-Anweisung in `OnAirFrame()`. |
| Joystick | `0x400` = Tastenmaske, `0x401` Byte 2 = kombinierte Kupplung (0..100 → Achse 0..255), Byte 4 = Variante. Kommen 200 ms keine Tasten, werden alle losgelassen. |
| Funk/Koppeln | Standard (ab 5.2.0): `DONGLE_LEARN_WHEEL=1`, siehe unten. Mit 0: Broadcast, Frames von allen Absendern werden angenommen. `sendMessage` wartet je Paket auf die Sende-Quittung (ein Paket unterwegs), damit ISO-TP-Bursts beim Flashen ankommen. Mit `-DDONGLE_LEARN_WHEEL=1`: das erste Lenkrad, das sendet, wird gemerkt (NVS), andere ignoriert, Unicast mit Bestätigung; Taste am Dongle = vergessen. |
| Status 0x222 | Alle 500 ms an Lenkrad und PC: Bit 0 Funk ok, Bit 1 Lenkrad-MAC bekannt (gelernt bzw. letzter Absender), Bit 2 Tasten kommen, Byte 1..6 Lenkrad-MAC, Byte 7 Variante. Für das Lenkrad ist es das Lebenszeichen: ohne Frames vom Dongle meldet der Lenkrad-ESP dem STM32 „kein Funk“ (0x201 Bit 1) und der STM32 schaltet die Encoder-LEDs aus. |
| Joystick-Report | seit 5.1.0 mit Report-ID 1 (das HID-Interface hat jetzt zwei Kanäle). Tasten und Achse unverändert. |
| SimHub-LEDs | HID-Kanal 0x68 („SimHub Standard HID“), Farben gehen per UDS an das Lenkrad, siehe unten. 0x222 Byte 0: Bit 3 = SimHub sendet, Bit 4 = Dongle ist am Lenkrad-STM32 freigeschaltet. |
| LED | blau = nichts vom Lenkrad, grün = Lenkrad sendet (letzte 3 s). |
| alte Empfänger | Display-ESPs und Flaggen bekommen weiter `telemetryData_t` per Broadcast, aufgebaut aus 0x201..0x208 (`LegacyTelemetry.hpp`, höchstens 20/s, vor 5.5.0 100/s). Abschalten: `-DLEGACY_TELEMETRY_BROADCAST=0`. |

Kein Flashen über Funk, keine eigene UDS-Diagnose, kein CAN FD.

## SimHub-Gerät je Lenkrad (ab 5.4.0, Joystick/COM-Port fest ab 5.4.1)

Joystick und COM-Port sind immer dasselbe Gerät (VID 0x303A, PID 0x1001, Name „RaceWheel“,
Seriennummer = MAC des Dongles): Spiele, UDS Tool und SimHub-Telemetrie bleiben beim Lenkradwechsel
unverändert. Je Lenkrad unterscheidet sich nur der SimHub-LED-Kanal (Usage Page 0xFF00):

| Lenkrad (Variante aus 0x401 Byte 4) | HID-Usage des LED-Kanals | LEDs (SimHub) |
|---|---|---|
| keins zugeordnet | 0x01 | – |
| 1 BasicGT3 | 0x11 | 55 |
| 2 AdvancedGT3 (BMW GT3 RGB) | 0x12 | 91 |
| 3 AdvancedDisplayWheel | 0x13 | 74 |

- Ablauf (`DONGLE_LEARN_WHEEL=1`): erstes Lenkrad, das sendet, wird gelernt (MAC im NVS). Meldet es
  in 0x401 eine andere Variante als die angemeldete, speichert der Dongle sie und startet neu
  (ca. 1 s, der HID-Deskriptor wird nur beim Anmelden gelesen).
- **Lenkradwechsel ohne Taste (ab 5.4.2):** Sendet das gelernte Lenkrad 3 s lang nichts
  (`DONGLE_RELEARN_MS`, 0 = aus) und ein anderes Lenkrad sendet, lernt der Dongle das neue (MAC im
  NVS, SimHub-Bild komplett neu). Hat es eine andere Variante, folgt wie oben Zuordnung + Neustart.
  Solange das alte Lenkrad noch sendet, bleibt der Dongle bei ihm (zwei eingeschaltete Lenkräder
  stören sich nicht). Auch direkt nach dem Einschalten des Dongles gilt die 3-s-Wartezeit.
- **Taste am Dongle:** Lenkrad-MAC und Zuordnung löschen, Neustart (Usage 0x01); das nächste
  Lenkrad, das sendet, wird gelernt.
- Ein vor 5.4.0 gelerntes Lenkrad wird automatisch übernommen (erster 0x401 → Zuordnung, Neustart).
- Technisch: `ARDUINO_USB_CDC_ON_BOOT=0`, der COM-Port ist `PcSerial` in `main.cpp`; Name und
  Usage werden in `setup()` vor `USB.begin()` gesetzt (`src/UsbIdentity.hpp`).

**SimHub:** je Lenkrad ein eigenes Gerät (Device definition authoring tools → New): Standard HID,
VID 0x303A / PID 0x1001, Usage Page 0xFF00, **Usage aus der Tabelle**, LED-Report 0x68 / 64 Byte,
LED-Anzahl des Lenkrads. LED-Nummern: README von `general/firmware/wheel-esp`.

## SimHub-LEDs an den Lenkrad-ESP (ab 5.3.0, Standard)

Steuert der Lenkrad-ESP die WS28-Kette (Lötbrücke `ESP32_WS`, Firmware
`wheel-esp` ab 1.1.0), gehen **alle** LEDs über SimHub (Schaltlicht, Flaggen,
Tasten, Encoder, Joysticks, Beschriftung):

```
SimHub ──HID 0x68 (20 LEDs je Report)── Dongle ──ESP-NOW-Binärpaket (EspNowLedFrame, 81 LEDs je Paket)── Lenkrad-ESP
```

`src/SimHubLedForward.*`: sammelt das Bild (bis 128 LEDs), sendet nur bei Änderung (höchstens alle
10 ms) und wiederholt es alle 250 ms; schlägt das Senden fehl (Lenkrad aus), 100 ms Pause.
SimHub beendet (Flag 3 / 6 s nichts): 3× „aus“, das Lenkrad zeigt wieder seine eigene Anzeige.
LED-Nummern je Lenkrad: README von `general/firmware/wheel-esp`, SimHub-Gerät je Lenkrad siehe
oben.

`-DSIMHUB_LEDS_VIA_UDS=1` schaltet auf den alten Weg (unten) zurück, wenn der STM32 die Kette treibt.

## SimHub-LEDs per UDS an den STM32 (5.1.0–5.2.0, mit `SIMHUB_LEDS_VIA_UDS=1`)

Die Tasten- und Encoder-LEDs der Lenkräder lassen sich aus SimHub steuern (Devices → eigenes
Gerät). Am Lenkrad-Code (STM32/ESP) ändert sich nichts: der Dongle schreibt die Farben über
UDS in die vorhandenen LED-DIDs des STM32 (`SideLeds.cpp`), genau wie das UDS Tool.

```
SimHub ──HID-Report 0x68── Dongle ──UDS (Funk/CAN)── STM32: 2E 1110..111D (nur RAM)
```

**Ablauf** (`src/SimHubLeds.*`): Heartbeat `0x1144F5NN` → Lenkrad-STM32 Nr. NN bekannt.
Sobald SimHub Farben schickt: Extended Session, Seed/Key (Schlüssel wie
`WHEEL_UDS_SECURITY_SECRET`), dann nur die geänderten LEDs schreiben, die zuletzt geänderte zuerst.
Kommt eine Antwort nicht innerhalb von 150 ms (`SIMHUB_WRITE_TIMEOUT_MS`), wird nur diese LED
wiederholt; erst nach 3 Verlusten am Stück prüft der Dongle die Session (`22 F186`). Alle 2 s `22 F186` als
Lebenszeichen; ist die Session weg (STM32 neu gestartet), wird neu freigeschaltet und alles neu
geschrieben. Trennt SimHub (Flag 3 oder 6 s nichts), schreibt der Dongle `2E 111F 02`
(gespeicherte Farben) und geht in die Default-Session zurück. Eigene Antworten gehen nicht an den PC.

**UDS Tool hat Vorrang:** jede Diagnose-Botschaft `0x1144xxxx` vom PC pausiert die SimHub-LEDs für
10 s. Ungespeicherte Farbänderungen aus dem UDS Tool werden beim Trennen von SimHub verworfen
(vorher im UDS Tool speichern).

**LED-Nummern in SimHub** (Index = DID − 0x1110):

| Index | DID | AdvancedDisplayWheel, AdvancedDisplayWheelClutch | AdvancedGT3 (neues LED-Mapping) | BasicGT3 |
|---|---|---|---|---|
| 0 | 0x1110 | Encoder Daumen links | Encoder Daumen links | Encoder Daumen links |
| 1 | 0x1111 | Encoder Seite links | Encoder Seite links | – |
| 2 | 0x1112 | Encoder Daumen rechts | Encoder Daumen rechts | Encoder Daumen rechts |
| 3 | 0x1113 | Encoder Seite rechts | Encoder Seite rechts | – |
| 4–6 | 0x1114–0x1116 | Tasten links oben 0–2 | Tasten links 0–2 | Tasten links oben 0–2 |
| 7–8 | 0x1117–0x1118 | Tasten links unten 0–1 | Tasten links 3–4 | links unten 0 (8: –) |
| 9–11 | 0x1119–0x111B | Tasten rechts oben 0–2 | Tasten rechts 0–2 | Tasten rechts oben 0–2 |
| 12–13 | 0x111C–0x111D | Tasten rechts unten 0–1 | Tasten rechts 3–4 | rechts unten 0 (13: –) |

Fehlende LEDs (–) beantwortet der STM32 mit NRC 0x31, der Dongle lässt sie danach aus.
Die Encoder werden als Ganzes gefärbt. Die Pit-Limiter-Anzeige des STM32 überschreibt im Spiel
ihre Taste weiterhin. Schalt-/Flaggen-LEDs rechnet der STM32 selbst aus der Telemetrie – die
lassen sich so (noch) nicht aus SimHub steuern.

**Farbreihenfolge (UDS-Weg):** Der STM32 sendet GRB – richtig für die WS2812B der Encoder (Index
0–3). Die Tasten haben WS2811-Treiber mit RGB-Reihenfolge, dort tauscht der Dongle R und G
(Index 4–13, ab 5.3.0; 5.1.1–5.2.0 tauschten auch die Encoder). Änderbar per
`-DSIMHUB_GRB_MASK_V1/_V2/_V3=0x....` (Bit i = Index i).

**SimHub-Gerät anlegen** (einmalig, Devices → Utilities → Device definition authoring tools →
New):

| Einstellung | Wert |
|---|---|
| Hardware interface | SimHub Standard HID |
| VID / PID | 0x303A / 0x1001 (Espressif-Standard des Dongles; im Geräte-Manager prüfen) |
| HID Usage Page / Usage | 0xFF00 / 0x01 |
| LED-Report-ID / Report-Länge | 0x68 / 64 Byte |
| LEDs | 14 (Reihenfolge wie Tabelle oben) |

Danach „Export installable definition“ (.shdp) und unter Installed Devices installieren. Ein
Gerät für alle Lenkräder (gleiche PID); die Unterschiede liegen in den SimHub-Profilen.
Die Seriennummer des USB-Geräts ist die MAC des Dongles (eindeutig, wie von SimHub verlangt).

## Core 3.x

Seit 4.0.0 läuft der Dongle auf dem Arduino-Core 3.3.9 (PlatformIO-Plattform *pioarduino* 55.03.39,
ESP-IDF 5.5), weil der USB-Stack (TinyUSB, CDC + Joystick) im Core 2.0.14 bei Dauerverkehr hing.
Änderungen dafür: ESP-NOW-Callbacks mit `esp_now_recv_info_t`/`esp_now_send_info_t` (heute in
`EspNowCanBus`), LED ohne FastLED (kleine APA102-Ausgabe in `main.cpp`),
`build_unflags = -DARDUINO_USB_MODE=1` (das Board würde sonst USB-Serial/JTAG statt TinyUSB nehmen).

## Flashen

`pio run -e lilygo-t-dongle-s3 -t upload` (USB). Beim ersten Bauen lädt PlatformIO die Plattform und
den Core (einige 100 MB). Klappt der Upload nicht, BOOT-Taste beim Einstecken halten.

## Dateien

| Datei | Inhalt |
|---|---|
| `src/main.cpp` | alles oben |
| `src/UsbIdentity.hpp` | feste USB-Identität, SimHub-Usage je Lenkrad |
| `src/GamepadHid.*` | USB-Joystick (60 Tasten + 1 Achse), Report-ID 1 |
| `src/SimHubLedHid.*` | HID-Kanal für SimHub (Report 0x68, Usage Page 0xFF00) |
| `src/SimHubLedForward.*` | SimHub-Bild → ESP-NOW-Binärpaket an den Lenkrad-ESP (Standard, portabel, Host-Test) |
| `src/SimHubLeds.*` | SimHub-Farben → UDS an den Lenkrad-STM32 (`SIMHUB_LEDS_VIA_UDS=1`) |
| `src/LegacyTelemetry.hpp` | alte Telemetrie-Struktur |
| `tests/host/` | Host-Tests (`./build.sh && ./build/test_dongle && ./build/test_simhub && ./build/test_ledforward`): SLCAN-Zeilen, alte Telemetrie; SimHub-LEDs gegen einen echten UDS-Server der ESP32_Library |


## Versionen

- 5.5.0: Weniger Funkverkehr im Spielbetrieb: Telemetrie 0x201..0x208 nur bei Änderung, sonst alle
  250 ms (`Common/RwRadioThrottle.h`); alter `telemetryData_t`-Broadcast höchstens alle 50 ms (vorher
  10 ms); SimHub-LEDs höchstens alle 16 ms (~60 fps, vorher 10 ms). Lenkrad-CAN unverändert.
- 5.4.2: Lenkradwechsel ohne Taste – ist das gelernte Lenkrad 3 s still und sendet ein anderes, wird
  das neue gelernt (ESP32_Library `setRelearnTimeout`).
- 5.4.1: Joystick und COM-Port immer gleich (feste VID/PID/Name); je Lenkrad nur die HID-Usage des
  SimHub-LED-Kanals (0x11/0x12/0x13).
- 5.4.0: eigenes USB-Gerät (PID/Name, eigener COM-Port) je gelerntem Lenkrad; Neustart, wenn ein
  Lenkrad mit anderer Variante gelernt wird; Taste löscht Lenkrad und Zuordnung (Neustart).
- 5.3.0: SimHub-LEDs standardmäßig an den Lenkrad-ESP (ganzes Bild, alle LEDs, ESP32_Library 2.1.0
  `sendPacket`); UDS-Weg mit `SIMHUB_LEDS_VIA_UDS=1`, dort R/G-Tausch nur noch bei den Tasten.
- 5.2.0: SimHub-LEDs robuster bei Funkverlust: Antwort-Timeout 150 ms (vorher 600 ms), bei einem
  verlorenen Paket nur diese LED wiederholen statt neu freizuschalten (erst nach 3 Verlusten am
  Stueck Session pruefen), zuletzt geaenderte LED zuerst, verspaetete Antworten werden nicht falsch
  zugeordnet. Host-Test mit 10 % Verlust je Richtung und 4-Hz-Blinken: 35/40 statt 22/40
  Zustaende rechtzeitig. Standard jetzt `DONGLE_LEARN_WHEEL=1` (Lenkrad-MAC lernen, Unicast).
- 5.1.1: SimHub-LEDs: R und G bei allen LEDs tauschen (alle GRB).
- 5.1.0: SimHub-LEDs (HID-Kanal 0x68, Farben per UDS an die LED-DIDs des STM32), Joystick mit
  Report-ID 1. Lenkrad-Code unverändert.
- 5.0.0: Funk über `EspNowCanBus` (ESP32_Library 2.0.0) statt `Common/RwEspNow.h`, Standard Broadcast,
  Lenkrad lernen nur noch mit `-DDONGLE_LEARN_WHEEL=1`.
- 4.1.0: Senden wartet auf die ESP-NOW-Sende-Quittung (ein Paket unterwegs).
- 4.0.0: Arduino-Core 3.3.9.
