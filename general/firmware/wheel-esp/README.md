# wheel-esp (früher ESP32_UniversalWheelInterface) – Lenkrad-ESP für alle Lenkräder

Eine Firmware für den ESP32-S3 aller Lenkräder; das Lenkrad wählt das env in `platformio.ini`
(`basicgt3`, `advancedgt3`, `advanceddisplay`). Bibliothek: `general/libs/ESP32_Library` (Submodul) (ab 2.1.0).

```
PC ──USB── Dongle ──ESP-NOW── Lenkrad-ESP ──CAN── STM32
                                   └── WS28-LED-Kette (GPIO48 = ESP32_WS28)
```

## LEDs über SimHub (ab 1.1.0)

Die WS28-Kette kann wahlweise der STM32 oder der ESP32 ansteuern (Lötbrücke am Pad `ESP32_WS` bzw.
STM32-Pad zum Netz `DIGITAL_LEDS`). Steuert der ESP32 (Standard `WHEEL_LEDS_ON_ESP=1`), kommen alle
Farben von SimHub:

```
SimHub ──HID 0x68── Dongle 5.3.0 ──ESP-NOW-Binärpaket (EspNowLedFrame)── TASK_Leds → WheelLeds → CWS2812Strip (RMT)
```

- SimHub-LED-Nummer = Position in der Kette (1 = erste LED nach dem Pad, Tabelle unten).
- Ohne SimHub (kein Bild seit 2 s oder SimHub beendet): alle LEDs, die SimHub steuert (Tasten,
  Joysticks, Beschriftung, Schalt-/Flaggen-LEDs), aus. Andere Grundfarbe: `WHEEL_LEDS_IDLE_COLOR`.
- Encoder mit festen Farben wie im STM32-Code (`WHEEL_LEDS_FIXED_ENCODERS=1`), immer – auch während
  SimHub läuft, SimHub-Farben für diese LEDs werden ignoriert. Die Farbe zeigt, welche
  Joystick-Tasten der Encoder gerade sendet:
  - Daumen-Encoder links blau `0x0000FF`, rechts grün `0x00FF00`, Seiten-Encoder weiß `0xFFFFFF`
    (Standardfarben aus `SideLeds.cpp`; in `WheelLedMap.hpp` → `fixedColor`).
  - Große Encoder links/rechts je Multiswitch-Stellung: 0 TC/ABS blau/grün, 1 Map/BBal rot/gelb,
    2 türkis/orange, 3 grün/rosa, 4 lila/blau, 5 gelbgrün/hellgrün, 6 nur AdvancedGT3 grau/hellblau,
    sonst aus. In Stellung 0 und 1 mit Telemetrie (ESP-NOW verbunden, 0x201) als Balken: TC, ABS
    bzw. Motor-Map-Stufe hell auf gedimmter Grundfarbe.
  - In den SimHub-Definitionen (`general/pc/simhub-profile/Devices/*.shdd`) zeigen alle diese LEDs auf ein
    einziges Platzhalter-Item unten links („Encoder: feste Farben vom Lenkrad“).
- Mittlerer Encoder zeigt die Multiswitch-Stellung (Ring lila, Stellung blau, wie bisher der STM32),
  mit `WHEEL_LEDS_MODE_OVERLAY=1` auch, während SimHub läuft. Mit 0 steuert SimHub auch diese LEDs.
- Startanimation (`WHEEL_LEDS_STARTUP_ANIM`, `src/WheelLedIntro.*`, ca. 2,5 s), arbeitet über die
  Gruppen der LED-Tabelle und passt so auf alle drei Lenkräder:
  - 1 Zündung (Standard): Schaltlicht läuft grün → gelb → rot hoch und blinkt zweimal blau, die großen
    Encoder drehen gegenläufig eine Runde, der mittlere zwei, Tasten blenden von außen nach innen ein,
    Flaggen leuchten kurz weiß, dann blendet alles weich aus.
  - 2 Welle: weiche Lichtwelle von links nach rechts und zurück.
  - 3 Atmen: alles blendet in seinen Farben ein und wieder aus.
  - 9 Verdrahtungstest: eine LED rot, grün, blau durch die Kette (bis 1.1.9 der Standard) – zeigt,
    ob die Brücke richtig sitzt und ob die Farben stimmen.
  - Grundfarbe von Tasten, Ringen und Welle: `WHEEL_LEDS_INTRO_COLOR` (Standard 0x0C30A0).
