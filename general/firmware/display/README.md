# ADW_Display – Dashboard des AdvancedDisplayWheel

ESP32-P4 mit 4,3"-MIPI-DSI-Display (ST7701, 480×800, per PPA auf **800×480 quer** gedreht) und GT911-Touch.
Nachfolger des Arduino-Sketches `AdvancedDisplayWheel/ESP32/Display/lvgl_v9_sw_rotation` (SquareLine-GUI).

Das Display hängt am Lenkrad-CAN (500 kbit/s). Der Lenkrad-ESP schickt alle 50 ms den kompletten
Telemetrie-Satz 0x201..0x209, der STM32 die Multiswitch-Stellung in 0x200 (Schema: `../../common/include/RaceWheelCan.h`).
Ab 1.1.0 ist das Display ein UDS-Teilnehmer (Typ `0x08`, `0x11440801`) und lässt sich wie Lenkrad-ESP
und STM32 über Dongle → Funk → Lenkrad-ESP → CAN mit dem UDS Tool flashen.

## Bauen / Flashen

Benötigt `ESP32_Library` als Submodul unter `general/libs/ESP32_Library` (`git submodule update --init`).

### Einmalig per USB (neue Partitionstabelle `uds_single_16MB.csv`)

```
cd ../../libs/ESP32_Library/UdsBootloader
pio run -e racewheel_display -t upload       # UDS-Bootloader nach factory (0x10000)   (_r3 für P4 ab rev. 3.0)
cd -
pio run -e adw_display -t upload             # diese App nach ota_0 (0x200000)          (_r3 für P4 ab rev. 3.0)
pio device monitor
```

Der Bootloader muss zur Chip-Revision passen wie die App. Beim ersten Mal mit „Erase Flash“ arbeiten,
falls vorher der alte Sketch mit anderer Partitionstabelle drauf war (`pio run -t erase`).

### Danach über CAN (UDS Tool ab 3.5.0)

1. Dongle per SLCAN verbinden, Scan `0x11440500` … `0x114408FF` → Gerät `RACEWHEEL_DISPLAY` (`0x11440801`).
2. Flashen: `.pio/build/adw_display/firmware.bin` (Adresse 0 = Update-Partition, Ziel/Größe aus DID 0x0019/0x001A).
3. Ablauf wie beim Lenkrad-ESP: `10 02` → Neustart in den UDS-Bootloader (Display wird dunkel) → `27` → `34/36/37`
   → `11 01` → neue App. Sie bestätigt sich nach 10 s (`CEspBoot::ConfirmApp`); stürzt sie vorher ab, startet
   wieder der UDS-Bootloader und das Display bleibt per UDS erreichbar.

Der Lenkrad-ESP leitet `0x1144xxxx` in beide Richtungen weiter (Funk ⇄ CAN), dort ist nichts zu ändern.

Eigene DIDs: `0x1000` telemetry_ok, `0x1001` active_page, `0x1002` can_frames, `0x1003` can_state.

Plattform wie Lenkrad-ESP und Dongle: pioarduino 55.03.39 (Arduino-Core 3.3.9, ESP-IDF 5.5), LVGL 9.2.2.
Welche Chip-Revision verbaut ist, steht im Boot-Log (`chip revision: v1.0` → `adw_display`).
Mit der falschen env startet der P4 nicht (Bootloader meldet die Revision).

Schalter in `platformio.ini` (`build_flags`):

| Flag | Standard | Bedeutung |
|---|---|---|
| `ADW_CAN_TX_GPIO` / `ADW_CAN_RX_GPIO` | 33 / 31 | CAN-Pins (wie im alten Sketch) |
| `ADW_FW_MAJOR/MINOR/BUGFIX` | 1.12.0 | Version für UDS-DID 0x0002 (mit `ADW_FW_VERSION` fürs Startbild gleich halten) |
| `ADW_BRIGHTNESS` | 100 | Hintergrundbeleuchtung in % |

## Aufbau

