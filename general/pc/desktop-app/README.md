# RaceWheel Desktop

Desktop-App (Windows, Electron) für alle RaceWheel-Lenkräder: Firmware flashen, Live-Test,
Einstellungen und Diagnose – auch für Lenkräder ohne Display. Spricht über den USB-Dongle (SLCAN)
mit Lenkrad-ESP, STM32 und Display, genau wie der Web-Flasher.

| Seite | Inhalt |
|---|---|
| Übersicht | erkanntes Lenkrad, Geräte mit Versionen, Dongle/Funk, verfügbare Updates |
| Firmware | Update über Funk (UDS, alle oder einzeln, eigene Datei), USB-Erstinstallation (esptool-js) |
| Live-Test | Tasten 1–64 (0x400), Kupplung/Bitepoint (0x401), Rohwerte der Kupplungswippen |
| Einstellungen | Kupplung, LEDs, Meldungen, Display – wie die Display-Seiten SETTINGS/CLUTCH SETUP; Kalibrier-Assistent; Tasten-LED-Farben (BasicGT3) |
| Diagnose | DID-Browser (Verzeichnis 0xFD00, lesen/schreiben), Funk-/CAN-Zähler, Fehlerspeicher, Neustart, Frame-Übersicht |
| App | Firmware-Quelle (Online-Release oder lokaler Ordner), UDS-Schlüssel, Darstellung |

**Demo-Modus** (Knopf „Demo“ oder `npm run demo`): simuliertes Lenkrad mit Dongle, alle Seiten
funktionieren ohne Hardware, auch Updates (Schein-Release).

## Starten

```bash
cd general/pc/desktop-app
npm install
npm start          # App
npm run demo       # App mit simuliertem Lenkrad
npm test           # Logik-Tests gegen den Simulator (ohne Oberfläche)
npm run dist       # Windows-Installer + portable .exe nach dist/
```

`npm start` kopiert vorher `core.js`, `install.js` und esptool-js aus `../webflasher` nach
`src/shared/` (nicht im Git). SLCAN, ISO-TP, UDS, Flash-Ablauf und USB-Installation gibt es damit
nur einmal – Änderungen im Web-Flasher gelten auch hier.

`npm run dist` erzeugt `dist/RaceWheel-<version>-Setup.exe` (Installer) und
`dist/RaceWheel-<version>-portable.exe` (ohne Installation startbar). Icon und Versionsinfo der exe
setzt `tools/after-pack.cjs` in reinem JavaScript (kein rcedit/Wine nötig). Die exe ist nicht
signiert: Windows SmartScreen zeigt beim ersten Start „Unbekannter Herausgeber“ → „Weitere
Informationen“ → „Trotzdem ausführen“.

**SimHub**: Den Dongle-Port kann nur ein Programm öffnen. SimHub (bzw. das RaceWheel-Plugin) vorher
schließen.

## Einstellungen und Firmware

Die Einstellungen liegen als UDS-DIDs in den Geräten, siehe [docs/settings-dids.md](../../../docs/settings-dids.md).
Die App liest zuerst das DID-Verzeichnis und zeigt nur, was die Firmware anbietet; fehlende DIDs
erscheinen ausgegraut mit Hinweis. Live-Werte holt sie bevorzugt periodisch (UDS 0x2C/0x2A, ab
ESP32_Library 2.5.0 / STM32_Library 1.2.0), sonst per Abfrage.

Schreiben braucht SecurityAccess mit dem UDS-Schlüssel: aus dem Release (`udsKey` im Manifest) oder
unter App → UDS-Schlüssel.

## Aufbau

| Datei | Inhalt |
|---|---|
| `main.js` | Hauptprozess: Fenster, `app://ui/` (Oberfläche), `app://fw/` (lokaler Firmware-Ordner), Web-Serial-Portauswahl |
| `preload.cjs` | Brücke zur Oberfläche (`window.rwHost`) |
| `src/js/connection.js` | Dongle (Web Serial) oder Simulator, Live-Zustand aus 0x400/0x401/0x222, Geräteerkennung |
| `src/js/uds.js` | UDS-Warteschlange, DID-Verzeichnis, lesen/schreiben mit Seed/Key, Abos (0x2A oder Polling) |
| `src/js/catalog.js` | Lenkräder, Einstellungen (DIDs, Bereiche, Bedienelemente), bekannte DIDs |
| `src/js/firmware-source.js` | Manifest online/lokal, Paketauswahl je Gerät |
| `src/js/sim.js` | Simulator (Dongle + Lenkrad, UDS-Server mit 0x2C/0x2A und Bootloader) |
| `src/js/views/*.js` | die Seiten |
| `tests/test_app.mjs` | Tests gegen den Simulator |