- Farbreihenfolge je LED: WS2812B = GRB, WS2811-Tasten-Treiber (SOP-8) und 5-mm-LEDs WS2812D-F5 =
  RGB. Zeigt eine Gruppe rot ↔ grün vertauscht: `rgbRuns` in `src/WheelLedMap.hpp` anpassen.
- Einstellbare Farben (ab 1.8.0, `src/WheelLedColors.*`, `src/WheelLedConfig.*`): jede Tasten-LED, jeder
  Daumen-/Seiten-Encoder, jeder Joystick und jede Beschriftung hat eine eigene Farbe, die die Desktop-App per
  UDS setzt (0x2040 + n, Name aus der LED-Tabelle, z. B. `led_leftButtonsTop_2`). Die Farben gelten ohne
  SimHub; mit 0x2030 = 1 auch während SimHub läuft (SimHub-Farben für diese LEDs werden dann ignoriert).
  Encoder zeigen ihre Farbe immer (`WHEEL_LEDS_FIXED_ENCODERS`). Änderungen sind sofort sichtbar, ins NVS
  erst mit 0x2031 = 1 (2 = gespeicherten Stand zurück, 3 = Standardfarben). Standard = Verhalten bis 1.7.0
  (Tasten usw. `WHEEL_LEDS_IDLE_COLOR`, Encoder `fixedColor`).
- Strombegrenzung: der ESP32 schätzt den Strom aus den Farben (20 mA je Kanal bei 255 + 1 mA je
  LED) und dimmt zu helle Bilder – dauerhaft max. 1 A, kurz bis 1,5 A (alles weiß 100 % aus SimHub
  wären sonst 4–5 A). Gilt für SimHub, eigene Anzeige und Lauflicht.
- Der STM32 braucht dafür keine Änderung (er treibt seinen Ausgang weiter, die Brücke ist offen).

**SimHub-Gerät:** je Lenkrad ein eigenes (Dongle ab 5.4.1: Joystick/COM-Port immer gleich, VID 0x303A
/ PID 0x1001; der LED-Kanal hat je Lenkrad eine eigene HID-Usage: BasicGT3 0x11, AdvancedGT3 0x12,
AdvancedDisplay 0x13, Usage Page 0xFF00), Standard HID, Report 0x68, LED-Anzahl = Kettenlänge
(55 / 91 / 74). Details: README des Dongles.

| Build-Flag (`platformio.ini`) | Standard | |
|---|---|---|
| `WHEEL_LEDS_ON_ESP` | 1 | 0 = der STM32 steuert die LEDs (alte Bestückung) |
| `WHEEL_LEDS_MODE_OVERLAY` | 1 | Multiswitch-Stellung auch bei SimHub auf dem mittleren Encoder |
| `WHEEL_LEDS_FIXED_ENCODERS` | 1 | Daumen-/Seiten- und große Encoder mit festen Farben (0 = SimHub steuert sie) |
| `WHEEL_LEDS_STARTUP_ANIM` | 1 | Startanimation: 0 aus, 1 Zündung, 2 Welle, 3 Atmen, 9 Verdrahtungstest |
| `WHEEL_LEDS_INTRO_COLOR` | 0x0C30A0 | Grundfarbe der Startanimation |
| `WHEEL_LED_MAX_CURRENT_MA` | 1000 | Strom der Kette dauerhaft (Mittel ca. 2 s), 0 = keine Begrenzung |
| `WHEEL_LED_PEAK_CURRENT_MA` | 1500 | kurzzeitig erlaubt |
| `WHEEL_LED_MA_PER_CHANNEL` | 20 | Schätzung je Farbkanal bei 255 (mit Messung abgleichen) |
| `WHEEL_LEDS_IDLE_COLOR` | 0x000000 | Farbe der SimHub-LEDs ohne SimHub (0 = aus) |
| `WHEEL_LEARN_DONGLE` | 1 | Dongle-MAC lernen (Unicast mit Bestätigung) |

## LED-Ketten

Aus den Schaltplänen (Kette ab `DIGITAL_LEDS` verfolgt) und den `CVirtualLedStrip`-Bereichen im
STM32-Code; Tabellen im Code: `src/WheelLedMap.hpp`.

### BasicGT3 (SCH_BasicGT3Wheel) – env `basicgt3`, 55 LEDs