```
src/
  main.cpp            Tasks: CAN (Core 0), GUI alle 25 ms (Core 1)
  Diagnostics.*       TWAI (CCanTwai), UDS-Teilnehmer Typ 0x08 (CEspDiagNode), App-Bestätigung
  Telemetry.*         CAN-Frames -> dash_data_t (Spinlock zwischen den Tasks)
  hal/                Display/Touch/LVGL-Port, unverändert aus dem Waveshare-Beispiel übernommen
    display_hw.c      LDO, DSI, ST7701, GT911, Hintergrundbeleuchtung (vorher lvgl_sw_rotation.c)
    lvgl_port_v9.*    LVGL-Task, PPA-Drehung, Touch-Eingabe
    pins_config.h     Drehung 90°, Anti-Tearing-Modus
  ui/                 reine LVGL-GUI (läuft auch im Simulator)
    ui.c              Ablauf: Logo -> Systemcheck -> Warten auf Daten -> Live
    ui_boot.c         Startanimation (Logo zoomt/blendet ein, Linie, Schriftzug)
    ui_orig.c         Seiten 0/1: die zwei Original-Dashboards (Daten setzen)
    orig/             SquareLine-Dateien der Originale, unverändert bis auf das Elternobjekt
    ui_race.c         Seite 2 RACE (+ ui_common.c: Gang-Kachel, Flaggenrahmen)
    ui_page_a.c       Seite 3 A Rundinstrument
    ui_page_f1.c      Seite 4 F1 2026 (ersetzt B Formel-Lenkrad; Active Aero/Overtake bzw. DRS)
    ui_sectorbar.c    Sektorleiste S1..S3 (Seiten 1 und 4), Logik in sector_delta.c
    ui_page_f.c       Seite 5 F Nachtrennen / Neon
    ui_page_h.c       Seite 6 H Langstrecke / Strategie (rechnet Rundenliste, Verbrauch, Stint mit)
    ui_page_l.c       Seite 7 L Delta-Ampel
    ui_page_trace.c   Seite 8 Pedal-Spur (ab 1.8.0), Logik in pedal_trace.c
    ui_minitrace.c    kleiner 5-s-Pedal-Verlauf für Gang- und Reifen-Kachel der RACE-Seite, Seitenpunkte (ab 1.11.0)
    ui_page_settings.c Multiswitch-Stellung 7 mit den Reitern SETTINGS, INFO (ui_page_info.c), TEST (ui_page_test.c)
    ui_overlays.c     Popup bei Änderung, Boxengasse, "Waiting for data"
    ui_widgets.c      Helfer (Kacheln, Text nur bei Änderung setzen, Blenden, Balken)
    fonts/, img/      erzeugt, siehe unten
include/lv_conf.h     LVGL-Konfiguration (aus dem alten Sketch, CLIB-malloc, Montserrat für die Originale)
sim/                  PC-Simulator, rendert Screenshots aller Seiten und Zustände
tools/                Schriften (Google Fonts, OFL) + Generator, Logo-PNG
```

## Die GUI

**Start:** JL-Logo zoomt (80 → 100 %) und blendet ein, Lichtschein dahinter, Linie läuft auf, Schriftzug gleitet
hoch + FW-Version, dann blendet alles nach Schwarz aus (≈ 2 s). Für flüssige Bewegung zeichnet LVGL beim Start bis
zu 60 statt 30 Bilder/s, der Lichtschein ist ein fertiges Verlaufsbild (`tools/gen_glow.py` → `img/glow_boot.c`)
statt eines teuren LVGL-Schattens, und die Animation beginnt erst nach dem ersten Bild. Bildrate prüfen:
`-D ADW_SHOW_FPS=1` in `build_flags` blendet FPS/CPU unten rechts ein. Danach erscheint das
Dashboard, die aktive Seite blendet ein und läuft einmal mit Drehzahl 0 → 96 % → 0 und Gang N → 7
durch („Zündung an“, auf jeder Seite in ihrer Art). Kommt keine Telemetrie, erscheint **WAITING FOR DATA** mit drei Zeilen:

| Zeile | grün, wenn |
|---|---|
| WHEEL CAN | in den letzten 500 ms CAN-Frames kamen |
| DONGLE LINK | 0x201 Byte 0 Bit 1 (Funk zum Dongle) |
| SIMHUB TELEMETRY | 0x201 Byte 0 Bit 0 (Telemetrie frisch) |

