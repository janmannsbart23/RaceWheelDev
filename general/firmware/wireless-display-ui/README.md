# WirelessDisplay_UI

ESP32-P4 touch UI firmware for the wireless 7" touch display (AliExpress board, JC1060P470C clone:
1024x600 MIPI-DSI, JD9165 panel driver, GT911 capacitive touch). Pairs with
[WirelessDisplay_Radio](../wireless-display-radio) (runs on the on-board ESP32-C6).

Only drives the screen/touch and talks CAN-over-UART (SLCAN lines, `../../common/include/RwSlcan.h`, schema
`../../common/include/RaceWheelCan.h`) to the radio chip - see `WirelessDisplay_Radio/README.md` for why.

## Hardware bring-up status

Confirmed working on real hardware (first test): panel, JD9165 driver, GT911 touch and the LVGL UI
all come up correctly - `src/hal/pins_config.h`'s pin numbers (LCD reset 27, backlight 23, touch
I2C SDA7/SCL8, touch reset 22/interrupt 21) are correct for this board. Two things found along the
way, both already fixed in this tree:

- **The DPI panel's "frame done" callback never fires**, so the normal double-buffer/tear-avoid
  path hangs forever waiting for it (`lv_refr_now()` never returns). Not root-caused yet. Worked
  around by disabling tear-avoidance (`EXAMPLE_LVGL_PORT_AVOID_TEAR_ENABLE 0` in `pins_config.h`):
  single buffer, blocking draw, no wait on any hardware callback. If you want to chase the real fix
  (smoother/tear-free rendering), start there.
- **The GT911 reports touch coordinates in a smaller native range, not 1024x600** - empirically
  ~800x480 (see `TOUCH_NATIVE_W`/`_H` in `pins_config.h` and the scaling in
  `src/hal/lvgl_port_v9.c`'s `touchpad_read()`). Matches the vendor repo's own "touch is scaled"
  remark; this chip/panel combination seems to reuse a factory touch config from a smaller sibling
  panel rather than one calibrated for this exact screen.

## Wiring to the radio (ESP32-C6)

`src/main.cpp` defines `UART_LINK_RX_PIN`/`UART_LINK_TX_PIN` (default GPIO45/46 - **not verified
free on this board**, just a placeholder; check the "Expand IO" header in the vendor schematic for
GPIOs that aren't already used by the panel/touch/audio/hosted-SDIO, see `src/hal/pins_config.h`
and `WirelessDisplay_Radio/README.md` for what's already spoken for). Wire them to the C6's CN5
TXD/RXD pins (crossed: P4 RX <- C6 TXD, P4 TX -> C6 RXD) and adjust the `#define`s to match.

## Boot screen

Same splash animation as ADW_Display (`src/ui`, ported from `ADW_Display/src/ui`: `ui_boot.c`, the
`logo_jl`/`glow_boot` images, `font_txt_l`/`font_txt_s`) - logo zooms/fades in, a line runs out, the
lettering appears, then it fades into the dashboard. Title text: `WDW_BOOT_TITLE` (default
"WIRELESS DISPLAY"), firmware version shown: `WDW_FW_VERSION` (default "dev") - both overridable as
build flags. Confirmed working on real hardware.

## What it does today

A sim racing dashboard (`src/Dashboard.cpp`), confirmed rendering correctly on real hardware:

- Five telemetry cards (speed, RPM, gear from `RW_CAN_TELEMETRY_1`/0x202; TC/ABS level + active
  highlight from `RW_CAN_STATUS`/0x201 - recolours blue/green while the system is intervening,
  same convention as ADW_Display).
- A track map card - currently a generic oval outline with a single static placeholder dot at the
  start/finish mark. **Not live**: there is no telemetry source for car/opponent positions yet
  (SimHub does not send one over the existing link) - see the project chat log for the planned
  approach (a new binary ESP-NOW packet type, track shapes stored locally e.g. on the SD card,
  keyed by a track ID SimHub would send once per session). `Dashboard_Update()` is where real
  position data would get wired in.
- Four function buttons - Licht/Pit Limiter/Wischer/Flash - wired to `RW_CAN_HID_BUTTONS` bits
  50-53 (chosen because no physical wheel firmware uses bits above 45 today, see the comment in
  `Dashboard.cpp`). Pressing one shows up at the PC via the dongle exactly like a wheel button -
  bind it to an in-game action (pit limiter, headlights, wipers, ...) the same way you'd bind a
  physical wheel button; this display does not know or control those features itself.

Still only wired up end-to-end once the radio (WirelessDisplay_Radio on the C6) is alive and CN5 is
connected - the dashboard itself runs and renders fine on the P4 standalone in the meantime.