| SimHub-LED | Bereich | Bauteile | Farbreihenfolge |
|---|---|---|---|
| 1–3 | Flaggen links (`flagLights1`) | ALED_1 … ALED_3 | RGB |
| 4–14 | Schaltlicht (`shiftlights`) | ALED_4 … ALED_14 | RGB |
| 15–17 | Flaggen rechts (`flagLights2`) | ALED_15 … ALED_17 | RGB |
| 18–20 | Tasten links oben (`leftButtonsTop`) | U1 … U3 | RGB |
| 21–23 | Daumen-Encoder links (`leftThumbEncoder`) | ALED_23 … ALED_25 | GRB |
| 24 | Tasten links unten (`leftButtonsBot`) | U4 | RGB |
| 25–32 | Encoder links (Ring) (`leftEncoder`) | ALED_65 … ALED_58 | GRB |
| 33–40 | Encoder Mitte (Multiswitch) (`midEnc`) | ALED_57 … ALED_31 | GRB |
| 41–48 | Encoder rechts (Ring) (`rightEncoder`) | ALED_32 … ALED_39 | GRB |
| 49 | Tasten rechts unten (`rightButtonsBot`) | U5 | RGB |
| 50–52 | Daumen-Encoder rechts (`rightThumbEncoder`) | ALED_66 … ALED_68 | GRB |
| 53–55 | Tasten rechts oben (`rightButtonsTop`) | U6 … U8 | RGB |

### AdvancedGT3 / BMW GT3 RGB (SCH_BMWGT3_RGB) – env `advancedgt3`, 91 LEDs

| SimHub-LED | Bereich | Bauteile | Farbreihenfolge |
|---|---|---|---|
| 1–9 | Schaltlicht (`shiftlights`) | ALED_1 … ALED_9 | RGB |
| 10–15 | Flaggen (`flagLights`) | ALED_10 … ALED_15 | RGB |
| 16–18 | Daumen-Encoder links (`leftThumbEncoder`) | LED5 … LED7 | GRB |
| 19–23 | Tasten links oben (`leftButtonsTop`) | U1 … U9 | RGB |
| 24–25 | Seiten-Encoder links (`leftSideEncoder`) | LED1 LED2 | GRB |
| 26–33 | Joystick links (`leftJoystick`) | ALED_56 … ALED_63 | GRB |
| 34–41 | Encoder links (Ring) (`leftEncoder`) | ALED_16 … ALED_23 | GRB |
| 42–49 | Encoder rechts (Ring) (`rightEncoder`) | ALED_24 … ALED_31 | GRB |
| 50–73 | Encoder Mitte (Multiswitch) (`midEnc`) | ALED_32 … ALED_55 | GRB |
| 74–81 | Joystick rechts (`rightJoystick`) | ALED_64 … ALED_71 | GRB |
| 82–83 | Seiten-Encoder rechts (`rightSideEncoder`) | LED3 LED4 | GRB |
| 84–88 | Tasten rechts oben (`rightButtonsTop`) | U10 … U14 | RGB |
| 89–91 | Daumen-Encoder rechts (`rightThumbEncoder`) | LED8 … LED10 | GRB |

### AdvancedDisplayWheel (SCH_DisplayWheelAdvanced) – env `advanceddisplay`, 74 LEDs

| SimHub-LED | Bereich | Bauteile | Farbreihenfolge |
|---|---|---|---|
| 1–13 | Schaltlicht (`shiftlights`) | ALED_1 … ALED_13 | RGB |
| 14–19 | Flaggen (`flagLights`) | ALED_14 … ALED_19 | RGB |
| 20–22 | Daumen-Encoder links (`leftThumbEncoder`) | ALED_20 … ALED_22 | GRB |
| 23–25 | Tasten links oben (`leftButtonsTop`) | U1 … U3 | RGB |
| 26–28 | Seiten-Encoder links (`leftSideEncoder`) | ALED_23 … ALED_25 | GRB |
| 29–30 | Tasten links unten (`leftButtonsBot`) | U8 U9 | RGB |
| 31–33 | Beschriftung links (`leftTitle`) | ALED_65 … ALED_63 | GRB |
| 34–41 | Encoder links (Ring) (`leftEncoder`) | ALED_62 … ALED_26 | GRB |
| 42–44 | Beschriftung Mitte (`middleTitle`) | ALED_27 … ALED_29 | GRB |
| 45–52 | Encoder Mitte (Multiswitch) (`midEnc`) | ALED_30 … ALED_37 | GRB |
| 53–55 | Beschriftung rechts (`rightTitle`) | ALED_38 … ALED_40 | GRB |
| 56–63 | Encoder rechts (Ring) (`rightEncoder`) | ALED_41 … ALED_48 | GRB |
| 64–65 | Tasten rechts unten (`rightButtonsBot`) | U10 U11 | RGB |
| 66–68 | Seiten-Encoder rechts (`rightSideEncoder`) | ALED_66 … ALED_68 | GRB |
| 69–71 | Tasten rechts oben (`rightButtonsTop`) | U12 … U14 | RGB |
| 72–74 | Daumen-Encoder rechts (`rightThumbEncoder`) | ALED_69 … ALED_71 | GRB |