Ab Lenkrad-ESP 1.1.7 sind die Bits getrennt: DONGLE LINK wird grün, sobald der Dongle läuft (Lebenszeichen 0x222),
SIMHUB TELEMETRY erst, wenn SimHub Daten schickt. Fällt die Telemetrie später weg, kommt die Karte nach 1,5 s wieder.

### Seiten

Umschalten mit dem linken Encoder in der Multiswitch-Stellung PAGE (0x205 Byte 6). Die gewählte Seite liegt im NVS
(`display/page`, im Lenkrad-ESP zusätzlich `wheel/page`) und gilt auch nach einem Neustart. Der erste Encoder-Wert nach
dem Start überschreibt sie nicht, erst eine Drehung. Der Lenkrad-ESP erlaubt dafür `WHEEL_PAGE_COUNT` Seiten
(AdvancedDisplayWheel 8, sonst 2; `general/firmware/wheel-esp/src/Config.hpp`).
Die Firmware versteht außerdem **0x211** (Byte 0 = Seite, 0xFF = am Lenkrad wählen; zuletzt geänderte Quelle gewinnt).
Derzeit sendet ihn niemand – die Auswahl erfolgt nur am Lenkrad.

| PAGE | Seite | Inhalt |
|---|---|---|
| 0 | Original MainScreen | SquareLine-Layout unverändert, eigenes Settings-Popup und Pit-Anzeige; Reifen-Kachel antippen = Druck/Temperatur/Verschleiß |
| 1 | Original SecondScreen | SquareLine-Layout, eigenes Popup, Flaggen-Feld oben; ab 1.4.0 Sektorleiste S1–S3 unter dem Logo (siehe unten) |
| 2 | RACE | Modern GT3: oben Info-Leiste (ab 1.10.0, siehe unten; ersetzt den 20-teiligen Drehzahlbalken), Delta mit ±2-s-Balken und vorhergesagter Runde und darunter drei Sektor-Strichen (ab 1.4.1), Gang-Kachel mit Gas/Bremse (antippen = Pedal-Verlauf, ab 1.11.0), TC/ABS/MAP/BB-Kacheln (MAP links, BB rechts wie die Encoder; aktuelle Multiswitch-Stellung umrandet), Reifen mit je drei Temperatur-Streifen innen/Mitte/außen, daneben Temperatur und Druck (ab 1.4.1, 0x20B/0x20D; antippen = Bremstemperatur, nochmal = Pedal-Verlauf ab 1.11.0), Lufttemperatur in der Reifen-Kopfzeile, Sprit-Kachel mit Litern und Runden gleich groß (ab 1.10.0) |
| 3 | A Rundinstrument | Drehzahlbogen 0..9 mit roter Zone, Gang + Tempo im Bogen, Werte als reiner Text, Akzent Orange |
| 4 | F1 2026 | ersetzt B Formel-Lenkrad (ab 1.4.0): ERS-Säule mit Deploy-Modus, Gang, Active Aero + Overtake bzw. DRS + BBAL, Sektorleiste (siehe unten) |
| 5 | F Nachtrennen / Neon | Dunkelblau, Leuchtring um den Gang, Drehzahl als Leuchtsäulen am Rand |
| 6 | H Langstrecke / Strategie | Delta-Verlauf (30 s), Rundenliste, Verbrauch/Runde, „BOX IN“, Reifen nach Bremstemperatur, Stint-Zeit |
| 7 | L Delta-Ampel | Zwei Drittel des Bildschirms grün/rot nach dem Delta, Delta riesig |
| 8 | Pedal-Spur (ab 1.8.0) | Gas/Bremse der letzten 10 s, beide Pedale gleichzeitig gelb hinterlegt, Spitze der letzten Bremszone, Gang/Tempo, aktuelle Pedalwerte; unten die letzte Bremszone: Spitze, Zeit bis zur Spitze, Lösedauer, Überlappung |

