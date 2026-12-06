# Sketch-O-Tron — CYD Board Configuration

Targets: the 240 × 320 "Cheap Yellow Display" boards. One firmware image
supports the variants below and tells capacitive from resistive at start-up:

| Variant | Touch | Backlight | Recognized by |
|---|---|---|---|
| resistive (ESP32-2432S028R and relatives) | XPT2046 on its own SPI pins | IO27 (the owner's board); with `SOT_MOTOR_BUS=1`, the default since V3, only IO27 is driven because IO21 is the motor bus's SDA. A board whose backlight is on IO21 builds with `-D SOT_MOTOR_BUS=0`, which drives both pins as before | default when no GT911 answers |
| capacitive (GT911 boards, e.g. ESP32-2432S032C) | GT911 on I2C IO33/IO32, reset IO25, interrupt IO21 | IO27 | GT911 answers on I2C with id "911" |

The start-up line and Diagnostics show which one was found
(`ESP32-2432S028R (ILI9341)` or `CYD 240x320, GT911 capacitive touch (ST7789)`).

Two boards have been used (REQ-CHAT-20261124-002):

* **The development board** (MAC ending 39:1f:60) is resistive, with an
  ILI9341-type panel and the backlight on **IO27**. Its exact model number
  has not been read from the board. Its pen-interrupt line never signalled
  a touch, so touch is detected from the measured pressure instead.
* **A second, capacitive board** was flashed first by mistake. Its screen
  stayed dark until the variant detection existed (backlight on IO27, IO21
  is the GT911 interrupt). The owner confirmed that the interface is shown
  on it; its touch mapping and colours were not checked further.

## What was established about the actual board

| Item | Value | How it was established |
|---|---|---|
| MCU | ESP32, 40 MHz crystal, CH340 USB-serial bridge | `esptool flash-id` on the connected board |
| Flash | 4 MB (manufacturer 0x5E, device 0x4016) | `esptool flash-id`; `ESP.getFlashChipSize()` reports 4 MB at start-up |
| PSRAM | none | usable heap at start-up is about 237 KB before the application starts |
| Original firmware | partition table nvs / otadata / app0 (3 MB) / spiffs (896 KB) / coredump | read from the flash backup (`hardware/backup/`) |
| Firmware runs | boots, mounts LittleFS (2,031,616 bytes under the table before ADR-000214; 1,507,328 bytes since), serves the API on the serial console, runs conversions and a complete simulated-motor drawing | serial log and `firmware/devtool.py` (see `docs/PERFORMANCE.md`) |
| Touchscreen UI runs | every screen builds and renders into the display driver; taps injected over the console navigate it | console `screen`, `tap`, `where`, `lvmem` |
| Panel controller (development board) | answers: power mode 0x9C (awake, display on), pixel format 0x05 (16 bit) | console `panel` |
| Touch controller (development board) | XPT2046 on its own pins, read by software SPI since the card took the hardware bus (pressure and temperature channels answer: z2 4089, temperature 819); nothing on the display bus, no I2C touch chip. Touching the panel with a finger after that change has not been tried by a person | console `touchspi`, `touchscan` |
| Memory card (development board) | a 32 GB SDHC card (FAT) mounts at 20 MHz; the four samples were written to it on the first start, two saved jobs landed on it (`/jobs/job-0001.sotj`, `job-0002.sotj`), and they were still there and valid after a reset; the card's other content (a folder of the owner's) was left alone | console `sd`, `sd ls <dir>`, `tmp/sd_exercise.py` |
| Touch calibration (development board) | corners pressed by the owner: 0x90 channel 3600 (left) … 200 (right), 0xD0 channel 3700 (top) … 280 (bottom) — both axes reversed | console `touchlog 1` |
| Picture (development board) | visible with IO27 high | owner looking at the board |
| Capacitive board: touch controller | GT911 at I2C address 0x5D, id "911", configured for 240 × 320 | console probe (reset IO25 released, I2C on IO33/IO32) |
| Capacitive board: panel controller | not identifiable: every register read-back returns 0; ST7789 is assumed (`SOT_CAP_PANEL`) and the owner saw the interface working | console `panel`; owner |
| Wi-Fi access point | starts, reports 192.168.4.1 | device status over the console; **not** confirmed from a second device (the development host did not see the network in one scan and did not join it) |

