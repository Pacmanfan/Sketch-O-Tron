# Sketch-O-Tron — CYD Board Configuration

Target: **ESP32-2432S028R**, the 2.8-inch "Cheap Yellow Display" with a
resistive touch panel, single micro-USB variant.

## What was established about the actual board

| Item | Value | How it was established |
|---|---|---|
| MCU | ESP32, 40 MHz crystal, CH340 USB-serial bridge | `esptool flash-id` on the connected board |
| Flash | 4 MB (manufacturer 0x5E, device 0x4016) | `esptool flash-id`; `ESP.getFlashChipSize()` reports 4 MB at start-up |
| PSRAM | none | usable heap at start-up is about 237 KB before the application starts |
| Original firmware | partition table nvs / otadata / app0 (3 MB) / spiffs (896 KB) / coredump | read from the flash backup (`hardware/backup/`) |
| Firmware runs | boots, mounts LittleFS (2,031,616 bytes), serves the API on the serial console, runs conversions and a complete simulated-motor drawing | serial log and `firmware/devtool.py` (see `docs/PERFORMANCE.md`) |
| Touchscreen UI runs | every screen builds and renders into the display driver; taps injected over the console navigate it | console `screen`, `tap`, `where`, `lvmem` |
| Wi-Fi access point | starts, reports 192.168.4.1 | device status over the console; **not** confirmed from a second device (the development host did not see the network in one scan and did not join it) |

**Not verified — needs a person looking at the board:**

* that the picture is visible, upright, not mirrored and has correct colours
  (panel controller, rotation, colour order and inversion are configuration);
* that a finger touch lands where it is pressed (the touch mapping uses the
  typical calibration values for this board and has not been checked against
  the physical panel);
* backlight brightness control.

If the picture or touch is wrong, change the build flags below — no code
change is needed.

## Pin assignment (the board's own wiring)

From the manufacturer's documentation package and the community pin table
(`hardware/reference/esp32-2432s028/SOURCES.md` lists both). These are fixed
by the board; they are in `firmware/include/board.h`.

| Function | GPIO |
|---|---|
| Display SPI (HSPI): SCK / MOSI / MISO / CS / DC | 14 / 13 / 12 / 15 / 2 |
| Display backlight (PWM) | 21 |
| Touch XPT2046: CLK / MOSI / MISO / CS / IRQ | 25 / 32 / 39 / 33 / 36 |
| microSD (unused in V1): CS / SCK / MISO / MOSI | 5 / 18 / 19 / 23 |
| RGB LED (unused, active low): R / G / B | 4 / 16 / 17 |
| Light sensor (unused) | 34 |
| Speaker amplifier (unused) | 26 |
| BOOT button | 0 |

**Free for external hardware:** IO22 and IO27 (connector CN1, also 3.3 V and
GND), IO35 (connector P3, input only, no pull-up). Everything else must be
taken from the SD slot, the LED or the serial port. This is the main
constraint for the motor hardware decision
(`docs/HARDWARE_ABSTRACTION.md`). The firmware defines no motor pin.

## Build flags

Set in `platformio.ini` per environment, or added with `-D` for a board that
differs.

| Flag | Default | Meaning |
|---|---|---|
| `SOT_PANEL` | `1` | `1` = ILI9341, `2` = ST7789 (environment `cyd-st7789`) |
| `SOT_DISPLAY_ROTATION` | `90` | landscape orientation: `90` or `270` (turns the picture by 180°) |
| `SOT_PANEL_BGR` | `1` | colour order; set `0` if red and blue are swapped |
| `SOT_PANEL_INVERT` | `0` | set `1` if colours are inverted |
| `SOT_PANEL_MIRROR_X`, `SOT_PANEL_MIRROR_Y` | `0` | mirror the picture |
| `SOT_TFT_SPI_HZ` | `40000000` | display SPI clock |
| `SOT_TOUCH_X_MIN/MAX`, `SOT_TOUCH_Y_MIN/MAX` | 200/3700, 240/3800 | raw touch range mapped to 320 × 240 |
| `SOT_TOUCH_SWAP_XY`, `SOT_TOUCH_INVERT_X`, `SOT_TOUCH_INVERT_Y` | `0` | touch axis corrections |
| `SOT_TOUCH_DEBUG` | `0` | `1` prints raw touch readings on the serial port (for finding the ranges) |

Touch calibration is fixed at build time in V1; there is no on-device
calibration screen (shown as "not supported" in Settings → Display).

## Checking a board

1. `pio run -t upload`, then `pio device monitor`. The log must show
   `storage: LittleFS mounted` and `ready:`.
2. The screen should show the setup wizard ("Sketch-O-Tron", dark background,
   amber title). Upside down → `SOT_DISPLAY_ROTATION=270`. Mirrored →
   `SOT_PANEL_MIRROR_X/Y`. Wrong colours → `SOT_PANEL_BGR=0` or
   `SOT_PANEL_INVERT=1`. Nothing at all with the backlight on → try the
   `cyd-st7789` environment.
3. Press "Next". If another control reacts, build with `SOT_TOUCH_DEBUG=1`,
   touch the four corners and set the ranges and inversion flags from the
   printed values.

## Memory on this board (measured)

See `docs/PERFORMANCE.md`. In short: about 157 KB of heap is free with Wi-Fi
off and about 87 KB with the access point running, which is why the device
converts images at most 160 pixels wide (128 with Wi-Fi on) and limits a
drawing to 8,000 movements (5,000 with Wi-Fi on).