Seite H rechnet selbst mit (läuft immer, auch wenn eine andere Seite zu sehen ist): Rundenliste aus der
letzten Rundenzeit bei jedem Rundenwechsel, Verbrauch = Liter am Rundenanfang minus Liter am Rundenende
(Mittel der letzten 3 Runden, Nachtanken wird übersprungen), Stint = Zeit seit Verlassen der Boxengasse,
BOX IN = volle Runden, die der Sprit noch reicht.

**Auf den Seiten 2–7:** Flaggen als farbiger Bildschirmrand (Blau blinkt, Zielflagge wechselt schwarz/weiß).
Ändern sich TC, ABS, BB, MAP oder Bitepoint, springt für 1,5 s eine große Karte auf. In der Boxengasse ersetzt
eine pinke Karte die Mitte: Geschwindigkeit groß, „LIMITER ON“ oder blinkend „LIMITER OFF“. Schaltblitz ab
97 % Drehzahl in der Art der jeweiligen Seite (RACE: Einstellung SHIFT CUE, ab 1.12.0). Die Original-Seiten 0/1 behalten ihre eigenen Anzeigen.

### F1 2026 (ab 1.4.0, Seite 4)

Für F1 25 (2026 Season Pack, im Spiel UDP-Format **2026**). Daten aus **0x20A** (SimHub-Skript `CAN_0x20A.js`,
10 Hz; Byte 0 Flags DRS/Aero/Overtake/Regeln 2026, [1] ERS % ×2, [2] Deploy-Modus, [3] abgegeben %, [4] geerntet %
vom Limit, [5..6] Meter bis Aero bzw. DRS, [7] Meter bis Overtake ÷ 10). Die Seite schaltet selbst um:

| Auto | rechts oben | rechts unten |
|---|---|---|
| Regeln 2026 (Bit 6) | ACTIVE AERO: grün STRAIGHT, gelb BEREIT, „IN 340 M“, grau CORNER; darunter Zonen voll/teilweise | Overtake-Knopf: voll AKTIV, pulsierend BEREIT, „IN 120 M“ |
| bis 2025 / andere Spiele | DRS: grün OFFEN, gelb BEREIT, „IN 82 M“, grau AUS | BBAL |

Links ERS-Säule (Farbe = Deploy-Modus: grau aus, gelb Medium, orange Hotlap, rot Boost) mit Abgabe und Ernte
dieser Runde. Unten die Sektorleiste wie auf Seite 1 plus Delta; ohne Sektordaten LAST/BEST. Kommt kein 0x20A
(anderes Spiel), sind ERS und DRS grau, alles andere läuft normal. Die ERS-Kapazität steht nicht in der Telemetrie,
das Skript rechnet mit 4 MJ (`ERS_MAX_J`). Die Namen der SimHub-Rohdaten im Skript sind ungeprüft.

### RACE ohne Schaltlicht, mit Info-Leiste (ab 1.10.0, Seite 2)

Das AdvancedDisplayWheel hat direkt über dem Display echte Shift-LEDs. Die RACE-Seite zeigt deshalb kein eigenes
Schaltlicht mehr: kein Drehzahlbalken. Die Drehzahl steht weiter als Zahl in der Gang-Kachel. Am Schaltpunkt (97 %) zeigt
die Gang-Kachel je nach Einstellung **SHIFT CUE** (ab 1.12.0; 1.10.0 und 1.11.0 hatten gar nichts) einen blauen Rahmen (FRAME,
Standard), zusätzlich blinkend wie bis 1.9 (FRAME + FLASH) oder nichts (OFF), in beiden Ansichten der Kachel.
An der Stelle des Balkens steht eine Info-Leiste:

| Feld | Inhalt |
|---|---|
| links | POS, LAP (vorher unten links) |
| Mitte | AHEAD / BEHIND: Abstand zum Auto vor/hinter mir in s (grün bzw. orange unter 1,0 s, ab 100 s „99+“); bei ungültiger Runde (0x20C) rot „LAP INVALID“ |
| rechts | TIME: Restzeit der Session (ab 1 h als „1:23h“, orange unter 5 min), bei Rennen nach Runden stattdessen LAPS; daneben TRACK (Streckentemperatur) |