**Not verified:**

* that touches land exactly where pressed after the calibration above (the
  owner has not confirmed it yet), and the touch mapping of the capacitive
  board;
* correct colours and orientation in detail (the owner reported a working
  picture, not a colour check);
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
| Display backlight (PWM) | resistive: 27 (with the V3 motor bus), or 21 and 27 with `SOT_MOTOR_BUS=0` (`SOT_TFT_BACKLIGHT`, `SOT_TFT_BACKLIGHT2`) · capacitive: 27 |
| V3 motor bus (MCP23017) | SDA 21, SCL 22 at 400 kHz (`SOT_MOTOR_SDA`, `SOT_MOTOR_SCL`, `SOT_MOTOR_I2C_HZ`); resistive boards only |
| Touch XPT2046 (resistive, software SPI): CLK / MOSI / MISO / CS / IRQ | 25 / 32 / 39 / 33 / 36 |
| Touch GT911 (capacitive): SDA / SCL / RST / INT | 33 / 32 / 25 / 21 |
| microSD card (hardware SPI bus VSPI): CS / SCK / MISO / MOSI | 5 / 18 / 19 / 23 |
| RGB LED (unused, active low): R / G / B | 4 / 16 / 17 (V1 motor wiring plan: STEP_X / DIR_X / STEP_Y; V2 leaves the LED alone) |
| Light sensor (unused) | 34 |
| Speaker amplifier (unused) | 26 (V1 motor wiring plan: DIR_Y; V2 leaves the speaker alone) |
| BOOT button | 0 |

**Free for external hardware (resistive ESP32-2432S028R with the backlight on IO21):** IO22 and IO27 (connector CN1, also 3.3 V and
GND), IO35 (connector P3, input only, no pull-up). Everything else must be
taken from the LED or the serial port (the SD slot is in use). This is the main
constraint for the motor hardware decision
(`docs/HARDWARE_ABSTRACTION.md`). The firmware defines no motor pin.

On the development board IO27 is the backlight, so it is **not** free
there (IO21 may be instead — not checked). On the capacitive variant IO27
is the backlight and IO21 the touch interrupt, so neither is free; which pins its connectors offer depends on
the exact board model and must be read from the board before motor hardware
is planned.

**The motor wiring plan** (`hardware/electrical/`, ADR-000206) uses P3 for an
MCP23017 expander (IO21 SDA, IO22 SCL, IO35 interrupt) and four wires
soldered to the RGB LED (IO4, IO16, IO17) and the speaker input (IO26) for
the drivers' STEP and DIR. On the development board (backlight on IO27) this
needs the firmware to stop driving IO21 as a second backlight
(`SOT_TFT_BACKLIGHT`) first. The firmware uses none of these pins yet.

