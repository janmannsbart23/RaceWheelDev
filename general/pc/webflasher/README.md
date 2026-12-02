# WebFlasher – firmware updates in the browser

A static web page (Chrome/Edge, Web Serial) that updates the RaceWheel devices without the UDS tool.
Meant for GitHub Pages: only the page and finished binaries are published.

| Tab | Path | Devices |
|---|---|---|
| **Update via dongle** | PC ─USB/SLCAN─ dongle ─ESP-NOW─ wheel ESP32 ─CAN─ STM32 / display (UDS) | wheel ESP32, display, wheel STM32 |
| **USB installation** | esptool-js directly on the ESP32 (download mode) | wheel ESP32, display, dongle |

The STM32 gets its UDS bootloader once via ST-Link; everything after that goes through the dongle.

## Update sequence (UDS, same as the UDS tool)

1. Heartbeats `0x1144F0TT|NN` show the devices with version and bootloader bit, `0x401` byte 4 the
   wheel variant, `0x222` the dongle's radio status. While no device is seen, the page sends
   TesterPresent every 5 s ("Search devices actively" does the same on demand).
   For the wheel STM32 the page also reads DID `0x0100` (variant of the installed STM32 firmware).
   Both display wheels report ESP variant 3; the STM32 firmware differs (3 = digital paddles,
   5 = AdvancedDisplayWheelClutch with analog clutch/shift paddles; 4 is the WirelessDisplay). The *Wheel type* selection picks
   the package and is remembered per wheel (wheel ESP MAC from `0x222`); a mismatch with the installed
   firmware is shown before updating.
2. Flash broadcast `0x114400FF | TT<<8` = 1, then `10 02` (application → UDS bootloader, waits through `7F 10 78`).
3. `27 01/02`: key = AES-128-CMAC(UDS key, seed).
4. `34 00 44 <address> <size>` – ESP32: address 0 (= ota_0), STM32: 0x08008000 from the HEX file, max. 164 KB.
5. `36 …` in blocks; the device's FlowControl is honoured. A block without answer is repeated
   (`NRC 0x73` afterwards = it had already arrived), the following blocks get smaller and grow again.
6. `37` (ESP32 with CRC-32), `11 01`, broadcast = 0, wait for the heartbeat of the new application.

At most 8 SLCAN frames are on their way without acknowledgement (`Z`) from the dongle, so the ISO-TP
bursts run at the pace of the radio link.

**Connection profiles** (Settings) – same values as the UDS tool's "Connection" tab:

| | STmin | max. block | pause after block | block retries | answer timeout |
|---|---|---|---|---|---|
| Wireless (robust, default) | 2 ms | 256 bytes | 5 ms | 6 | 2 s |
| Standard (fast) | device | device | 0 | 4 | 1 s |

If an update is interrupted, the device stays in its bootloader. It remains in the list as
"in bootloader" even when its heartbeat does not get through, so the update can be started again.

**SimHub must be closed** (or its Custom Serial Device disconnected), otherwise SimHub owns the COM port.

## USB installation

esptool-js 0.7.0 is kept unchanged in `vendor/` (one file with the flasher stubs for S3 and P4).
The parts come from the manifest:

| Device | Parts |
|---|---|
| Wheel ESP32 (S3, 4 MB) | 0x0 bootloader · 0x8000 partitions · 0xE000 empty otadata · 0x10000 UDS bootloader · 0x150000 app |
| Display (P4, 16 MB) | 0x2000 bootloader · 0x8000 · 0xE000 empty · 0x10000 UDS bootloader · 0x200000 app |
| Dongle (S3, 16 MB) | 0x0 `firmware.factory.bin` (bootloader, partitions, app) |

Empty otadata = the UDS bootloader starts and hands over to the application after 600 ms. For the
display the page picks the build by chip revision (< v3.0 / ≥ v3.0) and remembers it for later updates.

## Building a release

1. Build the firmware (`pio run -e …` in ESP32_UniversalWheelInterface, ADW_Display, Display_ESPNowSender,
   ESP32_Library/UdsBootloader for `racewheel_esp`, `racewheel_display`, `racewheel_display_r3`;
   STM32 in STM32CubeIDE).
2. `python tools/make_release.py` → `dist/` (page + `firmware/` + `manifest.json`).
   `--out <path>` writes straight into the public repo, `--only <id> …` renews single packages.
   `release.json` lists the builds.
3. Commit the content of `dist/`; GitHub Pages serves it.

The manifest holds version, chip, chip revision, size and SHA-256 per package (the browser checks them
after the download) and the UDS key (`udsKey`, from `udsKeyFile` in `release.json`). The key is therefore public; it protects against
flashing by accident, not against intent. Without a key in the manifest the page asks for it
(Settings, stored in the browser only).

## Local test

```
python -m http.server 8000      # in dist/ (or here, then without firmware/ → own files only)
# open http://localhost:8000 in Chrome/Edge (localhost counts as secure context for Web Serial)
```

## Tests

```
node tests/test_core.mjs          # AES/CMAC (FIPS-197, RFC 4493), CRC-32, SLCAN, HEX, ESP image, P4 revision
node tests/test_flash_sim.mjs     # flashing against a simulated dongle + UDS bootloader, with radio loss,
                                  # cancel + retry without heartbeat
FULL=1 node tests/test_flash_sim.mjs
node tests/e2e_tcp.mjs <port> <type> <nr> <file> <key>   # against SLCAN over TCP (e.g. UDS tool simulator)
```

## Files

| File | Content |
|---|---|
| `index.html`, `style.css` | page |
| `js/core.js` | SLCAN, ISO-TP, UDS, AES-CMAC, CRC-32, Intel HEX, ESP image header, discovery, flash sequence (no DOM) |
| `js/app.js` | user interface, Web Serial |
| `js/install.js` | USB installation with esptool-js |
| `vendor/esptool-js-0.7.0/` | esptool-js (Apache-2.0) |
| `tools/make_release.py`, `release.json` | assemble a release |
| `THIRD_PARTY.md` | third-party software in the page and the binaries |