Abstände und Restzeit kommen aus **0x20E** (SimHub-Skript `CAN_0x20E.js`, 5 Hz; [0..1] Abstand vorne, [2..3] hinten,
je 1/100 s, [4..5] Restzeit s, [6] Restrunden; 0xFFFF/0xFF = unbekannt). Ohne 0x20E (Skript nicht eingerichtet) steht dort „-“.
Für Live-Abstände in SimHub die Gap-Berechnung auf „Microsectors“ stellen. Die Namen der SimHub-Eigenschaften im Skript sind ungeprüft.

In der Delta-Kachel steht links die **vorhergesagte Runde** = beste Runde (0x208) + Live-Delta (0x207), grün wenn
schneller als die Bestzeit. Sie fehlt ohne Bestzeit, in der Boxengasse und ab ±10 s Delta.
Die Sprit-Kachel zeigt Liter und Restrunden gleich groß (orange unter 2 Runden), die Reifen-Streifen sind höher.

**Pedal-Verlauf der letzten 5 s** (ab 1.11.0) an zwei Stellen, man wählt per Antippen, wo man ihn haben will:

| Kachel | Antippen schaltet | Punkte |
|---|---|---|
| Gang | großer Gang ↔ Verlauf (Gang dann klein oben rechts, Drehzahl oben links) | 2, unten rechts |
| Reifen | Reifen → Bremstemperatur → Verlauf (Lufttemperatur dann ausgeblendet) | 3, in der Kopfzeile |

Der Verlauf zeigt Gas grün und Bremse rot, rechts ist jetzt, ein weißer Punkt markiert die Bremsspitze. Darunter stehen
die aktuellen Werte THR/BRK und PEAK. Die Daten sind dieselben wie auf Seite 8 (`pedal_trace.c`, 0x205 mit 20 Hz,
läuft immer mit), davon die neuesten 100 Werte. Die gewählten Ansichten sind Einstellungen (`race_gear_view`,
`race_tyre_view` in `dash_settings_t`, früher `reserved`) und bleiben nach einem Neustart erhalten; per UDS:
DID `0x202A` race_gear_view (0 Gang, 1 Pedale), `0x202B` race_tyre_view (0 Reifen, 1 Bremse, 2 Pedale).

### Sektor-Delta (ab 1.4.0, Seiten 1 und 4)

Drei Felder S1–S3 quer unter dem Logo zeigen, wie viel jeder Sektor schneller oder langsamer war als derselbe
Sektor der Bezugsrunde. Das Display rechnet selbst (`src/ui/sector_delta.c`, Host-Test `tests/host/test_sectors.cpp`):
Sektor-Delta = Live-Delta (0x207) am Sektorende minus am Sektoranfang. Dazu braucht es nur den aktuellen Sektor
aus **0x20C** (SimHub-Skript `CAN_0x20C.js`: [0] Sektor 1..n, [1] Anzahl, [2] Bit 0 = Runde ungültig).
Bezugsrunde ist die, auf die sich das Delta in `CAN_0x207.js` bezieht: die Bestzeit der aktuellen Session
(`PersistantTrackerPlugin.SessionBestLiveDeltaSeconds`; für die Bestzeit über alle Sessions dort
`AllTimeBestLiveDeltaSeconds` eintragen).

| Feld | Bedeutung |
|---|---|
| lila | neue Sektor-Bestzeit (schneller als die Bezugsrunde und als jeder Sektor seit dem Start) |
| grün / gelb | schneller / langsamer als derselbe Sektor der Bezugsrunde |
| schwarz mit Rahmen | Sektor läuft gerade (live) |
| gedimmt | Ergebnis der vorigen Runde, bis der Sektor neu gefahren ist |
| grau | Runde ungültig oder Sektor nicht von Anfang an gesehen |

An der Ziellinie zählt der Delta-Wert vor dem Zurücksetzen. Ist eine gültige Runde schneller als die Bezugsrunde,
werden die gemerkten Sektor-Bestwerte auf die neue Bezugsrunde umgerechnet. Ohne 0x20C, in der Boxengasse oder
bei mehr als 3 Sektoren bleibt die Leiste aus. Die Bestwerte gelten seit dem Einschalten des Displays.