## Update-Anzeige (ab 1.3.0)

Der gesamte UDS-Verkehr eines Updates (Web-Flasher → Dongle → Funk → Lenkrad-CAN und zurück) läuft
über diesen ESP. `UpdateMonitor` liest daraus Ziel, Phase und Fortschritt, am PC ändert sich nichts:

| Erkannt an | Phase |
|---|---|
| Broadcast `0x1144TTFF` Byte 0 = 1 | Ankündigen (Ziel TT) |
| `10 02` | Bootloader |
| `34` (Größe im CF) | Löschen |
| `36` + Antwort `76 <Zähler>` (auch `7F 36 73`) | Übertragen, Bytes je Block einmal gezählt |
| `37` / `11 01` | Prüfen / Neustart |
| Heartbeat der Anwendung danach | Fertig (neue Version) |
| Broadcast Byte 0 = 0 vor `77`, 30 s Stille, 20 s ohne Anwendung | Abgebrochen |

Anzeige (`WheelUpdateLeds`): Schaltblitz cyan (Lauflicht beim Löschen, füllt sich beim Übertragen),
Flaggen pulsieren weiß, der Encoder des Ziels dreht sich in dessen Farbe (links ESP32 blau, Mitte STM32
gelb, rechts Display magenta), Joysticks (AdvancedGT3) als zweiter Balken, Beschriftungen
(AdvancedDisplay) in der Zielfarbe; grün = fertig (3 s), rot = abgebrochen (30 s). Die AdvancedGT3 zeigt
auf dem TFT Ziel, Prozent, Phase, Versionen und Restzeit. Für das AdvancedDisplayWheel sendet der ESP
`0x230`/`0x231` auf den Lenkrad-CAN (`RaceWheelCan.h`), das Display zeigt eine eigene Update-Seite.

Aktualisiert sich der ESP selbst, zeichnet sein UDS-Bootloader (ESP32_Library 2.4.0, Bootloader 1.4.0)
den Fortschritt auf Schaltblitz, Flaggen und linkem Ring; die Anwendung legt dafür die LED-Belegung im
NVS ab („wheel“/„ledmap“). Nach dem Neustart meldet die neue Anwendung „fertig“ mit alter und neuer
Version („wheel“/„fwver“).

## Tests

`tests/host/build.sh` (g++ auf dem PC, alle drei Lenkräder): Tabellen (jede LED genau einmal),
SimHub-Bild über den Dongle-Weg bis zu den Bytes auf der Leitung, Farbreihenfolge, eigene Anzeige,
Multiswitch, feste Encoder-Farben, SimHub-Ende und Funkausfall. `test_update.cpp`: kompletter
Flash-Ablauf wie im Web-Flasher (ISO-TP, wiederholter Block, Abbruch, Zeitüberschreitung, falscher
Schlüssel), Status-Frames, LED-Bild und Bootloader-Belegung.

## Versionen

- 1.8.0: Einstellbare LED-Farben für alle Lenkräder (`WheelLedColors.*`, `WheelLedConfig.*`, docs/settings-dids.md): je Tasten-LED, je Daumen-/Seiten-Encoder, Joystick und Beschriftung eine Farbe (UDS 0x2040 + n), 0x2030 „auch bei SimHub“, 0x2031 speichern/verwerfen/Standard; NVS `wheel`/`ledCol`. Ohne Änderung verhält sich alles wie 1.7.0. `WheelSettings.hpp` auch bei `WHEEL_LEDS_ON_ESP=0` eingebunden.
- 1.7.0: Einstellungen per UDS für die Desktop-App (`WheelSettings.*`, docs/settings-dids.md): 0x2000 Bitepoint, 0x2001 LED-Startanimation, 0x2002 LED-Stromgrenze (sofort wirksam), 0x2003 Dashboard-Seite; Startanimation und Stromgrenze jetzt aus NVS mit den Config.hpp-Werten als Vorgabe. ESP32_Library 2.5.0 (UDS 0x2C/0x2A, periodische Daten).
- 1.6.2: Status-Frame `0x232` jede Sekunde (Version, CAN-Zustand, Funkstatistik, Laufzeit) für den INFO-Reiter des
  Displays; 9 Seiten auf dem AdvancedDisplayWheel (Seite 8 = Pedal-Spur, Display 1.8.0), Seite 8 zeigt der PAGE-Ring
  als ganz leicht hellen Ring.
