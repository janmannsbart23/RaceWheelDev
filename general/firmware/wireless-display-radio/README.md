# WirelessDisplay_Radio

ESP32-C6 radio firmware for the wireless 7" touch display (AliExpress board, JC1060P470C clone:
ESP32-P4 + ESP32-C6). Pairs with [WirelessDisplay_UI](../wireless-display-ui) (runs on the P4).

## Why a second chip at all

The P4 has no WiFi of its own; on this board the ESP32-C6 provides it via "ESP-Hosted" over SDIO.
As of writing, that hosted link only passes plain WiFi through to the P4 - **not ESP-NOW**. So this
firmware replaces the stock ESP-Hosted slave image on the C6 with our own: it does ESP-NOW/CAN
exactly like a RaceWheel steering wheel ESP (`EspNowCanBus`, schema `../../common/include/RaceWheelCan.h`), and
hands button presses/telemetry to the P4 over a plain UART instead of SDIO.

## Flashing / wiring (CN5)

The vendor schematic (`5-Schematic/5_ESP32-C6.png` in the board's HMI package, e.g.
https://github.com/cheops/JC1060P470C_I_W) shows a 6-pin header **CN5** wired directly to the C6:

| CN5 pin | Signal       |
|--------:|--------------|
| 1       | 3V3          |
| 2       | GND          |
| 3       | C6 U0TXD     |
| 4       | C6 U0RXD     |
| 5       | C6 IO9 (boot strap) |
| 6       | C6 CHIP_PU (EN/reset) |

To flash: connect a 3.3V USB-serial adapter to CN5 (TX->pin4, RX->pin3, GND->pin2), pull IO9 (pin5)
low while toggling CHIP_PU (pin6) or power, then `pio run -e esp32-c6-wireless-display-radio -t
upload`. Afterwards wire CN5 pin 3/4 permanently to two free GPIOs on the P4 (see
`WirelessDisplay_UI`'s `UART_LINK_RX_PIN`/`TX_PIN`) - the same wire carries both flashing and the
runtime link, there is no separate debug console once it's wired to the P4.

**Not yet verified against a real board** - the CN5 pin assignment and the TXD0/RXD0 GPIO numbers
(`LINK_UART_RX_PIN`/`TX_PIN` in `main.cpp`, currently 16/17) are read off the schematic/ESPHome
config, not probed on hardware. Check continuity before relying on them.

## Dongle pairing

This device learns the dongle's MAC from its `0x222` status broadcast, exactly like a real wheel,
and the dongle's default `DONGLE_LEARN_WHEEL=1` only ever talks to one learned peer - so for now,
this radio and a real steering wheel cannot share the same dongle at the same time. Fine for first
bring-up and testing; extending the dongle to a second peer is a separate, later step.