### Start ohne weißen Blitz (ab 1.5.2)

Der Blitz kam vom Standard-Bildschirm des hellen LVGL-Themes: Der LVGL-Task zeichnet ihn weiß, bevor `ui_init()` den
Startbildschirm lädt, und das Startbild war beim Einschalten der Beleuchtung noch nicht fertig gezeichnet. Seit 1.5.2 ist
der Standard-Bildschirm schwarz (`lvgl_port_v9.c`) und `lv_refr_now()` zeichnet das Startbild, bevor die Beleuchtung
angeht.


Der ST7701 zeigt weiß, solange er nicht initialisiert ist. Die Hintergrundbeleuchtung (GPIO23) wird deshalb ganz am
Anfang von `setup()` auf low gezogen (`display_backlight_off()`) und erst nach dem ersten Bild eingeschaltet. Der
UDS-Bootloader (ESP32_Library 2.4.1, Bootloader 1.4.1, `UDS_BOOT_HOLD_GPIO=23`) hält sie ebenfalls aus – für ihn ist einmal ein
Flashen per USB nötig. Die wenigen Millisekunden vom Einschalten bis zum ersten eigenen Code (ROM, 2nd-Stage-
Bootloader) lassen sich nur mit einem Pull-down am Backlight-Eingang ganz vermeiden.

### Multiswitch der Display-Räder (ab 1.7.0)

Ab Lenkrad-ESP 1.6.0 / STM32 AdvancedDisplayWheel 1.2.0 / AdvancedDisplayWheelClutch 1.4.0 entfällt FUN3|FUN4, alles
rückt eins vor: 0 TC|ABS, 1 MAP|BBAL, 2 RLGC|DASH, 3 WIPER|LIGHT, 4 FUN1|FUN2, **5 PAGE** (Seite/Bitepoint),
**6 CLUTCH SETUP**, **7 SETTINGS**. BasicGT3/AdvancedGT3 behalten die alte Belegung (`WheelMsRole` im Lenkrad-ESP).
Unten auf den beiden Setup-Seiten steht die Multiswitch-Stellung als Pille wie auf der RACE-Seite (ab 1.7.1).
Das AdvancedDisplayWheel ohne analoge Wippen sendet die Encoder-Taster in `0x200` Byte 7 erst ab STM32 1.2.2 (vorher 7 Byte,
alle 150 ms) – erst damit lassen sich Felder und Reiter auf der Einstellungs-Seite wechseln.

### Einstellungen und Meldungen (Multiswitch-Stellung 7, ab 1.7.0)

Meldungen erscheinen als Banner oben (800 × 80, gleitet ein, Akzentfarbe je Art, `src/ui/ui_notify.c`, Logik
`src/ui/notify.c`, Host-Test `tests/host/test_notify.cpp`), nur auf den Dashboard-Seiten, nacheinander:

| Meldung | Auslöser | einstellbar |
|---|---|---|
| LAP n / NEW BEST LAP | letzte Runde (0x208) ändert sich, 600 ms später ausgewertet; Abstand zur Bestzeit grün/rot, neue Bestzeit lila | aus / nur Bestzeit / jede Runde |
| LOW FUEL / FUEL CRITICAL | Sprit-Runden (0x206) ≤ Schwelle, nochmal bei 1 Runde; nach dem Tanken wieder scharf | aus, 1–5 Runden |
| LAP INVALID | 0x20C Bit 0 steigt | ein/aus |
| POSITION GAINED / LOST | Position (0x202) geändert und 1,5 s stabil | ein/aus |
| TYRES HOT / BRAKES HOT | heißester Reifen (0x20B/0x20D) bzw. Bremse (0x204) über der Grenze, wieder scharf 5 °C / 50 °C darunter | aus, 90–130 °C / 400–1000 °C |
| Flaggen | Bit in 0x201 Byte 6 steigt (Ziel, schwarz, gelb, blau, weiß, grün) | ein/aus |
| RADIO LINK / TELEMETRY LOST | Funk bzw. SimHub weg, nachdem sie 5 s da waren | ein/aus |