**V2 (proposed, `hardware/electrical/v2/`, ADR-000208)** replaces the soldered
taps, which the owner rejected. The CYD is wired only at its connectors: P1
for power, P3 IO21 SDA / IO22 SCL / GND for I2C, CN1 3.3 V. The audit in
`hardware/electrical/v2/pin_allocation.md` lists every GPIO and shows that no
output pin is left once I2C takes IO21 and IO22. STEP and DIR therefore come
from a motion controller on the same bus (a Raspberry Pi Pico, awaiting the
owner's approval), and the MCP23017 carries each driver's ENABLE and step
size. IO35 stays free. V2 was superseded before it was built.

**V3 (current, `hardware/electrical/v3/`, ADR-000209).** The owner decided
that every STEP and DIR comes from the MCP23017. The CYD keeps V2's
connector-only interface (P1 power, P3 IO21 SDA / IO22 SCL / GND at 400 kHz,
CN1 3.3 V) and drives no driver input. The firmware implements it:

* `board.h` `SOT_MOTOR_BUS` (default 1) starts the bus on IO21/IO22;
* it **stops driving IO21 as a backlight** on the resistive board;
* the "V3 hardware" machine profile drives the motors through the expander.

That IO21 is really free on the owner's board is still to be checked
(`i2cscan`, `hardware/electrical/v3/README.md` section 10).

## Build flags

Set in `platformio.ini` per environment, or added with `-D` for a board that
differs.

| Flag | Default | Meaning |
|---|---|---|
| `SOT_PANEL` | `1` | resistive board: `1` = ILI9341, `2` = ST7789 (environment `cyd-st7789`) |
| `SOT_CAP_PANEL` | `2` | capacitive board: `1` = ILI9341, `2` = ST7789 |
| `SOT_MOTOR_BUS` | `1` | V3: the MCP23017 motor bus on IO21/IO22 (resistive board; the backlight is then IO27 only). `0`: no motor output, and both backlight pins driven |
| `SOT_MOTOR_I2C_HZ` | `400000` | motor bus clock. The environment `cyd-i2c100` builds with `100000` for a bus whose edges are too slow for 400 kHz (`i2cdiag` shows `max_hz` and each line's rise time) |
| `SOT_CAP_PANEL_BGR`, `SOT_CAP_PANEL_INVERT` | `0` | capacitive board: colour order and inversion |
| `SOT_CAP_TOUCH_INVERT_X`, `SOT_CAP_TOUCH_INVERT_Y` | `0` | capacitive board: flip a touch axis (panel-native portrait frame) |
| `SOT_DISPLAY_ROTATION` | `270` | landscape orientation: `270` suits the Sketch-O-Tron case (USB end right, microSD edge toward the user); `90` turns the picture by 180°. The built-in touch directions follow automatically; a stored touch calibration made in the other orientation must be redone (`touchcal reset`) |
| `SOT_PANEL_BGR` | `1` | resistive board: colour order; set `0` if red and blue are swapped |
| `SOT_PANEL_INVERT` | `0` | resistive board: set `1` if colours are inverted |
| `SOT_PANEL_MIRROR_X`, `SOT_PANEL_MIRROR_Y` | `0` | mirror the picture |
| `SOT_TFT_SPI_HZ` | `40000000` | display SPI clock |
| `SOT_TFT_BACKLIGHT2` | `27` | resistive board: second backlight pin driven together with IO21; `-1` keeps IO27 free |
| `SOT_TOUCH_X_MIN/MAX`, `SOT_TOUCH_Y_MIN/MAX` | 150/3680, 220/3800 | resistive board: raw touch range mapped to 320 × 240 (measured on the development board) |
| `SOT_TOUCH_SWAP_XY` | `0` | resistive board: exchange the touch axes |
| `SOT_TOUCH_INVERT_X`, `SOT_TOUCH_INVERT_Y` | `1` | resistive board: reverse a touch axis |

Serial console helpers for bring-up: `panel` (register read-back, detected
variant, backlight pin and duty), `invert 0|1` (colour inversion until the
next restart), `bl <percent>` (backlight), `touchlog 0|1` (print raw touch
readings while pressed), `touchraw` (one reading), `touchspi` (does an
XPT2046 answer, and on which pins), `sd` (was a memory card found at
start-up, its size, whether it is mounted right now), `sd ls <dir>` (lists a directory of the store that holds
artwork and jobs), `touchscan` (I2C touch chips; on a
resistive board touch then needs a restart).

## Memory card

The firmware looks for a microSD card once, at start-up (boot line `card:`).

| At start-up | Artwork, jobs, job history | Settings, conversion profiles, scratch files of a conversion |
|---|---|---|
| A card that mounts (FAT) | on the card (`/art`, `/jobs`, `/cfg`) | internal flash |
| No card, or a card that cannot be mounted | internal flash, as before | internal flash |

* Nothing is copied, moved or deleted between the two stores. What was on
  the internal flash stays there and is used again when the device starts
  without a card; a card that is used for the first time gets the four
  sample pictures. A card is never formatted by the device, and other files
  on it are left alone.
* The card is only looked for at start-up: insert or remove it with the
  device switched off. If it is pulled out while the device runs, every
  operation on artwork and jobs fails with a message that names the memory
  card, the device keeps running (its settings are internal), and a drawing
  that was running ends as interrupted; it is never resumed. This behaviour
  is tested on the desktop; pulling the card out of the real board has not
  been tried.
* **Mounted on demand.** A mounted card costs heap: the FAT driver takes
  one block for its state and a 4 KB sector buffer for each file that may be
  open at once. With four such files that block was 22,792 B (board,
  `d9e9888`); since REQ-CHAT-20261205-018 there are three (about 4.5 KB less;
  the board figure is still to be taken), because every operation but a
  read stream opens and closes its file under the card's lock. The `sd`
  console command shows the most read streams that were open at once. With
  four files and the card always mounted and Wi-Fi on, 15 of the first 51 dense
  conversions failed for lack of memory. The card is therefore mounted by the
  first operation that needs it and unmounted again before a conversion
  starts and after 3 idle seconds, unless a file on it is still being read (a
  running drawing). Sizes shown in the status are cached, so asking for the
  status does not mount it. That is also why the scratch files of a
  conversion stay on the internal flash: a conversion then runs with the
  card unmounted and all of the heap. `docs/PERFORMANCE.md` has the
  measurements.
* The very first start with a 32 GB card took about 13 s (the free-space
  count of a large FAT); later starts take about 1 s.
* Writes are "write a temporary file, then rename". On the card (FAT) the
  rename is not atomic: a power cut in the wrong millisecond can lose the
  file that was being replaced. Leftover temporary files are removed at
  start-up, as on the internal flash.
* The touch controller of the resistive board is read by software SPI
  because the card has the second hardware SPI bus. Build flags:
  `SOT_SD_SPI_HZ` (default 20 MHz), `SOT_SD_MAX_FILES` (default 3).

## Touch calibration

The build flags above are the built-in calibration. On a resistive board it
can be replaced on the device: **Settings → Display → page 2 → Touch
calibration → Calibrate**. Four crosses near the corners are pressed and
held in turn; the new calibration is then tried out and stored only when
"Keep calibration" is pressed with it within 10 seconds — otherwise the
previous calibration returns, so a bad calibration cannot lock the screen.
Readings that do not form a rectangle are refused; without any touch the
procedure ends after 20 seconds. It is not offered while a drawing runs.

The result is stored in the settings (`display.touch_*`, `docs/API.md`). A
factory reset, or `touchcal reset` on the serial console, returns to the
built-in values; `touchcal` prints what is stored. A capacitive board shows
"Not needed on this display".

## Checking a board

1. `pio run -t upload`, then `pio device monitor`. The log must show
   `storage: LittleFS mounted` and `ready:`. Flashing restarts the board: on
   one that has been in use, run `firmware/devtool.py busy` first and flash
   only when it says idle (`docs/BUILD_AND_TEST.md`, "Firmware").
2. The screen should show the setup wizard ("Sketch-O-Tron", dark background,
   amber title). Upside down → the other value of `SOT_DISPLAY_ROTATION` (`90`). Mirrored →
   `SOT_PANEL_MIRROR_X/Y`. Wrong colours → `SOT_PANEL_BGR=0` or
   `SOT_PANEL_INVERT=1` (capacitive board: the `SOT_CAP_*` flags; `invert 1`
   on the console shows the effect at once). Nothing at all with the
   backlight on → the other panel controller (`cyd-st7789`, or
   `SOT_CAP_PANEL=1`). Backlight dark → check the variant in the start-up
   line.
3. Press "Next". If another control reacts, send `touchlog 1` on the
   console, touch the four corners and set the ranges and inversion flags
   from the printed values.

## Flash layout (ADR-000214)

`firmware/partitions.csv`, for the 4 MB flash:

| Partition | Offset | Size | Holds |
|---|---|---|---|
| nvs | 0x9000 | 20 KB | Wi-Fi driver data |
| phy_init | 0xE000 | 4 KB | radio calibration |
| factory (application) | 0x10000 | 0x280000 = 2,621,440 bytes | `firmware.bin` (2,059,376 bytes at e1ed747: 78.6 %, 562,064 bytes left) |
| littlefs | 0x290000 | 0x170000 = 1,507,328 bytes | settings (with the touch calibration and the machine profile), conversion profiles, the conversion's scratch files; artwork, jobs and history when no memory card is used |

Until ADR-000214 the application partition was 0x200000 and LittleFS
0x1F0000 at 0x210000. The densest conversion measured needs 160,670 bytes of
scratch storage; without a card the store holds about 40 pictures (each about
28 KB of LittleFS, more with its original file).

**The build checks the size.** `firmware/size_check.py` prints
`firmware.bin: N of 2621440 bytes ...` after every build; an image that does
not fit is deleted and the build fails with the excess. PlatformIO's own
"Flash:" line counts the ELF's sections, which are smaller than the image.

**Changing the table moves LittleFS, and moving it erases it.** The first
start under a new table cannot mount the old store and formats it: settings,
touch calibration, machine profile, profiles and internally stored pictures
are gone (pictures and jobs on the memory card are not touched). Move the
store with the full-flash backup that is taken before every flash; the
commands assume the board on `/dev/ttyUSB0`. Every `esptool` and upload step
restarts the board, the backup too, and a drawing that is interrupted is
never resumed: go on only when step 0 says idle (exit code 0;
`docs/BUILD_AND_TEST.md`, "Firmware").

```bash
python3 firmware/devtool.py busy      # 0. must say "idle": everything below restarts the board
E=~/.platformio/penv/bin/esptool
B=hardware/backup/cyd-board-$(date +%F)-before-<rev>-flash-4MB.bin
$E --chip esp32 --port /dev/ttyUSB0 --baud 460800 read-flash 0 0x400000 $B   # 1. backup (old table)
python3 firmware/flash_layout.py migrate $B tmp/littlefs-migrated.bin       # 2. new image; lists the files, checks them
~/.platformio/penv/bin/pio run -e cyd-i2c100 -t upload --upload-port /dev/ttyUSB0   # 3. new table + firmware
$E --chip esp32 --port /dev/ttyUSB0 --baud 460800 write-flash 0x290000 tmp/littlefs-migrated.bin   # 4. the store
python3 firmware/devtool.py boot      # 5. "storage: LittleFS mounted, N of 1507328 bytes used", N about as before
python3 firmware/devtool.py api GET /settings   # 6. machine profile, display.touch_*, network as in the backup
python3 firmware/devtool.py cmd touchcal
```

Step 2 needs mklittlefs (PlatformIO's `tool-mklittlefs` or the Arduino IDE's
esp32 tools; `--mklittlefs PATH` otherwise) and prints, as a fallback, one
`devtool.py api PUT /settings '<category>'` command per settings category.
If step 5 shows a nearly empty store, run those commands after the setup
wizard. Going back to an older firmware needs the same move the other way:
`flash_layout.py migrate <backup under the new table> <image> --partitions
<the old partitions.csv>`.

## Memory on this board (measured)

See `docs/PERFORMANCE.md`. In short: about 157 KB of heap is free with Wi-Fi
off and about 87 KB with the access point running, which is why the device
converts images at most 160 pixels wide (112 with Wi-Fi on). The drawing
path itself is not held in memory: it is written to a scratch file on the
internal flash, so its length is bounded by free storage, not by the heap.