- 1.6.1: Setup-Seiten (Multiswitch 6/7) werden mit dem linken großen Encoder bedient; nur dessen Ring leuchtet. Dreh- und Druckimpulse dieses Encoders gehen dort nicht als Gamepad-Tasten ans Spiel.
- 1.6.0: Multiswitch der Display-Räder: FUN3|FUN4 entfällt, PAGE/Bitepoint auf Stellung 5, 6 = Kupplungs-Seite,
  7 = Einstellungen des Displays (`WheelMsRole` in `Config.hpp`, Ringfarben in `WheelLeds.cpp`). BasicGT3/AdvancedGT3
  unverändert.
- 1.5.1: Kupplungs-Seite ist keine Dashboard-Seite mehr (`WHEEL_PAGE_COUNT` wieder 8); das Display zeigt sie in
  der Multiswitch-Stellung 7 (früher „ESP | NOW“).
- 1.5.0: Kupplungs-Seite des Displays: Seite 8 (`WHEEL_PAGE_COUNT` 9 beim AdvancedDisplayWheel), Bitepoint per
  `0x19B` SET_BITE vom Display setzbar und im NVS gespeichert (`wheel/bite`, 1,5 s nach der letzten Änderung,
  auch beim Verstellen mit dem Encoder).
- 1.4.0: Weniger Funkverkehr: Tasten (0x400) sofort bei Änderung, sonst alle 100 ms (vorher immer alle
  30 ms); Kupplung/Variante (0x401) bei Änderung höchstens alle 20 ms, sonst jede Sekunde
  (`RADIO_*` in `Config.hpp`). Tastendrücke kommen dadurch bis zu ~25 ms früher an. Lenkrad-CAN unverändert.
- 1.3.0: Update-Anzeige auf LEDs, AdvancedGT3-TFT und über `0x230`/`0x231` auf dem Display;
  LED-Belegung für den UDS-Bootloader im NVS.
- 1.2.0: Neue Startanimationen der LEDs (`WHEEL_LEDS_STARTUP_ANIM`, Standard „Zündung“) statt des
  schnellen Lauflichts.
- 1.1.9: Seite des PAGE-Encoders im NVS („wheel“/„page“), beim Start wiederhergestellt; Punkt im
  linken Ring läuft mit der Drehrichtung.
- 1.1.8: AdvancedDisplay: große Encoder auch in Stellung 6 (PAGE) an, linker Ring zeigt die Seite.
- 1.1.7: 0x201 Bit 1 (Funk) getrennt von Bit 0 (SimHub): Funk = Lebenszeichen des Dongles (0x222).
- 1.1.6: PAGE-Encoder zählt einen Schritt pro Klick (vorher sprang er bis zum Ende).
- 1.1.5: AdvancedDisplay: 8 Seiten am PAGE-Encoder (`WHEEL_PAGE_COUNT`) für das neue Display.
- 1.1.4: LED-Kette über den RMT-Treiber der ESP-IDF mit DMA (ESP32_Library 2.2.1) – behebt
  einzelne flackernde LEDs bei Funkverkehr (RMT-Nachfüllen per Interrupt kam zu spät).
- 1.1.3: Ohne SimHub sind die von SimHub gesteuerten LEDs aus (vorher gedimmt weiß).
- 1.1.2: Encoder wieder mit festen Farben wie im STM32-Code (Daumen/Seite fest, große Encoder je
  Multiswitch-Stellung mit TC/ABS/Map-Balken), unabhängig von SimHub.
- 1.1.1: Strombegrenzung der LED-Kette standardmäßig an (1 A dauerhaft, 1,5 A kurz).
- 1.1.0: LEDs über SimHub (WS28-Kette am ESP32, GPIO48), Dongle-MAC lernen.