Außerdem: Banner-Zeit 2–6 s, Display-Helligkeit 10–100 %, SHIFT CUE (Schaltpunkt auf der RACE-Gang-Kachel: OFF / FRAME /
FRAME + FLASH, ab 1.12.0; dafür sind die Zeilen rechts etwas flacher, 6 statt 5 Felder). Bedienung wie auf der Kupplungs-Seite mit dem linken großen Encoder
(kurz drücken = nächstes Feld, drehen = ändern, rechts = ein); beim Ändern erscheint ein Beispiel-Banner. Gespeichert
im NVS (`display/settings`, 1,5 s nach der letzten Änderung), die Helligkeit gilt sofort.

**Per UDS (ab 1.9.0, Desktop-App):** dieselben Werte als DIDs 0x2020–0x202C (`src/DisplaySettings.cpp`,
docs/settings-dids.md), schreiben nach SecurityAccess. Ein Schreibzugriff wirkt wie eine Änderung auf der Seite
(`ui_settings_update`): Helligkeit sofort, NVS 1,5 s später. Ungültige Werte (außerhalb der Bereiche und Schritte der
Seite) lehnt das Display mit NRC 0x31 ab.

**Reiter (ab 1.8.0):** Den linken Encoder 1 s gedrückt halten schaltet SETTINGS → INFO → TEST weiter; beim Drehen auf
Stellung 7 beginnt es immer mit SETTINGS.

| Reiter | Inhalt | Daten |
|---|---|---|
| INFO | je eine Karte für Lenkrad-ESP32, STM32 und Display (Version, Zustand, Dongle-Link, CAN, Laufzeit, Wippen, freier Speicher), darunter Funk (fehlgeschlagene Sendungen, Frames/s), SimHub, CAN-Frames/s | `0x232` vom Lenkrad-ESP (ab 1.6.2), Heartbeat `0x1144F501` des STM32, eigene Werte |
| TEST | jede Taste, Joysticks, Schaltwippen, AUX, alle Encoder (Schritte seit Öffnen des Reiters) und Encoder-Taster, Kupplungswippen; die letzten Ereignisse unten links. Schematische Anordnung nach Funktion | `0x19D` vom STM32 (ab AdvancedDisplayWheel 1.2.2 / Clutch 1.4.2), `0x200`, `0x199` |

### Kupplungs-Seite (Multiswitch-Stellung 6, ab 1.6.1; ab 1.7.0 Stellung 6)

Keine Dashboard-Seite: Sie erscheint, solange der Multiswitch auf CLUTCH SETUP steht (1.6.x: Stellung 7);
zurückdrehen zeigt wieder die gewählte Seite. In 1.6.0 war sie Seite 8.
Für das AdvancedDisplayWheelClutch (analoge Kupplungs-/Schaltwippen, STM32-Firmware ab 1.3.0, Lenkrad-ESP ab 1.5.0):
links beide Hebel live (Prozent, Rohwert, gespeicherte Endpunkte), rechts Bitepoint mit kombinierter Kupplungsachse,
Totzone und Bedienhinweise (`src/ui/ui_page_clutch.c`, Logik `src/ui/clutch_setup.c`, Host-Test `tests/host/test_clutch.cpp`).

| Bedienung | Wirkung |
|---|---|
| linken Encoder 1 s gedrückt halten | Assistent starten / abbrechen |
| Assistent | 1. beide Hebel loslassen → 2. linken voll ziehen → 3. rechten voll ziehen; jeder Schritt übernimmt den Wert, sobald der Hebel 1 s ruhig ist (kurzer Druck = sofort) |
| linken Encoder kurz drücken | nächstes Feld: Bitepoint, links/rechts losgelassen/gezogen, Totzone |
| linken Encoder drehen | gewähltes Feld ändern (Endpunkte ±4 Rohwert-Schritte, Totzone 0–20 %, Bitepoint 0–100 %) |

Gespeichert wird automatisch: die Endpunkte und die Totzone im STM32 (CNVStore, 1 s nach der letzten Änderung), der
Bitepoint im Lenkrad-ESP (NVS, 1,5 s danach). Der Chip oben rechts zeigt AUTO LEARNING (noch nicht kalibriert, alte
Selbstkalibrierung aktiv), SAVING, CALIBRATED/SAVED. Ohne 0x199 (Lenkrad ohne analoge Hebel) zeigt die Seite einen Hinweis.

