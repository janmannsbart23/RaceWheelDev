# Einstellungen und Live-Werte über UDS

Die Desktop-App (`general/pc/desktop-app`) liest und schreibt die Einstellungen der Lenkräder über
UDS: **0x22** lesen, **0x2E** schreiben, je an das Gerät, dem die Einstellung gehört. Damit lassen
sich auch Lenkräder ohne Display einstellen – die Display-Seiten SETTINGS und CLUTCH SETUP gibt es
in der App für alle Räder.

Die App fragt zuerst das **DID-Verzeichnis** (`22 FD00`) ab und zeigt nur, was das Gerät anbietet.
Fehlt ein DID, steht die Einstellung ausgegraut mit „braucht neuere Firmware“ da.

## Regeln für die Firmware

- Anlegen mit der DID-Registry der Libraries, z. B.
  `UDS_EXPOSE_RW_FN(0x2000, "set_bitepoint", uint8_t, GetBite, SetBite)`.
  Der Name erscheint in der Diagnose-Seite der App.
- Werte **little endian**, Typen wie in der Tabelle (die App nimmt den Typ aus dem Verzeichnis).
- Der Setter prüft den Wertebereich und gibt `false` zurück (→ NRC 0x31), wenn er nicht passt.
- Der Setter speichert dauerhaft (NVS beim ESP, `CNVStore` beim STM32) und wirkt sofort.
- Zugriff: **RW mit SecurityAccess** (`UdsAccess::ReadWrite`). Die App entsperrt selbst
  (10 03, 27 01/02 mit dem UDS-Schlüssel), sobald das Gerät 0x33 meldet.
- Eine Einstellung, die es auf einem Lenkrad nicht gibt, wird dort nicht angelegt.

## Lenkrad-ESP (Typ 6, `general/firmware/wheel-esp`)

| DID | Name | Typ | Bereich | Bedeutung |
|---|---|---|---|---|
| 0x2000 | set_bitepoint | u8 | 0–100 % | Bitepoint der kombinierten Kupplungsachse (wie Multiswitch PAGE + Encoder) |
| 0x2001 | set_led_intro | u8 | 0 aus, 1 Zündung, 2 Welle, 3 Atmen, 9 Verdrahtungstest | Startanimation (`WHEEL_LEDS_STARTUP_ANIM`) |
| 0x2002 | set_led_max_ma | u16 | 0 = ohne Grenze, sonst 500–3000 mA | Dauerstrom der LED-Kette (`WHEEL_LED_MAX_CURRENT_MA`) |
| 0x2003 | set_page | u8 | 0–8 | gewählte Dashboard-Seite (nur Display-Räder) |

Die schon vorhandenen Live-DIDs (0x1001 Bitepoint, 0x0120–0x012B Funk/CAN) bleiben nur lesbar.

## Lenkrad-STM32 (Typ 5) – nur Räder mit analogen Kupplungswippen

| DID | Name | Typ | Bereich | Bedeutung |
|---|---|---|---|---|
| 0x2010 | cl_left_rel | u16 | 0–4095 | Endpunkt links losgelassen (ADC roh) |
| 0x2011 | cl_left_pull | u16 | 0–4095 | Endpunkt links gezogen |
| 0x2012 | cl_right_rel | u16 | 0–4095 | Endpunkt rechts losgelassen |
| 0x2013 | cl_right_pull | u16 | 0–4095 | Endpunkt rechts gezogen |
| 0x2014 | cl_deadzone | u8 | 0–20 % | Totzone an beiden Enden |
| 0x2015 | cl_reset_auto | bool | 1 schreiben | Kalibrierung löschen, wieder automatisch lernen (wie 0x19B RESET_AUTO) |
| 0x2018 | cl_raw_left | u16 | nur lesen | aktueller ADC-Wert links (für den Kalibrier-Assistenten) |
| 0x2019 | cl_raw_right | u16 | nur lesen | aktueller ADC-Wert rechts |

Die Werte entsprechen dem, was heute über 0x19A/0x19B/0x19C zwischen Display und STM32 läuft.
Die Frames bleiben, die DIDs sind nur ein zweiter Weg dorthin (0x19A/0x19C kommen nicht über den
Funk zum PC, der Lenkrad-ESP leitet vom Lenkrad-CAN nur `0x1144xxxx` weiter).

## Display (Typ 8, `general/firmware/display`)

| DID | Name | Typ | Bereich | Bedeutung (Seite SETTINGS) |
|---|---|---|---|---|
| 0x2020 | n_lap | u8 | 0 aus, 1 nur Bestzeit, 2 jede Runde | Rundenzeit-Banner |
| 0x2021 | n_fuel | u8 | 0 aus, 1–5 Runden | Wenig Sprit |
| 0x2022 | n_invalid | bool | | Runde ungültig |
| 0x2023 | n_position | bool | | Position gewonnen/verloren |
| 0x2024 | n_tyre_hot | u8 | 0 aus, 90–130 °C in 5er-Schritten | Reifen heiß |
| 0x2025 | n_brake_hot | u16 | 0 aus, 400–1000 °C in 50er-Schritten (intern brake_hot_10) | Bremsen heiß |
| 0x2026 | n_flags | bool | | Flaggen |
| 0x2027 | n_link | bool | | Funk/Telemetrie verloren |
| 0x2028 | banner_s | u8 | 2–6 s | Banner-Zeit |
| 0x2029 | brightness | u8 | 10–100 % in 10er-Schritten | Helligkeit |

Die Seite am Display liest dieselben Variablen; eine Änderung aus der App erscheint dort beim
nächsten Öffnen der Seite.

## Periodische Daten (0x2C / 0x2A)

Seit ESP32_Library 2.5.0 / STM32_Library 1.2.0 können alle Geräte Werte von selbst senden. Die App
nutzt das für Live-Werte (z. B. Kupplung roh im Kalibrier-Assistenten) und fällt sonst auf
0x22-Abfragen zurück:

```
2C 03 F2Ex                           alten Sammel-DID löschen (Fehler egal)
2C 01 F2Ex 20 18 01 02 20 19 01 02    F2Ex = cl_raw_left + cl_raw_right (4 Byte)
2A 03 Ex                             schnell senden (50 ms)
… Gerät sendet auf Antwort-ID + 0x40:  [Ex, Daten …]   z. B. 0x11440581 bei STM32 Nr. 1
3E 00 alle 2 s                       sonst stoppt das Gerät nach 5 s
2A 04 Ex                             stoppen
```

Die App benutzt die Sammel-DIDs 0xF2E0–0xF2EF. Details: CHANGELOG der Libraries.