CAN (nur Lenkrad-CAN, `RaceWheelCan.h`): Solange die Seite sichtbar ist (Multiswitch 0x200 Byte 5 = 6), schickt das Display alle 300 ms
`0x19B` SESSION; der STM32 antwortet dann alle 50 ms mit `0x19A` (Rohwerte, %, Flags, Totzone) und `0x19C`
(Endpunkte). Befehle: `0x19B` SET_ENDPOINT / SET_DEADZONE / RESET_AUTO an den STM32, SET_BITE an den Lenkrad-ESP.
Eingaben kommen aus `0x200` (ab 1.7.1 Byte 4 linker Encoder, Byte 7 Bit 2 sein Taster; vorher rechter Seiten-Encoder
und rechter Taster). Auf den Setup-Seiten leuchtet nur der Ring des linken Encoders.

### Update-Seite (ab 1.5.0)

Während der Web-Flasher einen Lenkrad-Teilnehmer aktualisiert, meldet der Lenkrad-ESP den Stand auf dem CAN
(`0x230`: Ziel, Phase, Prozent, Fehler, KB/s, Restzeit; `0x231`: alte/neue Version, `RaceWheelCan.h`). Das
Display zeigt dann statt der Seiten eine eigene Seite (`src/ui/ui_fwupdate.c`): links ESP32, STM32 und Display
mit Version und Ergebnis dieser Sitzung, rechts ein Fortschrittsring in der Farbe des Ziels mit KB/s und
Restzeit, unten die Phasen. Ohne `0x230` geht die Seite nach 3 s wieder zu; startet der Lenkrad-ESP in seinen
eigenen Bootloader (er sendet dann nichts, auch kein 0x201), bleibt sie stehen, solange er still ist (höchstens
15 min; bis 1.6.1 fest 180 s – zu kurz für ein Funk-Update von gut 1 MB), mit dem Hinweis auf die LEDs. Meldet
sich der ESP ohne Ergebnis zurück, geht sie nach 10 s zu. Wird das
Display selbst aktualisiert, ist es im Bootloader dunkel – der Fortschritt steht dann auf den LEDs.

Korrigiert gegenüber dem alten Sketch: „Last Lap“ zeigte die schnellste Runde, Zeiten ohne führende Nullen
(`1:5.34`), Map-Popup zeigte `Map - 256`.

## Simulator (GUI ohne Hardware ändern)

```
cmake -S sim -B sim/build          # lädt LVGL 9.2.2 (oder -DLVGL_DIR=/pfad/zu/lvgl)
cmake --build sim/build -j
cd sim && ./build/adw_sim          # schreibt sim/out/*.bmp
```

Die Szenen (Start, Warten, Schaltblitz, Popup, Boxengasse, Flaggen, Focus, Update) stehen in `sim/sim_main.c`.

## Schriften / Logo neu erzeugen

```
npm i -g lv_font_conv@1.5.2
./tools/gen_fonts.sh                                   # src/ui/fonts/*.c (Orbitron: statische Instanzen
                                                       # aus der variablen Schrift, fontTools varLib.instancer)
python3 <lvgl>/scripts/LVGLImage.py --ofmt C --cf A8 -o src/ui/img tools/logo_jl.png
```

Danach in `src/ui/img/logo_jl.c` die Include-Zeile auf `#include "lvgl.h"` lassen (Zeile `#if 1`).
Das Logo ist ein A8-Bild (nur Deckkraft) – die Farbe kommt aus dem Stil (`image_recolor`).

## Offen

- Auf Hardware testen (Builds von App und P4-Bootloader in der Cloud mit pioarduino 55.03.39 erfolgreich,
  Display nicht gesehen, Flashen über CAN nicht getestet).
- Touch-Ausrichtung nach dem Wechsel auf IDF 5.5 prüfen (Antippen der Reifen-Kachel).
- Bildrate prüfen: Anti-Tearing-Modus 1 zeichnet jedes Bild komplett neu (`pins_config.h`).
