# Sketch-O-Tron — Performance and Device Measurements

Everything here was measured on 2026-11-23/24. Nothing is an estimate
unless it says so. The device memory minima, the limits table, the two
conversion tables and "Long drawings" were measured again on 2026-11-24
with the path written to scratch storage (REQ-CHAT-20261124-007); the
workflow run and the desktop tables are from the day before. Two machines:

* **Device**: one ESP32-2432S028R (ESP32, 4 MB flash, no PSRAM), firmware
  environment `cyd`, driven over its USB serial console with
  `firmware/devtool.py` (the console calls the same API as the browser).
  Motors are simulated; no motor hardware is connected.
* **Desktop**: x86-64 Linux, g++ 13.3, Release build.

What was **not** measured: anything visible on the physical display, real
touch input, the Wi-Fi link from a second device (so no browser upload
times against the board), and anything involving real motors.

## Firmware size

The larger application partition (ADR-000214, REQ-CHAT-20261205-018 step
2.0) was measured on 2026-12-05 with `pio run -e cyd-i2c100` in a private
build tree (`PLATFORMIO_BUILD_DIR`), on master (e1ed747, REQ-CHAT-20261205-020 included) and on the change.
The code did not change, so the image is the same size; only the partition
around it grew:

| Item | Value |
|---|---|
| Firmware image (`firmware.bin`) at e1ed747, old table | 2,059,376 bytes, 98.2 % of the 2,097,152-byte application partition (37,776 bytes left) |
| The same image, new table | 2,059,376 bytes, 78.6 % of the 2,621,440-byte application partition (562,064 bytes left) |
| LittleFS partition, new table | 1,507,328 bytes (was 2,031,616) |
| What PlatformIO's "Flash:" line said before | "47.5 % (used 1,992,374 bytes from 4,194,304 bytes)": the ELF's sections against the whole flash, not the image against its partition |
| What it says now | "76.0 % (used 1,992,374 bytes from 2,621,440 bytes)"; `firmware/size_check.py` prints the image's real figure after it |
| Size check, negative test | the same build against a 0x1F0000 application partition: PlatformIO's own check passed (98.1 %), `size_check.py` failed the build ("2059376 bytes, 27760 bytes more than ...") and deleted `firmware.bin` and `firmware.factory.bin` |
| Densest conversion's scratch storage (host, the device's limits) | 160,670 bytes (Sphere, vector + outline); `SOT_MEMLAB=1 sot_unit_tests memory_scratch_storage` |

SVG line drawings (REQ-CHAT-20261205-016) were measured on 2026-12-05 with
`pio run -e cyd-i2c100` (the board's build) on the change and on its parent
commit 673fa25 in a separate worktree:

| Item | Value |
|---|---|
| Firmware image (`firmware.bin`) with SVG line drawings | 2,056,512 bytes, 98.1 % of the 2,097,152-byte application partition (40,640 bytes left) |
| The same at the parent commit | 2,009,616 bytes: the SVG reader, the Lines look and SVG artworks add 46,896 bytes |
| Static RAM reported by `pio run` | 82,740 bytes (25.3 % of 327,680) |

V3's MCP23017 motor output (REQ-CHAT-20261129-002) was measured on
2026-11-29 with `pio run -e cyd` on its build:

| Item | Value |
|---|---|
| Firmware image (`firmware.bin`) with the V3 motor output | 1,951,440 bytes, 93.1 % of the 2,097,152-byte application partition (145,712 bytes left) |
| The simple-mode build before it | 1,921,520 bytes: V3 adds 29,920 bytes |
| Static RAM reported by `pio run` | 82,676 bytes (25.2 % of 327,680), +2,752 (the 256-event step ring is 2 KB) |

The simple (kiosk) mode (REQ-CHAT-20261128-004) was measured on 2026-11-28
with `pio run` on its final build and on its parent commit, in a separate
worktree:

| Item | Value |
|---|---|
| Firmware image (`firmware.bin`) with the simple mode | 1,921,520 bytes, 91.6 % of the 2,097,152-byte application partition (175,632 bytes left) |
| The same at the parent commit | 1,885,216 bytes: the simple mode adds 36,304 bytes |
| Static RAM reported by `pio run` | 79,924 bytes (24.4 % of 327,680) |
| LVGL pool peak, simulator on a 64-bit host | full-mode screens 37,920 bytes, simple-mode session 37,280 bytes (`sketch-o-tron-sim screenshots`) |

### The simple mode on the device (2026-11-28)

The owner's board (ILI9341, resistive, microSD card mounted, simulated motor
driver) runs the final build. The measurements were made through the serial
console only: `firmware/kiosk_check.py` drives the touchscreen with `tap` and
`hold` and reads `where`, `heap`, `lvmem` and the API.
* The times are the device's own `convert_ms` and `path_ms` from
  GET /workspace.
* "Tap to preview" is the wall time from the tap command to the end of the
  processing, polled over the serial line every 150 ms.

| Item | Value |
|---|---|
| Boot | `storage: LittleFS mounted`, `ready:`; starts on `kiosk_picture`; free heap 127 KB after start (card mounted, Wi-Fi off) |
| LVGL pool | 26.6 KB total; peak 13,884 bytes over every simple-mode screen, 24 looks, a drawing and the dialogs |
| Stability | on the fixed build: 2 full runs of `kiosk_check.py` and 2 shorter runs, over 90 previews, 4 drawings (2 completed, 2 stopped), 5 round trips Picture → Style → Draw and back per run: no restart, no crash line; free heap the same before and after the round trips |
| Drawing, simulated motors | Line art from the simple mode: estimate 73 s, drawn in 70 s; pause, resume, Draw again with Return to start, confirmed stop |
| Upload screen | the access point starts and the screen shows its real name and address (`Sketch-O-Tron`, `http://192.168.4.1`); Cancel, and leaving by the gear, switch it off (checked in the status) |
| Unlock gear | a short tap does nothing; held 2.4 s it asks; Open goes to full mode; "Simple mode" comes back |

Preview time of each look, Sphere sample. Look values are each look's start
values.

| Look | 160 px: convert / path ms | movements | tap to preview | 112 px: convert / path ms | movements | tap to preview |
|---|---:|---:|---:|---:|---:|---:|
| Photo | 417 / 1,698 | 6,902 | 2.7 s | 288 / 636 | 3,453 | 1.3 s |
| Pattern | 410 / 1,742 | 6,864 | 2.7 s | 284 / 671 | 3,515 | 1.3 s |
| Halftone | 415 / 438 | 2,190 | 1.2 s | 287 / 265 | 1,150 | 1.1 s |
| One line | 881 / 648 | 1,129 | 1.9 s | 531 / 317 | 547 | 1.3 s |
| Crosshatch | 410 / 1,136 | 723 | 1.9 s | 281 / 766 | 458 | 1.4 s |
| Line art | 500 / 70 | 90 | 0.9 s | 333 / 29 | 79 | 0.7 s |
| Sketch | 500 / 578 | 665 | 1.6 s | 333 / 338 | 416 | 1.2 s |
| Outline + shading | 403 / 948 | 1,874 | 1.7 s | 281 / 694 | 1,101 | 1.3 s |

* **Detail level.** The board converts at 160 px only until the access point
  has been on once. Free heap after Wi-Fi is switched off again stays
  below the 110 KB low-memory threshold (91 KB measured, with the card
  mounted), so conversions run at 112 px until the next restart. The Detail
  control then makes no difference, and the Style screen says "Less detail:
  memory is low."
* **One line, Points** at 160 px: Few 595, Normal 1,129, Many 1,248
  movements. On the device Many differs from Normal; under the simulator's
  fixed memory budget it does not.
* **Lowest free heap**, from boot and during conversions:
  * 11.8 KB with Wi-Fi on;
  * 8.6 KB while One line's stipple stage was running (it sizes its working
    memory from what is free).

  These are the pipeline's figures, as in full mode, for the same order as
  the earlier worst case with card and Wi-Fi (8.7 KB). The simple-mode
  screens themselves do not move the low point.
* **Found and fixed on the device.** The first build overflowed the loop
  task's stack (`Stack canary watchpoint triggered (loopTask)`, decoded with
  `addr2line`). The first use of the look table built all eight looks, and
  then all nine presets, as initializer lists on the stack, deep inside a
  screen. Both tables are now built one entry at a time, and the look table
  is built when the UI starts. The simulator cannot show this: desktop
  stacks are far larger.

The figures below this paragraph were measured earlier (2026-11-25) and are
kept as they were:

| Item | Value |
|---|---|
| Firmware image (`firmware.bin`) | 1,820,192 bytes, 87 % of the 2,097,152-byte application partition |
| Code + read-only data / initialized data / zero-initialized data | 1,450,403 / 346,067 / 53,202 bytes |
| Static RAM (data + bss) | about 78 KB |
| Browser interface embedded in the image | 3 files, 38 KB uncompressed (stored gzip-compressed) |
| LittleFS partition | 2,031,616 bytes usable; a factory-fresh store with the four samples uses about 160 KB |

## V3 motion output (MCP23017)

How the step pulses that go through the MCP23017 behave
(REQ-CHAT-20261129-002, ADR-000209, SOT-MOT-008). The kinds of result are
kept apart: theoretical, simulated, measured on the CYD (device timestamps),
and measured at the A4988 inputs. The device-timestamped results exist since
2026-12-02, on the owner's board with its bus at 100 kHz. There are no
logic-analyzer or motor measurements yet.

**Correction, 2026-12-02 (REQ-CHAT-20261202-004).** A step write is now
[GPIOA, rise, OLATB value, fall], one byte longer than the first design's
[OLATA, rise, fall]. In byte mode with BANK = 0 the MCP23017's address pointer
toggles between OLATA and OLATB (datasheet DS20001952C, 3.2.1); ADR-000209,
"Correction", has the details. The figures below are for the corrected write,
and the simulation was rerun.

### Theoretical (bus arithmetic)

400 kHz I2C, so the SCL period is 2.5 µs. A byte takes 9 periods (8 data bits
plus ACK), plus one period each for START and STOP.

| Transaction | Bytes incl. address | Periods | Bus time |
|---|---|---|---|
| Step pulse, one write [GPIOA, rise, OLATB value, fall] | 5 | 47 | 117.5 µs |
| Direction or enable write | 3 | 29 | 72.5 µs |
| One-register read (the 20 ms alive check) | 4 (with repeated START) | 39 | 97.5 µs |

* **STEP high:** two bytes, 45 µs. The A4988 needs 1 µs.
* **Theoretical maximum:** 8,511 pulse writes per second on a saturated bus
  with no software time.
* **With the model's 30 µs of software per transaction:** 148 µs per write,
  6,757 writes/s.
* **At 100 kHz (the owner's board for now):** SCL period 10 µs. A pulse
  write is 470 µs of bus time and STEP is high for 180 µs: at most 2,128
  writes/s with no software time.
* Simultaneous X and Y steps share one write. Independent edges need one
  write each.

Bus utilization at the owner's test rates (400 kHz, 148 µs per write):

| Rate per axis | Together (1 write per step) | Independent (2 writes) |
|---:|---:|---:|
| 250 steps/s | 3.7 % | 7.4 % |
| 500 | 7.4 % | 14.8 % |
| 1,000 | 14.8 % | 29.6 % |
| 1,500 | 22.2 % | 44.4 % |
| 2,000 | 29.6 % | 59.2 % |
| 3,000 | 44.4 % | 88.8 % |

### Simulated (firmware simulation on the modeled bus)

How these results were produced:

* The real backend code (`McpMotionOutput`, `StepExecutor`,
  `McpStepperDriver`) and the unchanged `MotionEngine` run against the
  register model (`McpRegisterModel`).
* The model's transactions take the modeled time on a virtual clock.
* The command was
  `build/debug/sketch-o-tron-sim motionbus --out DIR --speed S --rate R [--overhead US]`,
  run on 2026-12-02 with the corrected step write (400 kHz).
* Each run covers every look at its start values on the four samples: 32
  drawings, planned with the device's resource limits.

| Drawing speed | Step-event limit | Peak rate (100 ms) | Peak bus | Worst lateness | Lost steps | Over budget (peak bus > 50 %) |
|---|---|---:|---:|---:|---:|---:|
| 90 units/s (the default, 360 steps/s) | 1,000 | 360 /s | 5.5 % | 148 µs | 0 | 0 of 32 |
| 120 units/s (the maximum, 480 steps/s) | 1,000 | 480 /s | 7.3 % | 148 µs | 0 | 0 of 32 |
| 250 units/s (1,000 steps/s) | 1,000 | 1,000 /s | 15.0 % | 148 µs | 0 | 0 of 32 |
| 500 units/s | 3,000 | 1,880 /s | 27.9 % | 148 µs | 0 | 0 of 32 |
| 750 units/s | 3,000 | 1,880 /s | 27.9 % | 148 µs | 0 | 0 of 32 |
| 500 units/s, 100 µs overhead | 3,000 | 1,870 /s | 40.9 % | 218 µs | 0 | 0 of 32 |

* Above about 1,900 steps/s the planner's acceleration limits on these
  paths, not the bus, keep the rate down.
* The worst lateness is the time of one write: 148 µs, or 218 µs with
  100 µs of overhead. It occurs when a write is still running at the next
  deadline. Before a fix made during this work
  (DIR writes now scheduled ahead of their pulse, and lag repaid even for
  sparse events), lateness reached 4 ms on the raster looks.

The unit and integration tests (`mcp_*`, `executor_*`, `mcp_motion_*`)
check on the same model that:

* every edge reaches the pins once;
* a pulse is high for 45 µs (two bytes at 400 kHz);
* the step write never reaches IODIR, even on a chip reset back to
  sequential mode;
* DIR changes only between pulses, with setup and hold;
* ENABLE goes low before the first edge and high after the last;
* the spacing never falls below the planned interval minus 10 % after a
  stall;
* a whole drawing job through `Application` ends with the pin count equal to
  the engine's position.

### Measured on the CYD (device timestamps), 100 kHz, 2026-12-02

`mcptest <rate> <seconds> xy|alt [model]` (console) and
`firmware/mcp_check.py` take timestamps on the CYD before and after each
I2C transaction. They report:

* the interval (mean, min, max, peak-to-peak, standard deviation);
* the lateness against the deadline;
* the transaction time;
* lost steps;
* the X/Y offset.

They run at 250, 500, 1,000, 1,500, 2,000 and 3,000 events/s, under these
conditions:

* idle;
* display and touch activity;
* Wi-Fi off;
* Wi-Fi on.

With `--model` they measure the scheduling on a board without the chip.

**Run on 2026-12-02** on the owner's board (REQ-CHAT-20261202-004):

* **Setup:**
  * firmware environment `cyd-i2c100`, the motor bus at 100 kHz, the
    corrected step write;
  * the real MCP23017;
  * the drivers disabled (ENABLE high), the 12 V off, no motors.
* **Command:** `firmware/mcp_check.py`, 3 s per run, 48 runs. 45 results were
  read. The other 3 (display condition, xy 250 and 500, alt 250) were lost:
  the screen and tap commands sent during a run clear the serial input. The
  data is `tmp/mcp_check_100k_20261202.tsv` (not committed).

Results:

* **Up to 1,000 writes/s, on time in every condition:**
  * xy at 250, 500 and 1,000 events/s; alt at 250 and 500 per axis;
  * idle, display and touch, Wi-Fi off, Wi-Fi on;
  * the mean interval equals the requested one;
  * worst lateness 540 µs;
  * interval standard deviation at most 31 µs, peak to peak at most 841 µs;
  * bus busy at most 76 %.
* **Above that, the bus saturates:**
  * about 1,470 writes/s at most (681 µs per write: 470 µs of bus time plus
    about 150 µs in the ESP-IDF driver);
  * the executor then stretches the timeline (lag up to 9 s at 3,000 events/s
    alt) instead of dropping steps.
* **No step was lost** and no fault occurred in any of the 45 runs.
* **Transaction time:** mean 619–798 µs per transaction, worst 1,255 µs.

These are CYD timestamps around each transaction, not edges at the A4988.

### Measured with motors, 100 kHz, 2026-12-02 and 2026-12-03

Firmware `cyd-i2c100`, the real MCP23017 and A4988s, half step, 12 V. The
numbers come from the CYD's own counters (`mcp`: steps sent, lost steps,
lateness, lag) and from `GET /position`, read over the serial console
(REQ-AUTO-20261203-001). The firmware cannot see a mechanical skip; that was
judged by eye. The current limits (VREF) were not measured.

* **Free-running, the mechanism off the Etch A Sketch (2026-12-02):** jogs of
  ±200 units on X, Y and diagonals at 4 steps per unit.
  * 5, 25, 50 and 100 % of 120 units/s (up to 480 events/s): every step sent,
    no lost step, no fault, lateness at most 3.5 ms. Both motors moved back
    and forth.
  * 180 units/s (720 events/s): every step, but the executor's lag reached
    54 ms.
  * 250 units/s (1,000 events/s, the provisional limit): every step, lag
    93–108 ms, also with no serial polling during the move. Not diagnosed;
    it matches the motion engine's 100 ms catch-up cap. It stretches the
    move, and no step is lost.
* **On the Etch A Sketch (2026-12-03), after the calibration below:**
  * Rectangle traces of the whole area at 50 % (60 units/s, 240 events/s):
    2,352 and 1,784 half-steps per side, the counts exact, no lost step,
    lateness at most 4.0 ms.
  * A 40 mm circle built from 72 separate jogs drew **in pulses**: each jog
    is its own move that starts and stops, and the script waited for idle
    between them. Jogs are not a way to draw.
  * A 35 mm circle drawn as a **drawing job** (63 points: a straight approach
    from the origin, then 58 segments; built by a scratch script and imported
    with the console's `api POST /jobs/import`): the whole job in 10.9 s, the
    circle in about 6.5 s at about 66 units/s, the motion never idle between
    segments, no lost step, lateness at most 4.0 ms.
* **Not measured:** backlash (the owner judges it below 1 mm, smaller than
  the pen tip), the millimetres per unit, the circle's real diameter,
  sustained runs with Wi-Fi on, and the A4988 inputs on a logic analyzer.

### Calibration of the owner's machine, 2026-12-03

Stored in the machine profile on the device (not in this repository; a
factory reset clears it):

| Setting | Value | Why |
|---|---|---|
| `swap_xy` | true | motor X turns the vertical knob, motor Y the horizontal one (REQ-CHAT-20261203-001) |
| `invert_x` / `invert_y` | true / false | motor Y forward moves the stylus left; motor X forward moves it down |
| `steps_per_unit_x` / `_y` | 4 / 4 | one unit is 4 half-steps on both axes, so drawings keep their proportions. About 0.255 mm if a knob turn moves the stylus 32 mm (502.6 half-steps per knob turn with the 49/39 gears); not measured |
| origin | the top-left corner of the screen | set by the user before each drawing |
| `travel_max_x` / `_y`, `draw_width` / `_height` | 559 / 388 | re-measured on 2026-12-05: the bottom-right corner, reached with the touchscreen arrows from that origin as far as the stylus goes without straining (2,236 × 1,552 half-steps); about 143 × 99 mm by the estimate above. Until then 588 / 446, which ran past the right and bottom edges (below) |
| `margin` | 20 | about 5 mm kept clear at every edge (REQ-CHAT-20261204-001, REQ-CHAT-20261205-001) |
| `calibrated` | true | |

A first guess of the corner (574 × 442, less a 4-unit margin) stopped short
of both edges; the owner drove the stylus to the real edges, and the trace at
588 × 446 replaced it.

### Box traces after the knob-gear reprint, 2026-12-05

The drawings of 2026-12-04 came out badly because the knob gears slipped on
the knobs (REQ-CHAT-20261204-002). With the reprinted gears fitted, a
rectangle was traced from the origin and back as a job at the Fastest quality
(`tmp/outline_test.py`, imported over the serial console; the counts and the
lateness come from the console's `mcp` before and after each trace, the
verdict from the owner looking at the toy):

| Rectangle | Speed, units/s | Time, s | Half-steps X / Y | Lost | Max. lateness | Owner's verdict |
|---|---:|---:|---|---:|---:|---|
| whole area, 588 × 446 | 30 | 69.7 | 3,568 / 4,704 (exact) | 0 | 1.1 ms | closes |
| whole area, 588 × 446 | 90 | 24.3 | 3,568 / 4,704 (exact) | 0 | 1.9 ms | closes |
| whole area, 588 × 446 | 150 | 15.6 | 3,568 / 4,704 (exact) | 0 | 18.6 ms | the last side (the left edge, upwards, motor X) ends about 5 mm short |
| inside the margin, 20 units in from the 559 × 388 area | 120 | 16.9 | 2,944 / 4,312 (exact) | 0 | not separated (the counter keeps its maximum since boot) | "fast and accurate" |

* The firmware issued every step in every trace, so the 5 mm at 150 units/s
  were lost between the motor and the stylus. The owner also saw that the
  whole-area rectangle ran past the screen's edges: the bottom-right corner
  was then measured at 559 × 388 (29 and 58 units inside the stored area),
  and the area set to it. Running along and past the edges adds friction;
  the owner's conclusion is that every drawing keeps to the area inside the
  margin.
* 150 units/s is above the configured maximum (120); the script raises the
  maximum for that trace only.
* Not separated: whether the 18.6 ms gap in the step train at 150 units/s, or
  the friction at the edges, made motor X lose the steps.

### Machine tests: aspect ratio, repeatability, speed (SOT-MOT-009)

A circle drawn as a job on 2026-12-03 came out oval: the scale is not the same
on both axes, although both are set to 4 half-steps per unit. Three test
drawings measure this by eye, without a ruler. The device generates them for
the current drawing area (`POST /jobs/pattern`), inside the machine's margin
since REQ-CHAT-20261205-002. Each starts and ends at the origin with the same
corner mark, so lost steps show as a doubled mark.

| Test | What is drawn | What to look for | What it gives |
|---|---|---|---|
| `aspect` | five circles side by side, height/width 0.90, 0.95, **1.00**, 1.05, 1.10 (the default step, 0.05); the middle one, with a tick below it, is the current setting | the roundest circle | Y steps per unit × that circle's ratio. The script can apply it, rescale the Y travel and drawing height so they cover the same distance, and set the origin again where it was. Then repeat with half the step |
| `repeat` | an eight-spoke star, each spoke out and back, 3 rounds | single spokes and a sharp centre; one corner mark | doubled spokes show backlash or slip |
| `speed` | a square with its circle, one per speed, left to right (default 60, 90, 120, 180, 240 units/s) | a closed, clean shape; one corner mark after each | the highest speed that draws cleanly. The ladder stops at the first doubled mark, because the counted position no longer matches the stylus |

How to run them (the board on USB; the script connects without restarting
it, and asks for the origin at the top-left corner when none is set):

```bash
~/.platformio/penv/bin/python firmware/machine_test.py                     # all three
~/.platformio/penv/bin/python firmware/machine_test.py --tests aspect --step 0.025
~/.platformio/penv/bin/python firmware/machine_test.py --tests speed --speeds 90,120,150,180
```

Every run is appended to `docs/measurements/machine_tests.tsv`. That is one
line per drawing with tab-separated columns:
* `time`, `link`, `build` (the repository commit the runner ran from), `test`
  and `params`;
* `machine` and `motion`: the settings the drawing ran with;
* `result`: the device's own report, including the step counters, `lost`,
  `late_max_us` and `lag_max_us` on the board (the last two are maxima since
  start-up);
* `verdict`: the owner's answers, plus any correction applied.

Speeds are units per second at the Fastest quality, so the default speed is
the cruise speed. Results go into this document with the date and the line of
the record they come from.

**No machine test has been run on the board yet.** The runner was checked
against the simulator (REQ-CHAT-20261203-004).

### Measured at the A4988 inputs (logic analyzer): not yet

This needs step 10 of `hardware/electrical/v3/README.md` section 10.

### Operational limit

**Provisional: 1,000 step events per second**
(`McpStepperDriver::Config::maxStepRate`), which the motion engine never
exceeds. It comes from the model: 14.8 % of the bus at 400 kHz, 29.6 % if
both axes stepped independently. The default drawing speed asks for at most
480. On the owner's board at 100 kHz the measured bus load at that limit is
about 70 %.

* **Maximum tested rate:** 1,000 events/s with both axes in each write, at
  100 kHz on the CYD (device timestamps, no motors).
* **Recommended continuous rate:** not established. Motors ran at up to
  1,000 events/s free-running with no lost step. Above about 720 events/s the
  executor lagged by up to about 100 ms (not diagnosed). On the Etch A Sketch,
  runs so far reached 240–265 events/s.
* **Maximum tested independent X/Y rate:** 500 per axis (1,000 writes/s) at
  100 kHz.
* **Worst measured jitter at those rates:** interval standard deviation
  31 µs, lateness 540 µs (Wi-Fi on). These are device timestamps.

The limit is replaced only by a measured one: the highest rate with no lost
pulse and bounded jitter under Wi-Fi and display load, less a margin.

Since REQ-CHAT-20261129-005 the drivers are wired for half step: an event is
one half step. At the provisional limit the stylus would move about
60-68 mm/s. That is an estimate: it assumes a 1.8 degree motor, the 49/39
gears and about 30-34 mm per knob turn, all unverified. The bus figures above
are per event and do not change.

## Memory on the device

How to read a board figure called "lowest free heap", `min` or `min free`
in this section and the ones after it: it is not free memory read at one
moment. The device's heap is several regions, each keeps its own lowest
point, and the figure is those added up over a period
(REQ-CHAT-20261206-013; measured below under "What the lowest free heap
is"). Free memory was never below such a figure in its period; it was not
necessarily ever that low. The figures of the host's model are those of one
heap and are what they say.

### The scratch arena on a model of the device heap (REQ-CHAT-20261205-017)

Host figures, not board figures: `SOT_MEMLAB=1 build/req017-debug/sot_unit_tests
memory_` on 2026-12-05 (Linux x86-64, Debug build). The tests replace `malloc`
with a model of the device heap (`tests/support/test_main.cpp`: ESP-IDF's TLSF
with 16 second-level classes, the board's five DRAM regions, the memory card's
mount of one 22,792-byte block, a 12 KB processing stack and the other tasks'
allocations calibrated to the board's drift), fill it to the board's idle figure
(80 KB free, largest block 77,824) and run the board's sequences with the
embedded limits. "Before" is the code of 3689524 on the same model.

| Sequence | Before | After (ADR-000218) |
|---|---|---|
| Lines, then the other looks in any order, 12 runs | Lines Tier 3; Landscape failed "Not enough memory to trace outlines"; raster at 112 px | Lines Tier 1 every time; Pattern and Crosshatch at 112 px; all ok |
| Lines, every profile, Lines | Lines Tier 3 | all ok; Lines Tier 1 first and last |
| After a Wi-Fi cycle (free in pieces of 26,612 B) | - | Lines Tier 1 twice; Pattern and Crosshatch at 160 px; the 160 x 160 picture read at 159 px |
| An SVG drawing (30,000 points, 60 paths) after a fresh boot | - | ok, path 13,284 B written to its scratch file; the heap back to 81.5 KB free afterwards |
| Least free heap while Lines runs at Tier 1 | (board: 4.8-7.7 KB) | 9.7-11.6 KB |
| Free / largest block after the sequence | 48-76 KB / 36.8-65.5 KB | 74.3-78.4 KB / 57.3-65.5 KB (34.8 KB right after Halftone Portrait, a full-mode profile) |
| Memory card mounts after each conversion | - | every time |

The board's figures will replace these (steps in the commit message of
REQ-CHAT-20261205-017).

### The access point's share, the import and the decoder on the model (2026-12-06)

Host figures, not board figures, the same model and build kind (`SOT_MEMLAB=1
sot_unit_tests memory_with_the_access_point memory_a_phone image_baseline`).
With the access point on a conversion leaves the network 8 KB more of the
heap (`kWifiHeapKeep`, after the board went down to 2,564 bytes free during a
line drawing with it on). Lines, Pattern, Lines from the same heap:

| Idle free (model) | Access point | Lines | Pattern | Lines again |
|---|---|---|---|---|
| 80 KB | off | Tier 1, lowest free 9,908 | 112 px, 15,920 | Tier 1, 9,600 |
| 80 KB | on | Tier 1, 14,084 | 112 px, 18,176 | Tier 3, 17,428 |
| 64 KB | off | Tier 3, 5,392 | 112 px, 13,560 | Tier 3, 8,072 |
| 64 KB | on | Tier 4, 14,828 | 112 px, 14,440 | Tier 4, 13,916 |

In every run the conversion's task left nothing allocated ("left by the
task" 0); the largest block after the first conversion is still below the
idle one (77,824 to 63,488 at 80 KB, access point off) because of the
model's simulated other tasks, a ring of 24 small blocks they allocate during
the conversion (calibrated to the board's drift), which land in the arena's
block. Whether the board has such blocks, and whose they are, `heapmap`
shows.

A 160 x 120 JPEG of 10,284 bytes uploaded with the access point on and a
memory card (its mount: one 22,792-byte block): through the internal store it
imports with 52 KB free (lowest free 12,892) and 48 KB free (8,844);
written directly it fails at both ("Not enough memory to import this image",
"The memory card could not be mounted").

Baseline JPEGs through TJpgDec, the heap the decode takes (the picture, its
5 KB work area, 16 bytes per block counted): 30,736 B at 160 x 160 at 4:4:4
and 4:2:0 (stb_image: 121,240 B and 82,840 B), 24,336 B at 160 x 120 4:2:0,
21,000 B at 157 x 101; the picture differs from stb_image's luma by 0.48 to
0.51 levels on average, 1 at most. A JPEG's header is now read without
stb_image's 18,568-byte decoder state.

### After the board run of 3d4bf56, on the model (host, 2026-12-06)

Host figures, not board figures: the heap model of `tests/support` (TLSF
class rounding as on the board, the largest block reported as the largest
request that succeeds), firmware tree 214c9e0 plus this change,
`SOT_MEMLAB=1 SOT_MEMLAB_ORDER=... sot_unit_tests memory_lab_runs`
(`docs/BUILD_AND_TEST.md`). Twelve looks in a row on a 160 x 160 picture
(Lines, Pattern, Crosshatch, Lines, Crosshatch, Pattern, Lines, Lines,
Pattern, Pattern, Crosshatch, Lines), the Style screen's 20 KB preview held:

| Idle free | Access point | Lines' tiers, in order | Lowest free, Lines | Lowest free, the others | Failed |
|---|---|---|---:|---:|---|
| 88 KB | off | 1 1 1 1 1 | 15,512 | 20,712 | none |
| 88 KB | on | 1 1 3 3 3 | 15,888 | 20,996 | none |
| 80 KB | off | 1 1 1 1 1 | 7,992 | 8,608 | none |
| 80 KB | on | 1 3 3 3 3 | 9,756 | 13,568 | none |
| 72 KB | off | 3 4 3 3 4 | 7,960 | 17,424 | none |
| 72 KB | on | 3 4 3 3 3 | 11,936 | 18,496 | none |
| 64 KB | off | 3 4 4 4 4 | 5,052 | 10,324 | none |
| 64 KB | on | 4 4 5 5 5 | 12,516 | 14,416 | none |
| 56 KB | off | 4 5 5 5 5 | 5,244 | 8,020 | none |
| 56 KB | on | 5 5 5 5 (–) | 11,276 | 8,060 | the 12th: largest block 18,424 |

With the line arena's 14 KB keep alone (no `kOthersHeapKeep`), on the same
tree, a Tier 1 line drawing at 72 KB went down to 1,532 bytes free; with a
least arena of 24 KB (and 23 KB), after a few conversions at 64 and 56 KB a
Lines failed when the largest block was a 23 or 22.5 KB class (TLSF lends
23,544 or 22,520 bytes of it). The last row is
the limit of the model: at 56 KB with the access point on, the simulated
other tasks' small blocks have cut the largest block below the 18,240-byte
canvas plus the stages' least by the twelfth conversion. The board has
about 75 KB free with the access point on and no picture held (48,196 plus
the picture's 26,624, `tmp/memtest/apmap-3d4bf56.log`), which is the 72 KB
row.

The board's heap after an access point cycle (`carve:21492/15360/12288/
11780/8192/4864/3796/2812/2048/1536`, idle 84 KB, after one Lines): Lines,
Pattern, Lines, Crosshatch, Lines all succeed, Lines at Tier 5, the lowest
free heap of any of them 27,444 or more, with the access point off and on;
on 3d4bf56 the board failed the first Lines there.

The phone's upload (a 160 x 120 JPEG of 10,284 bytes, the access point on,
a memory card): decoded in bands into the internal store it imports with
52 KB free (lowest free 7,236) and 48 KB free (7,140); TJpgDec in bands
holds 7,696 bytes at most for it (one band of 16 rows and the 5 KB work
area), against 24,336 for the whole decode. The Picture screen's read of a
stored picture into the preview buffer holds 112 bytes beside it for a
160 x 107 picture (copied) and 6,008 for a 160 x 160 one (reduced). (112
since REQ-CHAT-20261206-017, with the store's root as long as the board's
mount point; the 168 recorded here before had the test's scratch directory
in it, see "The host-budget cases without the host's directory" below.)

Heap figures are for memory that `malloc`/`new` can actually use
(`MALLOC_CAP_8BIT`); the larger numbers printed by the boot line include a
32-bit-only region.

Since REQ-CHAT-20261205-018 step 2.1 the firmware also reports internal RAM,
failed allocations, every task's stack high-water mark, the conversion
task's, the lowest free heap of each conversion stage and the motion queue's
low-water mark (console `heap` and `tasks`, `GET /diagnostics` `runtime` and
`motion`; `docs/BUILD_AND_TEST.md`). The baseline with these figures has not
been measured on the board yet; the tables below are older measurements.

| Situation | Free heap | Largest block |
|---|---:|---:|
| After start-up, Wi-Fi off, main screen | 178 KB | 110 KB |
| After start-up, access point on | 108 KB | 94 KB |
| While drawing (simulated motors), Wi-Fi off | 146 KB | 94 KB |
| Lowest during the conversion benchmark, Wi-Fi off | 53.2 KB | — |
| Lowest during the conversion benchmark, Wi-Fi on | 28.5 KB | — |
| Lowest during the dense sweep (below), Wi-Fi off | 17.2 KB | — |
| Lowest during the dense sweep (below), Wi-Fi on | 14.2 KB | — |
| After a large conversion with Wi-Fi on (results held for preview) | 64 KB | 30 KB |

### After the board run of 44e3399, on the model (host, 2026-12-06)

The board (44e3399, env cyd-i2c100, `tmp/memtest/quick-44e3399.log`,
`upload-44e3399.log`, `apmap-44e3399.log`) confirmed Lines at Tier 1 with
the Wi-Fi off in every order (free 106,996 and largest 61,428 bytes after
each conversion, lowest free 14,100) and left two points open: the lowest
free heap during Lines with the access point on was 3,208-3,628 bytes, and
after conversions with the access point on, switching it off left the
largest block at 29,684 bytes (18,420 after the phone upload's Lines), the
next Lines reading its picture at 129 x 86 px.

The model now simulates both (`docs/BUILD_AND_TEST.md`): with the access
point on the conversion's task runner takes the radio's frames (five 1,600
byte blocks, renewed), which brings the first Lines with the access point
on at 74 to 78 KB idle to 3.5-3.7 KB free on 44e3399 (board 3,208-3,628;
1.3 KB at 80-82 KB, where Tier 1 was just possible); `apon`/`apoff` add the access point's own
memory (16 KB kept from its first start, 37 KB given back when it goes off)
and the Picture screen's buffer given up and made again. Host figures, not
board figures; firmware tree 44e3399 (Willow's line route of 214c9e0) with
this change, `SOT_MEMLAB=1 ... sot_unit_tests memory_lab_runs`.

Lines, Pattern, Lines with the access point on (`SOT_MEMLAB_WIFI=1`): the
two line drawings' tiers and lowest free heap, 44e3399 and now
(`kRadioHeapKeep` 2 KB, `kWideHeapKeep` 6 KB):

| Idle free | 44e3399 | Now |
|---|---|---|
| 74 KB | Tier 3 / 3.5 KB, Tier 3 / 5.8 KB | Tier 3 / 5.6 KB, Tier 3 / 5.5 KB |
| 76 KB | Tier 3 / 3.7 KB, Tier 3 / 6.9 KB | Tier 3 / 5.5 KB, Tier 3 / 7.8 KB |
| 78 KB | Tier 3 / 3.5 KB, Tier 3 / 7.0 KB | Tier 3 / 5.7 KB, Tier 3 / 9.0 KB |
| 80 KB | Tier 1 / 1.3 KB, Tier 3 / 7.4 KB | Tier 3 / 5.5 KB, Tier 3 / 8.1 KB |
| 82 KB | Tier 1 / 1.3 KB, Tier 3 / 7.2 KB | Tier 3 / 9.7 KB, Tier 3 / 9.2 KB |
| 84 KB | Tier 1 / 3.6 KB, Tier 1 / 5.2 KB | Tier 3 / 11.7 KB, Tier 3 / 9.1 KB |
| 86 KB | Tier 1 / 5.6 KB, Tier 1 / 5.2 KB | Tier 3 / 13.7 KB, Tier 3 / 13.2 KB |
| 88 KB | Tier 1 / 7.6 KB, Tier 1 / 7.5 KB | Tier 1 / 9.4 KB, Tier 3 / 15.4 KB |
| 90 KB | Tier 1 / 9.6 KB, Tier 1 / 9.5 KB | Tier 1 / 9.4 KB, Tier 3 / 16.1 KB |
| 92 KB | Tier 1 / 11.7 KB, Tier 1 / 11.5 KB | Tier 1 / 11.7 KB, Tier 1 / 13.2 KB |

Twelve looks in a row (the sequence of the section below): with the Wi-Fi
off every row is the same as on 44e3399 on this model; with it on, Lines'
tiers and the least free of any Lines:

| Idle free | 44e3399 | Now |
|---|---|---|
| 88 KB | 1 1 1 1 1, 6,672 | 1 3 3 3 3, 9,592 |
| 80 KB | 1 3 3 3 3, 1,368 | 3 3 3 3 3, 5,604 |
| 72 KB | 3 4 3 3 3, 4,372 | 3 4 4 4 4, 5,764 |
| 64 KB | 4 4 4 4 4, 4,368 | 4 5 5 5 5, 5,304 |

The lowest point is 5.3 KB or more in every row, not the 8 KB comfort line:
at 64 to 80 KB idle the line drawings stay at 5.3-5.8 KB at Tier 3 to 5,
and more kept there lowers the tiers further, as the 2 KB already does at
64 and 72 KB (the rows above).

The access point cycle (Lines; access point on: Lines, Pattern, Lines,
Crosshatch; off: Lines, Pattern, Lines): the first Lines after the access
point went off, and the lowest free heap of the line drawings while it was
on (the board's 71 KB with the access point on is about 91 KB idle here):

| Idle free | 44e3399: after off / lowest while on | Now: after off / lowest while on |
|---|---|---|
| 84 KB | Tier 4 / 5.2 KB | Tier 3 / 6.3 KB |
| 85 KB | Tier 3 / 5.7 KB | Tier 4 / 6.1 KB |
| 86 KB | Tier 4 / 6.8 KB | Tier 4 at 112 px / 7.2 KB |
| 87 KB | Tier 4 / 7.6 KB | Tier 4 at 112 px / 7.9 KB |
| 88 KB | Tier 3 / 7.8 KB | Tier 3 / 8.0 KB |
| 89 KB | Tier 4 / 3.4 KB | Tier 1 / 9.6 KB |
| 90 KB | Tier 4 / 3.5 KB | Tier 1 / 8.1 KB |
| 91 KB | Tier 3 / 4.8 KB | Tier 1 / 5.4 KB |
| 92 KB | Tier 1 / 5.5 KB | Tier 4 / 5.5 KB |
| 93 KB | Tier 1 / 6.6 KB | Tier 4 / 6.8 KB |
| 94-97 KB | Tier 1 / 6.9-7.2 KB | Tier 1 / 7.5-9.1 KB |

No conversion fails in either. The model's heap maps (`map`) show why the
line drawing after the access point went off is not always at Tier 1: the
other tasks' small blocks made during the conversions with the access point
on sit among the radio's buffers and in the place of the Picture screen's
buffer, so the buffer made again goes inside the large block (91 KB idle on
44e3399: the 20,480-byte buffer between free blocks of 12.7 KB and 26.3 KB,
largest block 25,592 bytes; the board after its phone upload's Lines:
18,420). Which result a
given idle figure gives depends on where those blocks fall, so single rows
change with any change to the model (the twelve-look row at 88 KB with the
Wi-Fi off has one Tier 4 now, Tier 1 in the section below, on both trees).
On a heap carved into blocks of 17.4 KB and less (83 KB free) the line
drawing failed on 44e3399 and is now made at 112 px, Tier 4
(`memory_a_line_drawing_on_a_split_heap_is_made_at_the_reduced_width`).

### After the board run of e694f8e, on the model (host, 2026-12-06)

The board's heap maps after an access point cycle (`tmp/memtest/apcycle-e694f8e.log`)
showed what kept the Picture screen's buffer out of its place (free 20,480
bytes at 3ffebb98 once the access point was on): after the conversions with
the access point on, a 160-byte block with the conversion's note, a 44-byte
one with the path's scratch file name, a 60-byte one with the job header's
coordinate system, and a 24-byte one {1, 0x3ffbd91c, 0}: ESP-IDF's
thread-specific entry for key 1, which the toolchain's C++ library makes
with a task's first exception (its exception record, `eh_globals.o` calls
`pthread_setspecific`; the main loop catches a lack of memory in the
browser's requests and the console). The buffer was made again inside the
50,392-byte block (largest block 29,684 after the access point went off).

The model was given what it lacked to show this: each conversion's
main-loop blocks are tagged and counted ("kept", `SOT_MEMLAB_KEPT=1`
lists them), the lab's own copies of the notes no longer take model heap,
and `SOT_MEMLAB_NOOTHERS=1` leaves out the other tasks' blocks (the board's
maps have none in that place). On HEAD's application (e694f8e) each
conversion kept 2-4 blocks on the main loop, and the Picture place read
free 19,992 / 19,208 / 16,012 bytes at 86 / 91 / 94 KB idle after Lines,
Pattern, Lines and Crosshatch with the access point on (a 143-byte note and
a 90-byte one in it at 91 KB), so the buffer (20,160 bytes, class 20,480)
was made elsewhere. With the notes in buffers reserved at start-up and
filled in place, the scratch file name in the path store and the
coordinate system as the constant, the conversions keep no block, the place
reads free 20,480 after the same looks and the buffer is made in it again
when the access point goes off (largest block afterwards 51,192 / 57,336 /
59,384 on the model; the board's plain access point cycle left 57,332).
The firmware was to make the main loop's exception record at start-up
(`std::uncaught_exceptions()` first thing in `setup()`), which the model
cannot show. The board's `tasks` of 2026-12-07 showed that it did not: no
task had a thread-local value after a start, and the image had no such
call (the compiler leaves it out, its result not being used). The board
runs above had no record in the place because nothing was refused on the
main loop in them. Since REQ-CHAT-20261206-014 `espMakeExceptionRecord()`
makes it, and the board's `tasks` right after a start shows it (key 1,
value at 0x3ffb830c, in the heap's lowest region; shipped libraries,
2026-12-07).
`memory_line_drawings_go_through_an_access_point_cycle` checks that no
conversion keeps a block (2-4 per conversion on e694f8e's application).

The board's lowest free heap during Lines with the access point on
(3,760-4,532 bytes) is below the model's 5.3 KB because that figure is for a
160 x 160 picture. With the board's picture shape (`SOT_MEMLAB_PICTURE=160x106`,
3:2, filling the drawing area; F-1 Jet was read at 151 x 100) the model goes
lower. Lines after Lines with the access point switched on in between
(`look:lines,apon,look:lines`), the second one's tier and lowest free heap:

| idle | 160 x 160 | 160 x 106 |
|---|---|---|
| 86 KB | Tier 4 / 7.7 KB | Tier 4 / 5.4 KB |
| 90 KB | Tier 4 / 10.3 KB | Tier 4 / 10.7 KB |
| 92 KB | Tier 3 / 7.3 KB | Tier 4 / 0.9 KB (made again without the network's share, 40 radio frames refused) |
| 94 KB | Tier 3 / 7.7 KB | Tier 3 / 0.9 KB (made again without the network's share, 42 radio frames refused) |

At 92 KB the picture is read at 146 x 96, then 156 x 103 (the board: 151 x
100). The line
stages' edge mask (`lineEdgeMask`, 14,628 bytes at Tier 4 for the full
drawing area) is more than the tier's measured needs allow for (13 KB, from
pictures that leave part of the area blank) and is taken from the heap
beside the arena; the first attempt then fails and the conversion is made
again without the network's share. Open: the tiers' needs are to follow the
picture's shape.

### After the board run of f2023eb (board and host, 2026-12-06)

The board (env cyd-i2c100, `tmp/memtest/{xhatch,quick,upload,apmap,apcycle}-f2023eb.log`)
confirmed the Picture screen's buffer back in its place after conversions
with the access point on: the place (free 20,480 at 3ffebe7c with the
access point on) still free after Lines, Pattern and Lines, the largest
block 55,284 bytes from 6 s after the access point went off, and the next
Lines at full size (3,082 movements, as with the Wi-Fi off). With the Wi-Fi
off every look of four pictures converted, free 106,280 and largest 61,428
after each, no failed allocation.

The failed-allocation line (task and return addresses, decoded against the
flashed build's `firmware.elf`) named the two allocations refused with the
access point on:

| Task | Bytes | Asked by |
|---|---|---|
| sot-process (the conversion) | 4,096 | newlib's `__smakebuf_r` from `fopen("a")`'s seek to the end: the C library's buffer of a scratch file appended to, the size of LittleFS's block |
| loopTask (the main loop) | 5,632 | `Json::set` of `ConversionSettings::toJson()`: GET /workspace's tree, polled while the conversion runs (devtool's wait every 0.2 s; the browser after each change) |

Both took heap beside the conversion at its tightest whenever they
succeeded (lowest free heap during Lines with the access point on:
2,476 bytes in apcycle, 3,504 in quick, 5,164 after the phone upload).
Changed: every file the firmware opens gets a 512-byte buffer before its
first operation (an append opens the file for update and moves to its end,
so that fopen's own seek does not make the 4 KB buffer first), and GET
/workspace is written as text, the same bytes as the tree's dump
(`api_workspace_text_is_the_workspace_tree_byte_for_byte`). One GET
/workspace with a path, host (64-bit, counted as the device's allocator
charges): 1,142 characters, 14,808 bytes at the heap's peak as a tree,
1,328 as text. Neither shows on the host model (its files are the host's,
and the model does not poll); the board measured the effect on 88cbcf7
(below).

Open after this run (closed on 88cbcf7, below): after a phone's picture was uploaded with the
access point on, about 1 KB of blocks sat at each end of the place (free
18,504 at 3ffec280, `upload-f2023eb.log`), and after its Lines and the
access point going off the largest block was 31,732 bytes (the next Lines
read its picture at 143 x 101). The model's `upload` step (the same request
through the API on the main loop) keeps no block of the main loop's at 86,
91 and 94 KB idle (`memory_a_phone_upload_keeps_no_block_on_the_main_loop`),
so the blocks are not the application's part of the upload; the web
server, the IP stack and the radio are not modelled. `heapmap <address>
<bytes>` lists the place block by block, and `tmp/memtest/apcycle.py` now
uploads the phone picture with the access point on and lists the place
after the upload, after the conversions and after the access point goes
off.

### After the board run of 88cbcf7 (board, 2026-12-06)

The board (env cyd-i2c100,
`tmp/memtest/{xhatch,quick,jobtest,upload,apmap,apcycle}-88cbcf7.log`,
measured by the coordinator) with 512-byte file buffers and GET /workspace
as text: no failed allocation in any run, and every conversion ok.

| Run | Lowest free heap, Lines with the access point on | After the access point went off |
|---|---:|---|
| quick (F-1 Jet Lines, Pattern, Crosshatch) | 6,200 (f2023eb: 3,504) | largest 61,428, Lines at full size (3,082 movements) |
| upload (the phone's 160 x 114 JPEG, its Lines) | 14,624 (f2023eb: 5,164) | largest 59,380 (f2023eb: 31,732), its Lines at full size (8,582 movements; lowest free 8,780) |
| apcycle (the upload, its Lines, F-1 Jet Lines, Pattern, Lines) | 13,300 (f2023eb: 2,476) | largest 55,284, Lines of F-1 Jet (3,082) and of the upload (8,582) at full size |

With the Wi-Fi off the lowest free heap since start-up, over a run's
conversions, was 21,536 (apcycle), 23,584 (xhatch) and 23,816 bytes
(quick; f2023eb: 14,180 to 14,328); in quick every look of four pictures
converted, free 106,352 and largest 61,428 after each. The "lowest free"
figures are the heap's minimum since start-up, read after each
conversion. With the access point on the pictures were read smaller than
whole (F-1 Jet 142 x 94 to 156 x 104, 2,485 to 2,553 movements, f2023eb
2,186; the upload 151 x 107), as the tiers decide for the heap left. The
job file round trip works with the new append (jobtest: F-1 Jet's
Lines saved through POST /jobs, its header read back, 7,307 bytes,
validated, loaded, cleared and deleted; the 16 jobs before it unchanged).
The sot-process task's stack had 1,732 of 12,288 bytes never used
(Crosshatch of Pagoda).

The Picture place listed block by block (`heapmap 3ffebe7c 20480`,
`apcycle-88cbcf7.log`): free 20,480 bytes with the access point on before
the upload; after it one used block of 24 bytes (40 with the heap's
header) at 3ffec86c, 2,544 bytes into the place, with free blocks of 2,540
and 17,892 bytes on either side. It stayed through the conversions and
after the access point went off. The Picture buffer (20,160 bytes) was
made again right after it, at 3ffec898, reaching 2,588 bytes past the
place's end. It is not the application's part of the upload (the model's
upload keeps no block on the main loop); its contents do not name its
owner. It does not stop the buffer from being made again.

### What the lowest free heap is, and a conversion's periods on the board (board, 2026-12-08, REQ-CHAT-20261206-013)

The board's "lowest free heap since start" (`heap`: `min`; `ready:`:
`min free`; `GET /diagnostics`: `min_free_heap`) and each figure of
`conversion heap` / `conversion_stages` come from ESP-IDF's
`heap_caps_get_minimum_free_size`. The heap malloc uses is 10 regions with
the shipped libraries and 4 with the rebuilt ones (`heap regions`); each
region keeps the lowest amount it has had free, and the call adds those
up. The regions reach their lowest points at different moments, so:

- free memory was never below the figure in the period it was read over,
  and may never have been that low;
- the two are the same when only one region's lowest point moved in the
  period (`heap watch on` prints every region for every period), and
  differ by no more than what the other regions had free at the moment
  free memory was lowest;
- the shorter the period, the closer the figure. The firmware starts the
  regions' lowest points again at every mark of a conversion and keeps the
  lowest of the readings as `min`. Before this change the marks were the
  pipeline's own (frame, convert, strokes, plan and done for the looks
  measured here) and everything else was one period: the end of the conversion before, the time until the
  next one, the task's start, the arena and the picture's read. Now that
  time is the periods `store`, `before`, `start`, `arena` and `read`, and
  `heap` says in which period `min` was read.

Measured by the coordinator on 2026-12-08 with the script
`heapmin.py` (kept with the logs in the evidence of WORK-000140): a fresh
start, `heap watch on`, the access point on with nobody joined, F-1 Jet,
Pattern and then Crosshatch with a path, the serial port read until each
conversion's task had ended. The memory card was in. Two images of this
change's code (5224683 and the patch), each checked against the board's
partition table before it was written: the shipped libraries
(`firmware.bin` 2,212,816 B, sha256 7ea94806...5f23), 10 starts in two
runs, and the rebuilt libraries `all` (2,226,464 B, sha256
01ff71cd...2059), 5 starts. All 30 conversions were made (1,067 movements;
263 with the shipped libraries and 239 with the rebuilt ones for
Crosshatch), and `heap watch: on` was answered in every start. The
count of failed allocations is not in the logs.

Lowest free heap of each period, the smallest and largest reading over the
starts (bytes):

| Period | shipped, Pattern | shipped, Crosshatch | `all`, Pattern | `all`, Crosshatch |
|---|---:|---:|---:|---:|
| `before` (since the start-up, with the access point's start; or since the conversion before) | 37,324 to 37,360 | 47,188 to 47,520 | 49,068 to 49,088 | 59,212 to 59,224 |
| `start` (the task has its stack) | 47,576 to 47,592 | 47,248 to 47,588 | 59,288 to 59,304 | 59,292 to 59,304 |
| `arena` (the scratch arena is decided and placed) | 46,288 to 46,304 | 46,288 to 46,360 | 31,452 to 31,488 | 31,152 to 31,488 |
| `read` (the canvas's room, the picture read) | 21,096 to 21,240 | 21,104 to 21,232 | 32,268 to 32,428 | 32,156 to 32,552 |
| `frame` | 21,928 to 22,436 | 22,340 to 22,432 | 33,416 to 33,632 | 33,500 to 33,652 |
| `convert` | 31,248 to 31,316 | 39,788 to 39,852 | 33,632 to 33,648 | 33,636 to 33,660 |
| `strokes` | 31,116 to 31,160 | 36,780 to 37,116 | 33,584 to 33,648 | 30,876 to 30,912 |
| `plan` | 21,676 to 21,740 | 26,136 to 26,384 | 24,172 to 24,200 | 26,096 to 26,168 |
| `done` | 28,908 to 28,976 | 37,600 to 37,672 | 31,444 to 31,452 | 31,444 to 31,476 |
| `store` (after the pipeline, to the task's end) | 27,536 to 27,560 | 36,112 to 36,244 | 29,984 to 30,024 | 29,984 to 30,080 |
| the time that had no mark before, read as one period | 21,016 to 21,156 | 21,016 to 21,164 | 31,424 to 31,472 | 29,980 to 29,992 |
| the same, less than the lowest of its parts by | 80 to 84 | 36 to 112 | 0 to 28 | 0 to 44 |

The `heap` lines, free / largest block: at idle with Wi-Fi off 98,672 to
98,684 / 49,140 (shipped) and 109,252 / 73,716 (`all`), `min` 68,852 to
68,904, read "during start-up", and 87,016 to 87,024, read "since
start-up, before any conversion"; with the access point on 62,892 to
62,904 / 40,948 and 74,624 to 74,632 / 53,236; after a conversion 62,736
to 62,760 and 74,468 to 74,484, `min` 21,096 to 21,240 "in read of
conversion 1" or "2" (shipped) and 24,172 to 24,200 "in plan of
conversion 1" (`all`); with the access point off again 82,416 to 82,468 /
49,140 and 93,048 to 93,084 / 59,380. The task's stack had 6,492
to 6,816 (Pattern) and 4,184 to 4,232 (Crosshatch) of 12,288 bytes never
used.

What the runs show:

- With the access point on, one region (3ffe4350 to 40000000, 113,840 B)
  held all the free memory but 116 to 812 B (shipped) and 112 to 788 B
  (`all`) at the end of every one of the 300 periods. The adding-up
  therefore cannot have lowered any figure above by more than that, and
  reading the unmarked time as one period, as before, lowered it by 112 B
  at most. On this board, with the access point on, the figure is the
  lowest free memory to within 1 KB. With Wi-Fi off this was not measured;
  the heap map of 88cbcf7 at idle (`tmp/memtest/apmap-88cbcf7.log`) has
  free blocks of 15,100, 4,144 and 3,392 B outside that region, so a figure
  read with Wi-Fi off can be further below the truth.
- Nothing happens outside the pipeline's marks that goes lower than the
  marks do, with one exception that is by design: with the shipped
  libraries the lowest period is `read`. In this sequence the heap has
  47.6 KB when the task starts, the arena's rule finds less than the
  25,776 B it needs beside its reserve of 24 KB and makes none, and the
  canvas's room (8,400 B at 112 px) and the whole picture (160 x 107,
  17,120 B) are on the heap together until the picture is framed. The rule for that read keeps 16 KB
  free (`kFrameHeapKeep` and the network's share); 21.1 KB were.
- The watch costs no heap: the `heap` line before and after `heap watch
  on` is the same in all 15 starts. The marks cost 128 B of static memory
  (`ready:` of the image `all`: 166,020 against 166,172 of the image the
  board had before) and no allocation.

The 7.1 KB of the request was not read in any of these starts. It is on
record three times, each after a Crosshatch that followed a Pattern with
the access point on and the shipped libraries: 7,120 (1f7d8ff), 7,152 and
7,156 (f39efa7), in 3 of the 14 starts of this kind of sequence on those
two builds (`tmp/memtest/looksnew-*.log`, `apdip-f39efa7*.log`), never with
the rebuilt libraries. No stage of those conversions read below 14.7 KB,
so it was read in the time that had no mark then. What can be said of it:

- It was not made by the adding-up. With the access point on the regions
  beside the last one hold under 1 KB (above; and at most 580 and 360 B in
  the two heap maps of 88cbcf7 with the access point on,
  `tmp/memtest/apcycle-88cbcf7.log`), on the assumption that they did on
  those two builds as well: free memory was between 7.1 and about 8 KB at
  one moment.
- It is the same amount each time: about 19.4 KB below the 26.6 KB that
  were free while the arena was held. What took it is not known. The one
  step found in that time, reading the code of f39efa7, that takes an
  amount of this size is the arena's placement: when the heap has 8 KB
  (`kSpacerKeep`) more than its largest block, the arena is put at the
  top of that block by taking the block's bottom first, for the moment of
  the arena's own allocation (45,044 - 25,776 - 1,024 - 64 = 18,180 B
  here). The condition was near its limit: the heap had between 52.4 KB
  (what the stages show free, with the arena) and 54.9 KB (what was free
  before the task, less its stack) at that point and needed 53,236 B, so
  it may have been met in some starts and not in others. It is a
  candidate and not a finding: by its rule 9.3 KB or more are free at that
  moment, the three readings are 2.1 KB lower, and no run has shown it.
  The picture's read is not it: the picture goes into the arena (the
  periods `read` of the image `all` above).
- That it was not read today does not show it is gone. In today's
  sequence the firmware with the shipped libraries has 62.9 KB free with
  the access point on, where f39efa7 had 67.6 KB, and converts without the
  arena (above), so the moment these runs passed through is not the old
  one; the rebuilt libraries keep the arena (25,776 B, as then) but
  placed it without the spacer in every start (59.3 KB free, largest
  block 53,236 B: less than 8 KB apart), and in the three starts on
  record of the old builds with them the reading was not made either; and
  at 3 in 14, ten starts without it are too few to tell. When it happens again `heap` names the period (`arena`, if
  it is the placement), and `heap watch on` the regions.

### The model without the host's directory and tables (host, 2026-12-06, REQ-CHAT-20261206-012)

Host figures, not board figures. `memory_line_drawings_go_through_an_access_point_cycle`
passed in the repository's directory and failed in copies of the same
commit. Taken from e4a0d47 built in three copies of the tree (paths of 36,
44 and 103 characters; Debug and Release gave the same):

| Tree's path | `sot_unit_tests`, all cases | the case alone |
|---|---|---|
| 36 characters | 259 of 259 | passes |
| 44 characters | 258 of 259: `test_memory.cpp:1058: REQUIRE(preview.create(168, 120, 0xC9))`, the Picture screen's buffer not made again when the access point goes off, 86 KB idle | passes |
| 103 characters | 259 of 259 | passes |

Two things of the host were in the model's heap:

* **The scratch directory's path.** The model's stores were host
  directories under `<tree>/tmp/tests/memmodel-<process id>`, and the host
  file system code makes a string of the root and the path for every
  operation: at a root of 63 characters the string for a 19-character path
  asked the model for 87 bytes, at 71 characters for 95, and landed in
  another size class. With the root's length set by a lab switch (1 to 160
  characters, the nine model cases in one process and each alone, 1,600
  runs) the model printed 77 different sets of figures; the largest free
  block after Crosshatch with the access point on at 86 KB idle was anything
  from 17,400 to 45,048 bytes (the buffer needs 20,160 in one block), and
  the case failed at 68 to 74 characters when it ran after another model
  case and at 116 to 123 when it ran alone, always at the line above. No
  other model case failed at any length. A given length gave the same
  figures every time. The repository's directory gives 48 to 50 characters
  (by the process id's digits), a tree at 41 to 47 characters the failing
  68 to 74.
* **The application's tables made on first use** (line tiers 240 bytes,
  built-in pictures 64, looks 1,344, built-in profiles 2,080 and two names
  of 31: blocks of 3,984 bytes together). The first model a process ran had
  them in its heap, every later one did not (at a root of 71 characters
  187,540 bytes free after the start, then 187,868): the same case had
  another heap alone than after another case. On the board they are made
  as it starts (`Application::start()`, `Ui::begin()`), so the idle figure
  a model is filled to already has them.

Now the stores' strings have the board's lengths (the board's file system
layer allocates the mount point and the path, `/littlefs` or `/sd`, for
every operation; the model's roots are relative names as long), the tables
are made before a model starts, and nothing else of the host is in it
(`docs/BUILD_AND_TEST.md`). With that, the ten model cases print the same
figures, line for line, from the repository's directory and from the
copies at 38, 44 and 103 characters, alone and in one process, on ext4 and
on a memory file system; `sot_unit_tests` passes whole in each (Debug and
Release). The access point cycle of the case (Lines, access point on,
Lines, Pattern, Lines, Crosshatch, access point off, Lines, Pattern,
Lines; a 160 x 160 picture):

| Idle free | Lines with the access point on: tier / lowest free | Largest block after Crosshatch, access point on | Largest block after it goes off (the buffer made again) | Lines, Pattern, Lines after it |
|---|---|---|---|---|
| 86 KB | Tier 4 / 8,168; Tier 4 / 7,940 | 32,760 | 18,424 | Tier 4; 112 px; Tier 3 |
| 90 KB | Tier 4 / 10,596; Tier 4 / 10,660 | 31,736 | 36,856 | Tier 4; 160 px; Tier 1 |
| 94 KB | Tier 3 / 7,912; Tier 3 / 8,024 | 38,904 | 43,000 | Tier 1; 160 px; Tier 1 |

No conversion keeps a block and none fails. The model's figures in the
sections above were taken in the repository's directory, as the first or a
later model of their process: they are those runs' figures, and single rows
moved with the root's length as described. The sensitivity itself is the
model's (and, presumably, the board's): where a few small blocks fall
decides whether a 20 KB block is left, as the heap maps of the sections
above show. One figure still differs between the build kinds, before and
after this change: the lowest free heap of the phone picture's import
(`memory_a_phone_picture_is_imported_with_the_access_point_on`) is 64 to 88
bytes lower in Release than in Debug (10,820 against 10,888 at 52 KB idle
now); not looked into.

Two cases that count the host's heap around a store in the scratch
directory, not on the model, still had the directory's path in single
figures then and were left as they were (the whole binary with
`SOT_MEMLAB=1` in the four trees, every printed figure compared):
`line_drawing_memory_stays_within_the_tier_and_never_holds_a_grey_image`
(a picture's peak, for example photo_detail at Tier 5: 5,624 bytes with
the tree at 23 characters, 5,720 at 103; the worst peak per tier, which
is what the tier's budget is held against, was the same in all four:
28,328, 28,328, 17,744, 10,608 and 7,032 bytes) and
`storage_a_stored_picture_is_read_into_a_canvas_a_row_at_a_time` (152
bytes at 23 characters, 232 at 103, of the 8,192 allowed). Every other
figure the unit tests print, run times apart, was the same in the four
trees. The next section takes the path out of these two.

### The host-budget cases without the host's directory (host, 2026-12-07, REQ-CHAT-20261206-017)

Host figures, not board figures; nothing here was run on the board. Taken
from 38c9e29 in two copies of the tree, at paths of 36 and 108 characters
(Debug, `SOT_MEMLAB=1 build/.../sot_unit_tests`, the whole binary and the
cases alone, every printed line compared with the run times taken out), and
with the scratch directory's path set to a length of 1 to 4,000 characters
by a switch that is not in the sources (kept with the evidence of
WORK-000135).

Before, the store of each case had the scratch directory
(`<tree>/tmp/tests/<name>-<process id>`) as its root, so every file
operation inside the count made a string of that path:

| | Tree at 36 characters | Tree at 108 characters |
|---|---|---|
| Stages A-C, photo_detail, peak at tiers 1 to 5 | 25,712 / 25,712 / 16,224 / 9,240 / 5,624 | 25,856 / 25,856 / 16,352 / 9,344 / 5,736 |
| Stages A-C, portrait, tiers 1 and 2 | 26,024 / 26,024 | 26,128 / 26,128 |
| Stages A-C, fine_texture, tiers 3 and 5 | 16,224 / 5,664 | 16,320 / 5,744 |
| Stages A-C, worst of the nine pictures per tier (need 45,056 / 31,744 / 19,456 / 13,312 / 7,168) | 28,328 / 28,328 / 17,744 / 10,608 / 7,032 | the same |
| Picture read into a canvas: 160 x 107 and 37 x 23 (copied) | 168 | 240 |
| Picture read into a canvas: 160 x 160, 90 x 150 (reduced) | 6,008 / 3,640 | the same |
| Lines that differ between the two trees, of all the unit tests print | 11 | |

The worst peak per tier did not move between these two trees, but it does
with a longer path. By the scratch directory's path length (the unchanged
cases, the two alone):

| Scratch directory's path | Worst peak per tier, stages A-C | Picture read, copied | Result |
|---|---|---|---|
| 1 to 150 characters | 28,328 / 28,328 / 17,744 / 10,608 / 7,032 | 112 to 256 | pass |
| 200 | 28,328 / 28,328 / 17,744 / 10,664 / 7,080 | 304 | pass |
| 240, 241 | 28,328 / 28,328 / 17,744 / 10,744 / 7,160 | 344 | pass |
| 242 and each of the 27 lengths tried above it, to 4,000 | a picture is refused | 344 at 242, 4,104 at 4,000 | the first case fails: "geometric tier 5: out_of_memory" from 242, more pictures from 1,000, another tier from 1,200 |

So the first case failed in any tree whose path is about 207 characters or
longer (242 less `/tmp/tests/line_drawing_mem-` and a seven-digit process
id), and the failure names a picture and a tier as if the stages had grown.
The second could not fail below the host's longest path (4,104 of the 8,192
allowed at 4,000 characters), but the figure recorded for it was the
directory's.

Now each case enters its scratch directory (`BoardDir`,
`tests/support/fixtures.h`) and its store has the root `_littlefs`, as long
as the board's `/littlefs` (a conversion's scratch files are on the
internal store, and so is the library without a card); the stroke file has
the pipeline's name for it (`/tmp/strokes-lines.scratch`; it was
`/tmp/l.scratch`). The budgets are the ones they were (the tier's need;
8,192 bytes for the read). After:

| | Tree at 36 characters | Tree at 108 characters |
|---|---|---|
| Stages A-C, photo_detail, peak at tiers 1 to 5 | 25,664 / 25,664 / 16,224 / 9,240 / 5,624 | the same |
| Stages A-C, portrait, tiers 1 and 2 | 26,024 / 26,024 | the same |
| Stages A-C, fine_texture, tiers 3 and 5 | 16,224 / 5,664 | the same |
| Stages A-C, worst of the nine pictures per tier | 28,328 / 28,328 / 17,744 / 10,608 / 7,032 | the same |
| Picture read into a canvas: 160 x 107 and 37 x 23 (copied) | 112 | 112 |
| Picture read into a canvas: 160 x 160, 90 x 150 (reduced) | 6,008 / 3,640 | the same |
| Lines that differ between the two trees, of all the unit tests print (794 lines) | 0 | |

The two cases and their two checks print the same 56 lines in both trees,
in the whole binary and each alone in its own process, and the same at
every scratch directory path from 1 to 4,000 characters; `sot_unit_tests`
passes whole in both trees (278 cases). Against the figures recorded
before: the worst peak per tier, which the documents quote, is unchanged;
of the 45 single peaks only photo_detail at tiers 1 and 2 moved in the
36-character tree (25,712 to 25,664); the read of a copied picture is 112
bytes where 168 (and, in the repository's directory, 152) was recorded.
Tier 5 keeps 136 bytes to spare (7,032 of 7,168), now in every tree.

Two checks keep it so
(`line_drawing_memory_is_the_same_wherever_the_tree_is_and_whatever_ran_before`,
`storage_a_stored_picture_read_is_the_same_wherever_the_tree_is_and_whatever_ran_before`):
the work in two scratch directories whose names differ by 180 characters
must ask the heap for the same blocks in the same order, and every counted
piece of work must end with nothing it made still held. With the directory
put back as the root they fail (photo_detail: 25,744 against 26,096 at
Tier 1, 5,624 against 5,976 at Tier 5; the read: 168 against 352), and so
does whichever case first runs the work when a block is made inside the
count on first use and kept.

Looked at and not changed: `line_route_memory_stays_within_the_tier` also
counts around a store whose root is the scratch directory. Everything the
five `line_route_*` cases print is the same with a directory path of 1 to
600 characters (ten lengths) and in the two trees, before and after; one
picture's peak moves at 800 (fine_texture at Tier 5, 5,544 to 5,704), the
case still passes at 1,000 and fails at 1,500 ("A tile of the route does
not fit the memory given"). A source tree would need a path of about 770
characters for the first of these, so the case was left as it is; the same
three lines would take the path out of it.

### What a decode and a conversion need (host, 2026-12-05)

Host figures, 64-bit, from the test runner's heap accounting, which counts
`malloc` (image pixels, stb_image) as well as `operator new` since
REQ-CHAT-20261205-018 step 2.2 (`SOT_MEMLAB=1 build/debug/sot_unit_tests
image_decode_memory memory_every_style`). Peak above the encoded file, which
an upload holds as well. They agree with the audit's separate harness
(`docs/audits/memory-pipeline-audit.md` §6.1) within 30 bytes for the PNGs.

| Decode at the device's limits | File | Peak |
|---|---:|---:|
| grey PNG 160×114 | 8,474 B | 36,944 B |
| grey PNG 160×160 | 11,854 B | 51,704 B |
| RGB PNG 160×160 | 17,715 B | 154,744 B |
| RGBA PNG 160×160 | 18,581 B | 206,264 B |
| JPEG q95 160×160, 4:4:4 (grey or colour picture) | 5–10 KB | 121,240 B (TJpgDec since 2026-12-06: 30,736 B) |
| JPEG q75 160×160, 4:2:0 | 3,153 B | 82,840 B (TJpgDec since 2026-12-06: 30,736 B) |
| BMP 160×160, 8-bit palette | 26,678 B | 102,416 B |

Every algorithm and style at its densest settings on the four built-in
samples (work memory 12 KB): worst **89,944 B at 160 px** and **58,272 B at
112 px** (halftone + connected), the working images included.

The decode budget's estimate (`estimateDecodeMemory`, step 2.3) is at most
0.7 % above these peaks, and above the peaks of interlaced, 16-bit, palette,
tRNS, 1-bit, grey+alpha and progressive JPEG files (22 kinds; `SOT_MEMLAB=1
build/debug/sot_unit_tests image_decode_memory_estimate`). Interlaced PNGs
need more than plain ones: 90,272 B for a grey 160×160 (51,704 B plain),
202,832 B for an RGB 160×120. Since step 2.3 a PNG or BMP is probed without
the JPEG decoder's state (18,568 B on the host), which `stbi_info` used to
allocate for every file.

### With a memory card (2026-11-25)

Measured on the development board with a 32 GB SDHC card (FAT) in the slot,
through the serial console (`tmp/sd_exercise.py`, `firmware/devtool.py dense
wifi|nowifi`, `firmware/devtool.py bench`; log:
`evidence/device/memory-card-2026-11-25.txt`). The figures above are without
a card.

| Situation | Free heap | Largest block |
|---|---:|---:|
| After start-up, access point on, card unmounted (idle) | 105 KB | 78 KB |
| The same with the card mounted (within 3 s of using it) | 81 KB | 78 KB |
| After start-up, Wi-Fi off, card unmounted | 176 KB | 111 KB |
| Lowest during the dense sweep, Wi-Fi on | 8.7 KB | — |
| Lowest during the dense sweep, Wi-Fi off | 16.8 KB | — |
| Lowest during the profile benchmark, access point off | 40.1 KB | — |

* A mounted card costs about 24–26 KB of heap. With the card mounted all
  the time and Wi-Fi on, 15 of the first 51 conversions of the dense sweep
  ended with "not enough memory" (an earlier build of this change). With the
  card mounted on demand and released before a conversion: **68 of 68 with
  Wi-Fi on (longest 9.0 s) and 68 of 68 with Wi-Fi off (longest 12.8 s)**,
  and 36 of 36 in the profile benchmark. The lowest free heap with Wi-Fi on
  is 8.7 KB against 14.2 KB without a card: the margin is smaller.
* Start-up: about 13 s the first time a 32 GB card is used (free-space count
  of the FAT and writing the four samples), about 1.1 s afterwards.
* On the card after the exercise: `/art` with the four samples (12 files),
  `/jobs/job-0001.sotj` (11,941 bytes, 5,400 movements) and `job-0002.sotj`
  (22,800 bytes, 10,827 movements); both were listed and validated after a
  reset, then deleted. The scratch file of a conversion was not on the card.

Until 2026-11-24 the benchmark's low points were 25.4 KB and 8.7 KB (3.9 KB
in one run), and denser settings than the built-in profiles ended with
"Not enough memory for this conversion": the outline, sketch and crosshatch
styles held every stroke as a vector of its own, and the connected path and
the stippling held their points several times over. A sweep of the densest
settings then failed in 23 of 42 runs on one artwork with Wi-Fi on, with
the free heap down to 1 KB. Since then strokes are kept in scratch files,
a connected path is ordered in bands, stroke ends were ordered in batches
(since REQ-CHAT-20261206-001 a set the planner may reorder is routed over
its own lines instead, tile by tile; batches remain for the "artistic"
joins), and each stage sizes its working structures from the heap that is
free at that moment minus a 20 KB reserve (`docs/IMAGE_PROCESSING.md`
section 11, "What follows the working memory"). The low
point of the dense sweep is the stippling, which keeps its points in
memory by design.

The access point costs about 70 KB. LVGL has its own 28 KB pool; its peak
use over every screen, a dialog and the on-screen keyboard was 14.8 KB.

These numbers are the reason for the device limits
(`ResourceLimits::embedded()` in `core/image/image.cpp`):

| Limit | Value | With little free heap (below 110 KB, i.e. Wi-Fi on) |
|---|---:|---:|
| Upload size / source image | 64 KB, at most 160 × 160 pixels (160 per side, the stored size; 192 KB and 320 × 240 until 2026-12-05, which could not be decoded with Wi-Fi on) | same |
| Stored artwork | 160 pixels on the long side | same |
| Working image width | 160 pixels | 112 pixels |
| Stipple points (kept in memory, about 20 bytes each) | what the free heap holds: drawings of 2,500 to 3,500 movements measured | 1,535 points measured |
| Strokes and connected-path marks | no limit: scratch files, the route's tiles and parts, bands | same |
| Movements per drawing | no fixed limit: bounded by free storage (below) | same |
| Imported job file | 48 KB | same |

The drawing path is not held in memory. Up to 8 KB of encoded path (about
3,500 movements) stays on the heap; a longer path continues in a scratch
file on the internal flash (`/tmp/path.scratch`), written 2 KB at a time,
and the preview, the saved job and the browser download are read back from
it. The scratch file may take half of the free storage minus 32 KB, the
other half being needed to save the path as a job: on a store with only
the four samples that is 919 KB, about 440,000 movements at the measured
2.05 bytes per movement. Until 2026-11-24 a drawing was limited to 8,000
movements (4,000 with Wi-Fi on) because the path was a vector on the heap.

When a limit reduces a conversion the interfaces say so; when a result
would exceed a limit it is refused with a message, never truncated.
During development the first measurements on the board showed every
conversion failing for lack of memory, the browser's profile list failing
with Wi-Fi on, and the parameter list screen exhausting LVGL's pool; the
pipeline, the API responses and the list screens were changed until the
tables below were reached.

### The QR code of the upload screen (REQ-CHAT-20261205-004, 2026-12-06)

The simple mode's phone screen shows a QR code of the browser address
beside it (LVGL's qrcode widget, `ui/cyd/ui_kiosk.cpp`). Measured on the
host. The board's figure with the address code shown was taken on
2026-12-06 and is in the next section's table.

| Item | Value |
|---|---|
| System heap | nothing: every byte is in LVGL's pool, a static array of 28 KB, while the address is shown; nothing stays after the screen |
| The code's pixels | 758 bytes: 75 x 75 px at 1 bit (10 bytes a row) and a 2-colour palette, for any `http://` + IPv4 address with or without a port (version 2, 25 modules of 3 px) |
| LVGL pool while shown, simulator (64-bit) | about 1.5 KB more than the same screen without the code (`lv_mem_monitor` before and after deleting it: used 1,416 bytes less, free 1,496 bytes more): the pixels, the buffer descriptor, the widget and the white square; objects are smaller on the 32-bit board |
| LVGL pool for a moment | the widget's first, default 140 px buffer (2,528 bytes) while it is made, 2 x 80 bytes while the address is encoded, a 300-byte line while it is drawn (an indexed image is converted one line at a time, `LV_BIN_DECODER_RAM_LOAD` 0) |
| Flash (`pio run -e cyd-i2c100`, de928db with and without the change) | +7,268 bytes (2,092,074 to 2,099,342; `firmware.bin` 2,164,272 to 2,172,336 of 2,621,440); the QR encoder and widget about 5.5 KB, the canvas they need 0.5 KB |
| Static RAM | unchanged, 81,884 bytes |

### The Wi-Fi join code of the upload screen (REQ-CHAT-20261206-005, 2026-12-06)

The phone screen shows one code at a time: the code that joins the access
point until a phone has joined, then the code of the address (above), the
join code again when the phone has left. Measured on the host and by two
firmware builds, and on the board on 2026-12-06 (the last rows of the
table).

| Item | Value |
|---|---|
| System heap | no buffer: the code is in LVGL's pool as before. Its text (`WIFI:T:nopass;S:Sketch-O-Tron;;`, 31 characters; 82 at most) is a temporary string while the screen is built. The screen reads the network status once more every 200 ms while it is shown (the station count) |
| The join code's pixels | 965 bytes: 87 x 87 px at 1 bit (11 bytes a row) and a 2-colour palette, for the default name (version 3, 29 modules of 3 px); 207 bytes more than the address code's 758, in its place, never beside it |
| LVGL pool with the join code shown, against the address code shown, simulator (64-bit) | 200 bytes more used (27,176 against 26,976, `lv_mem_monitor` in `sim_kiosk_phone_shows_the_join_code_until_a_phone_has_joined`), and both figures the same after six rounds of a phone joining and leaving |
| LVGL pool for a moment (from the widget's code and the buffer sizes, not measured) | as for the address code, with the larger code's figures: the widget's default 140 px buffer (2,528 bytes) while it is made, 2 x 107 bytes while the text is encoded (version 3; 2 x 80 for version 2), a 348-byte line while it is drawn. The screen is deleted before it is built again, so the two codes never exist together |
| Other names | version 2 (758 bytes) for a name of up to 8 characters; version 4 for a name of up to 44 characters with its backslashes (99 x 99 px, 1,295 bytes, quiet zone 3 modules); version 5 for the longest text (74 x 74 px at 2 px a module, 748 bytes) |
| Flash (`pio run -e cyd-i2c100`, d2f4aed with and without the change) | +848 bytes (2,116,050 to 2,116,898; `firmware.bin` 2,189,584 to 2,190,464 of 2,621,440) |
| Static RAM | unchanged, 81,884 bytes |
| Board, LVGL pool (`lvmem`), firmware 097e104 and 1f7d8ff, the same on both | the picture screen before: 17,824 bytes free of 26,540; the join code shown, nobody joined: 17,292 of 26,600; the address code shown, one station joined: 17,488 of 26,596. The join code takes 196 bytes more than the address code (the simulator: 200), and the two figures came back the same in each of three joins and leaves on both firmwares; highest use of the pool since the start 11,524 on 097e104 |
| Board, system heap (`heap`), firmware 097e104 after a fresh start | the picture screen, Wi-Fi off: 103,424 free, largest block 57,332; the phone screen with the join code, access point on: 71,048 and 69,620; one station joined, the address code: 69,760 and 65,524; left again: 70,844 and 65,524. On 1f7d8ff, after earlier Wi-Fi runs since its start: 66,912 and 63,476 with the join code, 65,620 and 63,476 joined |
| Board, how fast it follows | the station was seen 0.2 to 0.3 s after it had joined and its leaving after 0.2 to 1.5 s (six joins and leaves) |

How the board's rows were taken: the coordinator's `tmp/memtest/qrcheck.py`
through the serial console (`screen 15`, then the PC's Wi-Fi joins the
access point by its name and leaves, three times; `where`, `lvmem`, `heap`
and the access point's station count after each step); logs
`audit167-qr-097e104.log` and `audit167-qr-1f7d8ff-stock.log` in
`evidence/VER-000137/`. Nobody looked at the display and no camera read a
code: the figures say that the screen changed its code, not that the code
can be scanned. The page request after the first join was answered on
097e104 (200, 1,936 bytes) and got no answer on 1f7d8ff
(`docs/audits/memory-pipeline-audit.md` §16.10).

### LVGL's pool per screen, and the Jobs screen's crash (REQ-CRASH-20261206-002, 2026-12-06)

The touchscreen's widgets live in LVGL's own pool (`LV_MEM_SIZE`, 28,672
bytes; SOT-UI-017, ADR-000224). **The figures of this section are host
figures, except where the board is named**: the simulator built as a 32-bit
program with the device's pool (`-DSOT_DEVICE_POOL=ON`,
`docs/BUILD_AND_TEST.md`), headless and without the workbench, read with
`lv_mem_monitor` as the console's `lvmem` reads it. The board's Jobs screen
after the fix was measured on 2026-12-06 ("On the board after the fix",
below); the other screens and the menus after the fix are host figures
only. How well the host stands for the board was checked before the fix, against the
board's `lvmem` at b8bb25d with the same stores (19 jobs, 31 pictures):

| Screen | Host: total / free | Board: total / free | Free, host minus board |
|---|---|---|---|
| main | 26,252 / 15,060 | 26,244 / 15,008 | 52 |
| detail | 26,924 / 21,424 | 26,916 / 21,376 | 48 |
| convert | 26,860 / 20,820 | 26,852 / 20,772 | 48 |
| params | 25,844 / 11,320 | 25,836 / 11,272 | 48 |
| prepare | 26,796 / 20,244 | 26,788 / 20,196 | 48 |
| manual | 25,960 / 12,596 | 25,952 / 12,548 | 48 |
| drawing | 26,628 / 18,572 | 26,624 / 18,552 | 20 |
| settings | 26,244 / 15,068 | 26,236 / 15,020 | 48 |
| settings_page | 26,036 / 13,028 | 26,028 / 12,980 | 48 |
| diagnostics | 26,420 / 16,568 | 26,412 / 16,496 | 72 |
| wizard | 26,900 / 21,060 | 26,892 / 21,012 | 48 |
| kiosk_style | 26,888 / 21,060 | 26,880 / 21,012 | 48 |
| kiosk_start | 26,400 / 16,496 | 26,392 / 16,448 | 48 |
| shapes | 26,172 / 14,336 | 26,164 / 14,288 | 48 |

The board has 20 to 72 bytes less free than the host says, 48 on eleven of
the fourteen. The host figures of these screens are the same after the fix
(the screens without a list of their own did not change).

**The Jobs screen before the fix** made a button and three labels for every
saved job (28 allocations, about 1,180 bytes of the pool a job):

| Saved jobs | Widgets | Free once built | What happened |
|---|---|---|---|
| 0 | 14 | 20,676 | |
| 17 | 82 | 2,504 | |
| 18 | 86 | 1,432 | drawn (drawing took 596 bytes more) |
| 19 | 90 | 356 (304 in one piece) | crash while it was drawn: `lv_memcpy` to address 0 in `lv_draw_label` (`lv_draw_label.c:96`), the board's call chain frame for frame |
| 20 and more | | | LVGL's failure handler while the screen was built |

(The widget counts of 17 and 18 jobs are 14 + 4 a job; the others were
counted.) The conversion profile menu with all 34 profiles ended in LVGL's
failure handler over the Convert screen in the same way; a menu took about
1.4 KB and 610 bytes a choice.

**After the fix** (`build/<tree>/sot_simulator_tests sim_pool_` in the
device-pool build; the Jobs screen with names such as "Picture number 7 -
Lines" and no current job):

| Jobs screen | Widgets | Total / free once built |
|---|---|---|
| no saved job | 14 | 26,852 / 20,676 |
| 3 jobs (one page, no page control) | 26 | 26,516 / 17,492 |
| 4, 19 or 64 jobs (a full page and its control) | 31 | 26,364 / 16,040 |
| 64 jobs with names of 40 letters, and a current job (its Open button) | 35 | 26,244 / 14,816 |

**On the board after the fix** (firmware 1f7d8ff, 2026-12-06; the card in,
19 saved jobs, 31 pictures, no current job; the coordinator's
`tmp/memtest/jobscheck.py` through the serial console: `screen 8`, then
touches sent with `tap <x> <y>`, `where` and `lvmem` after each; log
`jobscheck-1f7d8ff.log` in `evidence/VER-000137/`):

| State | Board: total / free | Host, where it has the state |
|---|---|---|
| the picture screen before | 26,540 / 17,824 | |
| Jobs, page 1 and page 2 | 26,356 / 16,008 | 26,364 / 16,040 (a full page and its control) |
| Jobs, page 3 | 26,356 / 16,012 | the same |
| Jobs, pages 4, 5 and 6 | 26,356 / 16,016 | the same |
| Jobs, page 7 (one job), and after "next" once more | 26,580 / 18,176 | |
| back three pages | 26,356 / 16,016 | |
| a job's menu (Load, Delete) | 26,100 / 13,532 | |
| the delete question | 26,140 / 13,888 | |
| after Cancel | 26,356 / 16,016 | |
| Jobs opened by a touch on the main screen's button | 26,356 / 16,016 | |
| the picture screen afterwards | 26,540 / 17,824 | |

The board did not restart, 19 jobs were stored before and after, and the
system heap reported no failed allocation (free 103,360 before and 103,260
after, largest block 57,332 and 77,812). A full page has 24 to 32 bytes
less free than the host says, as the other screens had before the fix (20
to 72). The pool's highest use since the start rose from 11,524 to 13,208
bytes with the menu and the question. Before the fix the same `screen 8`
restarted the board with these 19 jobs, on b8bb25d and on 097e104
(StoreProhibited; `screencrash-jobs-097e104-a.log` and
`audit167-b8bb25d.log` in the same directory). Not measured on the board:
the conversion profile menu, more than 19 jobs, a current job, and how
long a screen takes to appear.

With every store at its limit (64 pictures, 64 jobs, 24 user profiles, a
gallery on the card, names of 40 letters, the log full of the longest
entries), `sim_pool_every_screen_with_full_stores_keeps_the_floor_free`
builds and draws 69 states: every screen, every page of the settings, the
parameters, the diagnostics and the wizard, and the menus, dialogs and
keyboard over the fullest screens. Those with a list, and the fullest:

| State | Widgets | Used | Free | Free in one piece |
|---|---|---|---|---|
| main | 34 | 11,040 | 15,240 | 15,188 |
| browser (six of 64 pictures) | 42 | 13,488 | 12,520 | 12,468 |
| params, each of its three full pages | 50 | 15,020 | 10,772 | 10,720 |
| manual | 43 | 13,856 | 12,052 | 12,004 |
| jobs (three of 64) | 35 | 11,428 | 14,816 | 14,652 |
| settings, the fullest page (Machine, first) | 42 | 13,008 | 13,028 | 12,976 |
| diagnostics, a page of rows | 32 | 10,396 | 15,968 | 14,652 |
| diagnostics, the log page (nine entries of 150 letters) | 21 | 9,392 | 17,236 | 14,652 |
| shapes | 38 | 12,340 | 13,780 | 13,728 |
| kiosk gallery, the subjects | 18 | 7,308 | 19,404 | 19,372 |
| kiosk gallery, four pictures | 33 | 10,640 | 15,680 | 15,648 |
| kiosk gallery, one picture | 18 | 7,200 | 19,532 | 19,500 |
| kiosk phone (the join code) | 24 | 9,584 | 16,992 | 14,652 |
| convert + the profile menu (34 choices, four shown) | 52 | 15,928 | 9,756 | 9,756 |
| params + the keyboard | 53 | 16,596 | 9,104 | 9,024 |
| jobs + a job's menu | 42 | 13,196 | 12,848 | 12,848 |
| jobs + the delete question | 41 | 12,880 | 13,204 | 13,204 |
| detail + the artwork menu | 47 | 14,468 | 11,412 | 11,412 |
| drawing + the stop question | 32 | 10,564 | 15,804 | 15,804 |

The fullest state is the parameter list with the keyboard: 9,024 bytes free
in one piece, against a floor of 4,096 (`kUiPoolFloor`). The pool's
high-water mark over the whole walk, drawing included, is 17,288 of 25,684
bytes. ("Free in one piece" of 14,652 is what the walk's earlier states left
in pieces, not that state's own.) The complete table is the test's output.

| Item | Value |
|---|---|
| Drawing, beside the widgets | 596 bytes on a screen without scaled pictures (one draw task and its descriptor at a time, `LV_USE_OS` none); 2,864 bytes on the artwork browser (the line buffer of a scaled thumbnail, 4 lines of 320 px at 2 bytes: 2,560) |
| A message over the screen (120 letters) | 624 bytes |
| The notice shown in place of a screen that does not fit | 1,148 bytes; an empty screen leaves 23,892 free |
| A page of a menu (four choices and the page control), over the Convert screen | 4,576 bytes (was 6,284 for the eight algorithms) |
| The check before each widget (`uiPoolGuard`: one `lv_mem_monitor`, a walk of the pool's blocks) | 1.7 microseconds on the development host with the parameter list shown (404 blocks); that screen's build of 50 widgets takes 0.75 ms there. On the board: not measured (a few milliseconds a screen is an estimate) |
| Simulator tests in the device-pool build | the five `sim_pool_` tests pass; of the other 38, 32 pass and six fail: they use the Manual and settings screens with the simulator's workbench (not on the device), which takes about 9 KB of the same pool, and those screens then give the short-pool notice. With the workbench switched off in a scratch copy of the tests, all but one pass; the one left is the workbench's own test |
| Flash (`pio run -e cyd-i2c100`, 88ac385 with and without the change, both in an exported tree of the same path length) | +4,300 bytes (2,116,994 to 2,121,294; `firmware.bin` 2,190,560 to 2,195,232 of 2,621,440) |
| Static RAM | unchanged, 81,884 bytes (`LV_MEM_SIZE` is not changed) |
| On the board | not measured after the fix. To check: `screen 8` then `lvmem` with 19 or more jobs (expected about total 26,356, free 15,990 without a current job; 48 bytes below the host's 26,364 / 16,040), and no restart |

## Conversion on the device

`firmware/devtool.py bench`: every built-in profile on each of the four
bundled samples (160 × 115 stored). "Convert" is framing, adjustment and the
algorithm; "Path" is strokes, planning and the time estimate; "Wall" is
measured from the host and includes polling.

### Wi-Fi off — 36 of 36 succeed

Started with the access point disabled (free heap 177 KB).

| Artwork | Profile | Result | Movements | Est. time | Convert (ms) | Path (ms) | Wall (s) | Min free heap |
|---|---|---|---:|---:|---:|---:|---:|---:|
| Sketch-O-Tron | Photograph | ok | 6902 | 1306s | 465 | 1823 | 2.6 | 80064 |
| Sketch-O-Tron | Portrait | ok | 723 | 1074s | 458 | 1182 | 1.9 | 80064 |
| Sketch-O-Tron | Landscape | ok | 665 | 226s | 546 | 534 | 1.5 | 59068 |
| Sketch-O-Tron | High Contrast | ok | 7164 | 1474s | 452 | 2147 | 3.2 | 59068 |
| Sketch-O-Tron | Fine Detail | ok | 10827 | 1600s | 465 | 2793 | 3.6 | 59068 |
| Sketch-O-Tron | Line Art | ok | 90 | 72s | 547 | 34 | 1.0 | 59068 |
| Sketch-O-Tron | Logo | ok | 114 | 73s | 452 | 119 | 1.0 | 59068 |
| Sketch-O-Tron | Halftone Portrait | ok | 2190 | 597s | 461 | 437 | 1.1 | 59068 |
| Sketch-O-Tron | Crosshatched Sketch | ok | 1874 | 662s | 449 | 895 | 1.6 | 59068 |
| Rings | Photograph | ok | 9601 | 1626s | 467 | 2307 | 3.1 | 59068 |
| Rings | Portrait | ok | 1047 | 1147s | 460 | 1883 | 2.6 | 59068 |
| Rings | Landscape | ok | 1631 | 441s | 607 | 1789 | 2.6 | 53176 |
| Rings | High Contrast | ok | 10338 | 1870s | 454 | 2993 | 3.7 | 53176 |
| Rings | Fine Detail | ok | 15088 | 1888s | 467 | 3769 | 4.6 | 53176 |
| Rings | Line Art | ok | 524 | 172s | 609 | 501 | 1.5 | 53176 |
| Rings | Logo | ok | 694 | 184s | 454 | 533 | 1.2 | 53176 |
| Rings | Halftone Portrait | ok | 4016 | 956s | 464 | 750 | 1.6 | 53176 |
| Rings | Crosshatched Sketch | ok | 2779 | 807s | 451 | 1769 | 2.6 | 53176 |
| Mountains | Photograph | ok | 8839 | 1542s | 466 | 2336 | 3.1 | 53176 |
| Mountains | Portrait | ok | 442 | 556s | 461 | 526 | 1.2 | 53176 |
| Mountains | Landscape | ok | 438 | 142s | 552 | 479 | 1.5 | 53176 |
| Mountains | High Contrast | ok | 6840 | 1515s | 454 | 2356 | 3.1 | 53176 |
| Mountains | Fine Detail | ok | 14284 | 1853s | 467 | 3991 | 5.0 | 53176 |
| Mountains | Line Art | ok | 118 | 50s | 552 | 36 | 1.0 | 53176 |
| Mountains | Logo | ok | 38 | 25s | 454 | 105 | 1.0 | 53176 |
| Mountains | Halftone Portrait | ok | 3319 | 801s | 463 | 613 | 1.3 | 53176 |
| Mountains | Crosshatched Sketch | ok | 683 | 410s | 451 | 536 | 1.5 | 53176 |
| Sphere | Photograph | ok | 4852 | 916s | 465 | 1015 | 1.8 | 53176 |
| Sphere | Portrait | ok | 244 | 313s | 461 | 402 | 1.2 | 53176 |
| Sphere | Landscape | ok | 290 | 94s | 570 | 426 | 1.4 | 53176 |
| Sphere | High Contrast | ok | 3951 | 1040s | 455 | 818 | 1.5 | 53176 |
| Sphere | Fine Detail | ok | 9697 | 1294s | 467 | 2353 | 3.1 | 53176 |
| Sphere | Line Art | ok | 55 | 27s | 570 | 22 | 1.0 | 53176 |
| Sphere | Logo | ok | 72 | 20s | 453 | 111 | 1.0 | 53176 |
| Sphere | Halftone Portrait | ok | 1456 | 390s | 461 | 290 | 1.0 | 53176 |
| Sphere | Crosshatched Sketch | ok | 447 | 217s | 451 | 403 | 1.1 | 53176 |

The seven raster conversions that used to be refused as too large (more
than 8,000 movements) now succeed; the largest has 15,088 movements. Minimum free heap is the lowest value since start-up, so
it only ever falls from row to row.

### Wi-Fi on — 36 of 36 succeed

Conversions run at 112 pixels wide (free heap at the start 106 KB).

| Artwork | Profile | Result | Movements | Est. time | Convert (ms) | Path (ms) | Wall (s) | Min free heap |
|---|---|---|---:|---:|---:|---:|---:|---:|
| Sketch-O-Tron | Photograph | ok | 3453 | 763s | 271 | 708 | 1.2 | 39744 |
| Sketch-O-Tron | Portrait | ok | 458 | 734s | 270 | 846 | 1.4 | 39744 |
| Sketch-O-Tron | Landscape | ok | 416 | 190s | 317 | 452 | 1.1 | 36284 |
| Sketch-O-Tron | High Contrast | ok | 3569 | 894s | 265 | 810 | 1.3 | 36284 |
| Sketch-O-Tron | Fine Detail | ok | 5400 | 951s | 271 | 1301 | 1.9 | 30008 |
| Sketch-O-Tron | Line Art | ok | 79 | 72s | 318 | 51 | 1.0 | 30008 |
| Sketch-O-Tron | Logo | ok | 78 | 70s | 268 | 37 | 1.0 | 30008 |
| Sketch-O-Tron | Halftone Portrait | ok | 1150 | 390s | 270 | 286 | 1.0 | 30008 |
| Sketch-O-Tron | Crosshatched Sketch | ok | 1101 | 482s | 268 | 701 | 1.2 | 30008 |
| Rings | Photograph | ok | 4849 | 961s | 270 | 979 | 1.6 | 30008 |
| Rings | Portrait | ok | 661 | 762s | 271 | 1302 | 2.0 | 30008 |
| Rings | Landscape | ok | 1153 | 407s | 355 | 1379 | 2.2 | 28744 |
| Rings | High Contrast | ok | 5288 | 1123s | 264 | 1269 | 1.8 | 28744 |
| Rings | Fine Detail | ok | 7436 | 1102s | 272 | 1673 | 2.3 | 28744 |
| Rings | Line Art | ok | 427 | 175s | 359 | 534 | 1.2 | 28744 |
| Rings | Logo | ok | 540 | 175s | 264 | 531 | 1.2 | 28744 |
| Rings | Halftone Portrait | ok | 2106 | 616s | 271 | 417 | 1.0 | 28744 |
| Rings | Crosshatched Sketch | ok | 1505 | 573s | 263 | 1313 | 1.8 | 28744 |
| Mountains | Photograph | ok | 4392 | 905s | 269 | 1032 | 1.7 | 28744 |
| Mountains | Portrait | ok | 310 | 393s | 269 | 525 | 1.2 | 28744 |
| Mountains | Landscape | ok | 324 | 133s | 318 | 444 | 1.1 | 28744 |
| Mountains | High Contrast | ok | 3388 | 927s | 264 | 902 | 1.6 | 28744 |
| Mountains | Fine Detail | ok | 7034 | 1059s | 269 | 1689 | 2.3 | 28496 |
| Mountains | Line Art | ok | 106 | 50s | 316 | 74 | 0.9 | 28496 |
| Mountains | Logo | ok | 31 | 25s | 270 | 22 | 0.5 | 28496 |
| Mountains | Halftone Portrait | ok | 1629 | 505s | 268 | 351 | 1.0 | 28496 |
| Mountains | Crosshatched Sketch | ok | 424 | 304s | 262 | 441 | 1.1 | 28496 |
| Sphere | Photograph | ok | 2399 | 554s | 271 | 452 | 1.0 | 28496 |
| Sphere | Portrait | ok | 159 | 221s | 272 | 367 | 1.2 | 28496 |
| Sphere | Landscape | ok | 227 | 92s | 339 | 224 | 1.0 | 28496 |
| Sphere | High Contrast | ok | 1977 | 655s | 264 | 419 | 1.0 | 28496 |
| Sphere | Fine Detail | ok | 4736 | 778s | 271 | 946 | 1.5 | 28496 |
| Sphere | Line Art | ok | 37 | 24s | 341 | 35 | 1.0 | 28496 |
| Sphere | Logo | ok | 55 | 20s | 264 | 22 | 0.5 | 28496 |
| Sphere | Halftone Portrait | ok | 741 | 249s | 268 | 200 | 1.0 | 28496 |
| Sphere | Crosshatched Sketch | ok | 252 | 158s | 263 | 177 | 1.0 | 28496 |

## Densest settings on the device

`firmware/devtool.py dense wifi` and `dense nowifi` (2026-11-24/25): every
algorithm with every style it can be drawn in (17 combinations), every
setting at the value that produces the most marks and strokes (detail 10,
simplification 0, maximum quality, spacing 1 to 3, four hatch layers, four
sketch passes, stipple density 100 %), on each of the four samples: 68
conversions per Wi-Fi state, each from the same start of the device. All 68
succeed in both states, without a restart. Movements are the range over
the four samples; the time is the longest of the four, measured from the
host.

| Algorithm | Style | Wi-Fi on: movements | longest (s) | Wi-Fi off: movements | longest (s) |
|---|---|---:|---:|---:|---:|
| threshold | raster | 3824–9727 | 2.7 | 7703–19427 | 4.6 |
| threshold | connected | 1218–3602 | 5.5 | 2481–7354 | 11.0 |
| threshold | outline | 68–962 | 1.6 | 95–1546 | 2.2 |
| floyd | raster | 6488–11619 | 2.8 | 13195–23638 | 5.7 |
| floyd | connected | 1935–3630 | 5.7 | 4170–7498 | 11.9 |
| bayer | raster | 6613–11757 | 3.0 | 13392–23876 | 5.5 |
| bayer | connected | 1736–3531 | 6.2 | 3669–7626 | 12.2 |
| halftone | raster | 8429–16307 | 3.7 | 17392–32373 | 7.8 |
| halftone | connected | 3145–5720 | 1.9 | 6434–11330 | 4.8 |
| stipple | connected | 1224–1529 | 2.9 | 2488–3480 | 6.1 |
| contour | outline | 185–1435 | 2.0 | 265–2118 | 3.3 |
| contour | sketch | 2730–9385 | 9.1 | 4117–13780 | 13.4 |
| contour | outline_shade | 565–2240 | 3.9 | 944–3356 | 6.0 |
| grayscale | raster | 5760–15514 | 3.6 | 19853–32666 | 7.5 |
| grayscale | crosshatch | 251–805 | 2.5 | 389–1238 | 3.8 |
| grayscale | sketch | 2730–9385 | 9.1 | 4117–13780 | 13.3 |
| grayscale | outline_shade | 565–2240 | 3.7 | 944–3356 | 5.7 |

Lowest free heap of the whole sweep: 14.2 KB with Wi-Fi on, 17.2 KB with
Wi-Fi off (both during the stippling). With Wi-Fi on the stippling placed
1,535 points and the note on the conversion said so; with Wi-Fi off the
stippled drawings had 2,488 to 3,480 movements. The Wi-Fi-on column is from the final firmware. The
Wi-Fi-off column is from the build before the last correction (a scratch
file was removed while still open, which left the file behind until the
next conversion; results are not affected); one sample was repeated with
Wi-Fi on through `devtool.py dense` afterwards. An earlier build that
computed a connected path through integer divisions ran long enough to
trip the 5 s task watchdog and restarted the device; the tour no longer
divides, and the conversion task now yields a tick every 250 ms.

## Long drawings on the device

`tmp/measure_long_path.py` (2026-11-24): the densest drawing the device
offers — profile Fine Detail with detail 10, line spacing 1 and path
simplification 0 — for each of the four samples, then the path saved as a
job, the job validated on the device and deleted. "Path" includes writing
the scratch file; "Save" is writing and validating the job file.

| Wi-Fi | Artwork | Movements | Path (ms) | Save (s) | Job file | Min free heap |
|---|---|---:|---:|---:|---:|---:|
| on (112 px) | Sketch-O-Tron | 8,091 | 1554 | 1.9 | 17,343 bytes | 35.2 KB |
| on | Rings | 11,619 | 2072 | 2.0 | 24,366 bytes | 34.9 KB |
| on | Mountains | 10,729 | 2093 | 2.3 | 22,617 bytes | 34.9 KB |
| on | Sphere | 6,488 | 1111 | 1.3 | 14,187 bytes | 34.9 KB |
| off (160 px) | Sketch-O-Tron | 16,365 | 3133 | 2.6 | 33,900 bytes | 41.3 KB |
| off | Rings | 23,638 | 4082 | 2.5 | 48,404 bytes | 41.3 KB |
| off | Mountains | 21,834 | 4149 | 3.0 | 44,810 bytes | 40.5 KB |
| off | Sphere | 13,195 | 2500 | 2.6 | 27,582 bytes | 40.5 KB |

All sixteen steps succeeded and every job validated. These are the cases
that failed before with "more than 4000 points" (Wi-Fi on) or "more than
8000 points". For the "off" rows the access point was switched off at run
time, not at start-up (free heap 140 KB before the first conversion).

23,638 movements is the longest path the device's own conversions produce
at its 160-pixel working width. Longer paths were exercised in the tests
only: 150,000 points through the scratch file and back, a plan of more
than 100,000 points compared point for point with the in-memory planner, and a store that
is too full (`pathstore_*`, `drawing_streamed_planning_equals_planning_in_memory`,
`app_path_too_long_for_free_storage_is_refused_with_the_reason`). Running
out of storage was not provoked on the board.

On 2026-11-23, after the benchmark of that day and with Wi-Fi still on, a
Photograph conversion (3,453 movements) was followed by downloads of the before/after previews (4.6 KB
and 1.3 KB), the path (13.8 KB), the artwork image and thumbnail, the
profile list, the parameter schema, status and diagnostics, and saving the
job (8,050 bytes): all succeeded.

## Workflow on the device

Recorded run of `tmp/device-workflow.py` logic over the console (start from
a factory reset; simulated-motor profile):

```text
PASS boots with motion unavailable (no motor hardware) 
PASS position invalid at start-up 
PASS Wi-Fi off by default 
PASS control acquired by the serial session 
PASS jog refused without motor hardware {'error': {'code': 'unsupported', 'message': 'No motor hardware is configured'}}
PASS demo machine profile selected 
PASS motion available, reported as simulated 
PASS four sample artworks in the internal library 
PASS path generated on the device {'width': 560, 'height': 400, 'points': 448, 'movements': 447, 'length': 14939.9, 'connector_length': 5244.26, 'dire
PASS job saved to flash 2137
PASS start refused without an origin The position is not valid: jog to the start and set a drawing origin
PASS jog accepted 
PASS motor counters after jog {'x': 80, 'y': 40}
PASS origin set, counters untouched 
PASS jog outside the travel limits refused 
PASS drawing started 
PASS drawing progresses {'percent': 3, 'done': 14, 'total': 447, 'elapsed_seconds': 4.086, 'remaining_seconds': 210.55, 'speed': 72}
PASS pause holds 
PASS resume continues 
PASS restart logs the interruption 
PASS job marked interrupted 
PASS position invalid after restart The previous drawing was interrupted by a restart; erase, reposition and set a new origin
PASS nothing moved after restart: never resumes 
PASS resume refused after interruption 
PASS start refused until re-prepared and re-origined The job is interrupted; prepare it again
PASS artwork, job and settings survived the restart 
PASS after loading the job and setting a new origin it starts again 
PASS stop ends the job 
PASS a stopped job cannot continue 
PASS reloaded, returned to the origin, started again 
PASS drawing completes on the device completed in 218s (estimate 217s)
```

The drawing (447 movements, 14,940 units) took **218 s against an estimate
of 217 s**. Free heap while drawing was 146 KB.

```text
PASS touchscreen navigation on the device by injected taps: browser > detail > prepare > detail > browser > main > settings > settings_page > settings > main > manual
artwork selected by touch: art-0004 has_path True job prepared
```

(Taps were injected through the console; they go through the same LVGL
input path as the touch panel.)

## Desktop

`sketch-o-tron-sim bench` (Release). Processing is conversion plus path
generation for one image; times below 1 ms are at the clock's resolution.

### Desktop limits (working width <= 280 px, path <= 400000 points)

| Image | Profile | Movements | Path length (units) | Joins (units) | Est. drawing time | Processing (ms) | Job size |
|---|---|---:|---:|---:|---:|---:|---:|
| fine_texture | Photograph | 11933 | 59990 | 391 | 32m 52s | 3.5 | 24.4 KB |
| fine_texture | Portrait | 637 | 48157 | 16073 | 11m 28s | 1.0 | 2.6 KB |
| fine_texture | Landscape | 145 | 2975 | 1881 | 44s | 1.3 | 1.4 KB |
| fine_texture | High Contrast | 16950 | 81707 | 394 | 45m 05s | 8.7 | 34.2 KB |
| fine_texture | Fine Detail | 44365 | 105336 | 399 | 1h 04m | 26.2 | 87.7 KB |
| fine_texture | Line Art | - | - | - | - | - | refused: invalid_argument |
| fine_texture | Logo | 7571 | 46740 | 8288 | 17m 01s | 3.2 | 15.9 KB |
| fine_texture | Halftone Portrait | 5798 | 52806 | 316 | 21m 28s | 1.8 | 12.4 KB |
| fine_texture | Crosshatched Sketch | 475 | 22609 | 7365 | 5m 24s | 1.0 | 2.1 KB |
| geometric | Photograph | 8524 | 55333 | 391 | 27m 06s | 2.7 | 17.7 KB |
| geometric | Portrait | 1769 | 99985 | 59775 | 23m 48s | 1.1 | 5.0 KB |
| geometric | Landscape | 2478 | 41809 | 7773 | 10m 45s | 1.7 | 6.0 KB |
| geometric | High Contrast | 10948 | 63346 | 394 | 30m 56s | 3.5 | 22.5 KB |
| geometric | Fine Detail | 27380 | 103119 | 399 | 59m 59s | 12.5 | 54.6 KB |
| geometric | Line Art | 870 | 18358 | 2327 | 4m 44s | 1.3 | 2.8 KB |
| geometric | Logo | 894 | 19965 | 3361 | 5m 05s | 1.0 | 2.9 KB |
| geometric | Halftone Portrait | 5109 | 46452 | 302 | 18m 35s | 1.8 | 11.1 KB |
| geometric | Crosshatched Sketch | 3964 | 70806 | 33287 | 17m 13s | 1.6 | 9.0 KB |
| high_contrast | Photograph | 6133 | 57032 | 391 | 26m 09s | 3.1 | 13.1 KB |
| high_contrast | Portrait | 608 | 61891 | 10534 | 14m 55s | 0.8 | 2.7 KB |
| high_contrast | Landscape | 417 | 8690 | 2198 | 2m 08s | 1.0 | 1.9 KB |
| high_contrast | High Contrast | 9079 | 64461 | 394 | 30m 55s | 4.4 | 18.9 KB |
| high_contrast | Fine Detail | 23453 | 102551 | 399 | 59m 11s | 16.4 | 47.0 KB |
| high_contrast | Line Art | 116 | 2335 | 842 | 35s | 0.9 | 1.3 KB |
| high_contrast | Logo | 127 | 2757 | 467 | 40s | 0.7 | 1.3 KB |
| high_contrast | Halftone Portrait | 3036 | 32990 | 373 | 12m 35s | 1.3 | 7.0 KB |
| high_contrast | Crosshatched Sketch | 731 | 36159 | 7075 | 8m 43s | 1.0 | 2.8 KB |
| landscape | Photograph | 6265 | 37461 | 391 | 16m 48s | 1.9 | 13.3 KB |
| landscape | Portrait | 352 | 22191 | 8950 | 5m 34s | 0.8 | 1.9 KB |
| landscape | Landscape | 577 | 9362 | 2054 | 2m 28s | 1.1 | 2.2 KB |
| landscape | High Contrast | 4181 | 47014 | 394 | 18m 11s | 2.3 | 9.3 KB |
| landscape | Fine Detail | 29200 | 78848 | 399 | 40m 18s | 10.1 | 58.1 KB |
| landscape | Line Art | 126 | 2251 | 639 | 36s | 0.9 | 1.3 KB |
| landscape | Logo | 93 | 1679 | 206 | 24s | 0.7 | 1.3 KB |
| landscape | Halftone Portrait | 2948 | 26428 | 344 | 10m 36s | 1.3 | 6.9 KB |
| landscape | Crosshatched Sketch | 725 | 18468 | 7247 | 4m 38s | 1.0 | 2.6 KB |
| line_drawing | Photograph | 1028 | 23216 | 391 | 6m 24s | 0.7 | 3.2 KB |
| line_drawing | Portrait | 62 | 4744 | 4430 | 1m 09s | 0.8 | 1.2 KB |
| line_drawing | Landscape | 661 | 10943 | 1290 | 2m 50s | 1.1 | 2.4 KB |
| line_drawing | High Contrast | 1014 | 33857 | 394 | 8m 55s | 0.6 | 3.2 KB |
| line_drawing | Fine Detail | 2944 | 54752 | 399 | 18m 40s | 1.5 | 7.0 KB |
| line_drawing | Line Art | 245 | 5857 | 1047 | 1m 29s | 1.0 | 1.6 KB |
| line_drawing | Logo | 169 | 3830 | 1153 | 1m 00s | 0.7 | 1.4 KB |
| line_drawing | Halftone Portrait | 929 | 6792 | 103 | 2m 43s | 0.8 | 2.9 KB |
| line_drawing | Crosshatched Sketch | 461 | 8262 | 3291 | 2m 05s | 2.1 | 2.0 KB |
| logo | Photograph | 4614 | 45610 | 391 | 19m 50s | 4.0 | 10.1 KB |
| logo | Portrait | 729 | 64403 | 30674 | 15m 26s | 1.8 | 3.0 KB |
| logo | Landscape | 587 | 12515 | 3271 | 3m 01s | 2.1 | 2.2 KB |
| logo | High Contrast | 6219 | 53916 | 394 | 23m 18s | 5.1 | 13.3 KB |
| logo | Fine Detail | 16522 | 86775 | 399 | 45m 51s | 19.0 | 33.4 KB |
| logo | Line Art | 107 | 4317 | 772 | 1m 03s | 1.9 | 1.3 KB |
| logo | Logo | 101 | 4294 | 768 | 1m 01s | 1.5 | 1.3 KB |
| logo | Halftone Portrait | 2526 | 25640 | 262 | 9m 56s | 2.4 | 6.0 KB |
| logo | Crosshatched Sketch | 1594 | 39541 | 17658 | 9m 28s | 2.2 | 4.3 KB |
| low_contrast | Photograph | 10511 | 48980 | 391 | 25m 42s | 5.7 | 21.6 KB |
| low_contrast | Portrait | 157 | 24352 | 3076 | 5m 48s | 1.7 | 1.5 KB |
| low_contrast | Landscape | 43 | 1368 | 558 | 19s | 1.9 | 1.2 KB |
| low_contrast | High Contrast | 4004 | 45818 | 394 | 17m 30s | 2.9 | 9.0 KB |
| low_contrast | Fine Detail | 42596 | 94806 | 399 | 55m 23s | 33.1 | 84.3 KB |
| low_contrast | Line Art | - | - | - | - | - | refused: invalid_argument |
| low_contrast | Logo | 77 | 1439 | 364 | 21s | 1.4 | 1.2 KB |
| low_contrast | Halftone Portrait | 5798 | 48628 | 316 | 20m 14s | 3.7 | 12.4 KB |
| low_contrast | Crosshatched Sketch | 166 | 16640 | 1874 | 3m 57s | 1.8 | 1.5 KB |
| photo_detail | Photograph | 9672 | 50250 | 391 | 25m 44s | 5.2 | 20.0 KB |
| photo_detail | Portrait | 972 | 74388 | 44179 | 17m 52s | 1.9 | 3.5 KB |
| photo_detail | Landscape | 1825 | 25979 | 8069 | 6m 59s | 3.3 | 4.6 KB |
| photo_detail | High Contrast | 8549 | 59141 | 394 | 27m 31s | 5.7 | 17.9 KB |
| photo_detail | Fine Detail | 39462 | 95431 | 399 | 55m 13s | 25.0 | 78.2 KB |
| photo_detail | Line Art | 607 | 9883 | 3035 | 2m 41s | 2.5 | 2.3 KB |
| photo_detail | Logo | 836 | 10340 | 2659 | 2m 51s | 1.9 | 2.7 KB |
| photo_detail | Halftone Portrait | 5332 | 46509 | 303 | 18m 54s | 3.9 | 11.5 KB |
| photo_detail | Crosshatched Sketch | 2619 | 51233 | 26944 | 12m 36s | 2.9 | 6.3 KB |
| portrait | Photograph | 8785 | 42893 | 391 | 21m 04s | 5.3 | 18.2 KB |
| portrait | Portrait | 431 | 43386 | 20918 | 10m 30s | 1.8 | 2.2 KB |
| portrait | Landscape | 469 | 8482 | 3052 | 2m 08s | 2.1 | 2.0 KB |
| portrait | High Contrast | 3964 | 45230 | 394 | 17m 10s | 3.1 | 8.9 KB |
| portrait | Fine Detail | 38055 | 86037 | 399 | 47m 03s | 25.2 | 75.4 KB |
| portrait | Line Art | 108 | 2309 | 888 | 35s | 1.9 | 1.3 KB |
| portrait | Logo | 127 | 2481 | 744 | 38s | 1.4 | 1.3 KB |
| portrait | Halftone Portrait | 5207 | 40339 | 316 | 16m 54s | 3.3 | 11.3 KB |
| portrait | Crosshatched Sketch | 755 | 22640 | 8859 | 5m 30s | 2.0 | 2.7 KB |

### ESP32 (embedded) limits (working width <= 160 px, path <= 8000 points)

| Image | Profile | Movements | Path length (units) | Joins (units) | Est. drawing time | Processing (ms) | Job size |
|---|---|---:|---:|---:|---:|---:|---:|
| fine_texture | Photograph | - | - | - | - | - | refused: too_large |
| fine_texture | Portrait | 377 | 42691 | 13653 | 10m 10s | 1.5 | 2.1 KB |
| fine_texture | Landscape | 100 | 2535 | 1537 | 37s | 1.8 | 1.3 KB |
| fine_texture | High Contrast | - | - | - | - | - | refused: too_large |
| fine_texture | Fine Detail | - | - | - | - | - | refused: too_large |
| fine_texture | Line Art | 2 | 951 | 555 | 13s | 1.3 | 1.1 KB |
| fine_texture | Logo | 3742 | 28798 | 5675 | 9m 37s | 3.3 | 8.4 KB |
| fine_texture | Halftone Portrait | 4439 | 46494 | 285 | 18m 03s | 2.9 | 9.8 KB |
| fine_texture | Crosshatched Sketch | 307 | 18609 | 5422 | 4m 26s | 1.7 | 1.8 KB |
| geometric | Photograph | - | - | - | - | - | refused: too_large |
| geometric | Portrait | 1461 | 86736 | 53262 | 20m 39s | 1.9 | 4.3 KB |
| geometric | Landscape | 2228 | 40779 | 7386 | 10m 35s | 3.0 | 5.5 KB |
| geometric | High Contrast | - | - | - | - | - | refused: too_large |
| geometric | Fine Detail | - | - | - | - | - | refused: too_large |
| geometric | Line Art | 808 | 18200 | 2591 | 4m 45s | 1.9 | 2.7 KB |
| geometric | Logo | 688 | 18796 | 2682 | 4m 46s | 1.5 | 2.5 KB |
| geometric | Halftone Portrait | 4029 | 41453 | 260 | 15m 58s | 3.0 | 9.0 KB |
| geometric | Crosshatched Sketch | 3288 | 63986 | 30198 | 15m 40s | 2.8 | 7.6 KB |
| high_contrast | Photograph | 6133 | 57032 | 391 | 26m 09s | 6.5 | 13.1 KB |
| high_contrast | Portrait | 528 | 53681 | 9103 | 12m 57s | 1.4 | 2.5 KB |
| high_contrast | Landscape | 381 | 8483 | 2260 | 2m 06s | 1.7 | 1.8 KB |
| high_contrast | High Contrast | - | - | - | - | - | refused: too_large |
| high_contrast | Fine Detail | - | - | - | - | - | refused: too_large |
| high_contrast | Line Art | 103 | 2636 | 930 | 40s | 1.3 | 1.3 KB |
| high_contrast | Logo | 102 | 2727 | 464 | 40s | 1.0 | 1.3 KB |
| high_contrast | Halftone Portrait | 2413 | 29330 | 371 | 10m 44s | 2.1 | 5.8 KB |
| high_contrast | Crosshatched Sketch | 666 | 32199 | 6754 | 7m 47s | 1.8 | 2.6 KB |
| landscape | Photograph | 6265 | 37461 | 391 | 16m 48s | 3.9 | 13.3 KB |
| landscape | Portrait | 304 | 19679 | 8108 | 4m 55s | 1.4 | 1.8 KB |
| landscape | Landscape | 521 | 9115 | 2029 | 2m 26s | 1.8 | 2.1 KB |
| landscape | High Contrast | 4181 | 47014 | 394 | 18m 11s | 4.7 | 9.3 KB |
| landscape | Fine Detail | - | - | - | - | - | refused: too_large |
| landscape | Line Art | 113 | 2477 | 658 | 40s | 1.3 | 1.3 KB |
| landscape | Logo | 80 | 1661 | 205 | 25s | 1.0 | 1.2 KB |
| landscape | Halftone Portrait | 2282 | 23562 | 307 | 9m 02s | 2.1 | 5.6 KB |
| landscape | Crosshatched Sketch | 585 | 15966 | 5905 | 4m 02s | 1.7 | 2.3 KB |
| line_drawing | Photograph | 1028 | 23216 | 391 | 6m 24s | 1.5 | 3.2 KB |
| line_drawing | Portrait | 22 | 1424 | 1284 | 21s | 1.4 | 1.1 KB |
| line_drawing | Landscape | 520 | 10306 | 833 | 2m 39s | 1.9 | 2.1 KB |
| line_drawing | High Contrast | 1014 | 33857 | 394 | 8m 55s | 1.2 | 3.2 KB |
| line_drawing | Fine Detail | 1394 | 34040 | 394 | 11m 20s | 1.5 | 3.9 KB |
| line_drawing | Line Art | 209 | 5360 | 651 | 1m 22s | 1.4 | 1.5 KB |
| line_drawing | Logo | 52 | 2208 | 958 | 33s | 1.0 | 1.2 KB |
| line_drawing | Halftone Portrait | 731 | 6124 | 129 | 2m 20s | 1.3 | 2.5 KB |
| line_drawing | Crosshatched Sketch | 294 | 6327 | 1534 | 1m 36s | 1.7 | 1.7 KB |
| logo | Photograph | 4614 | 45610 | 391 | 19m 50s | 4.0 | 10.1 KB |
| logo | Portrait | 609 | 56166 | 27171 | 13m 28s | 1.5 | 2.6 KB |
| logo | Landscape | 475 | 12008 | 3113 | 2m 53s | 1.8 | 2.0 KB |
| logo | High Contrast | 6219 | 53916 | 394 | 23m 18s | 5.2 | 13.3 KB |
| logo | Fine Detail | 6608 | 54331 | 394 | 25m 13s | 5.5 | 14.0 KB |
| logo | Line Art | 84 | 4281 | 766 | 1m 02s | 1.3 | 1.3 KB |
| logo | Logo | 78 | 4264 | 764 | 1m 01s | 1.0 | 1.2 KB |
| logo | Halftone Portrait | 1924 | 21916 | 200 | 8m 12s | 1.9 | 4.9 KB |
| logo | Crosshatched Sketch | 1323 | 34910 | 15807 | 8m 21s | 1.8 | 3.8 KB |
| low_contrast | Photograph | - | - | - | - | - | refused: too_large |
| low_contrast | Portrait | 137 | 21347 | 2903 | 5m 06s | 1.4 | 1.5 KB |
| low_contrast | Landscape | 65 | 1620 | 650 | 23s | 1.6 | 1.2 KB |
| low_contrast | High Contrast | 4004 | 45818 | 394 | 17m 30s | 2.9 | 9.0 KB |
| low_contrast | Fine Detail | - | - | - | - | - | refused: too_large |
| low_contrast | Line Art | 2 | 951 | 555 | 13s | 1.2 | 1.1 KB |
| low_contrast | Logo | 55 | 1425 | 367 | 21s | 1.0 | 1.2 KB |
| low_contrast | Halftone Portrait | 4439 | 42831 | 285 | 17m 02s | 2.8 | 9.8 KB |
| low_contrast | Crosshatched Sketch | 145 | 14736 | 1868 | 3m 30s | 1.4 | 1.4 KB |
| photo_detail | Photograph | - | - | - | - | - | refused: too_large |
| photo_detail | Portrait | 772 | 64326 | 38448 | 15m 27s | 1.6 | 3.0 KB |
| photo_detail | Landscape | 1525 | 24233 | 7032 | 6m 28s | 2.7 | 4.1 KB |
| photo_detail | High Contrast | - | - | - | - | - | refused: too_large |
| photo_detail | Fine Detail | - | - | - | - | - | refused: too_large |
| photo_detail | Line Art | 505 | 9817 | 2866 | 2m 38s | 1.7 | 2.1 KB |
| photo_detail | Logo | 632 | 9345 | 2148 | 2m 32s | 1.4 | 2.3 KB |
| photo_detail | Halftone Portrait | 4140 | 40389 | 258 | 15m 50s | 3.1 | 9.2 KB |
| photo_detail | Crosshatched Sketch | 2103 | 45908 | 24113 | 11m 17s | 2.4 | 5.3 KB |
| portrait | Photograph | - | - | - | - | - | refused: too_large |
| portrait | Portrait | 367 | 37021 | 17750 | 8m 58s | 1.5 | 2.1 KB |
| portrait | Landscape | 368 | 7552 | 2510 | 1m 53s | 1.7 | 1.8 KB |
| portrait | High Contrast | 3964 | 45230 | 394 | 17m 10s | 3.2 | 8.9 KB |
| portrait | Fine Detail | - | - | - | - | - | refused: too_large |
| portrait | Line Art | 82 | 3022 | 1258 | 45s | 1.3 | 1.2 KB |
| portrait | Logo | 96 | 2478 | 832 | 37s | 1.0 | 1.3 KB |
| portrait | Halftone Portrait | 4071 | 35832 | 285 | 14m 25s | 2.6 | 9.0 KB |
| portrait | Crosshatched Sketch | 625 | 19926 | 7825 | 4m 51s | 1.6 | 2.4 KB |

Peak resident memory of the benchmark process: 6804 KB (desktop; includes all images held at once).


### The line drawing (Lines), host, 2026-12-05

`build/req017-release/sketch-o-tron-sim bench --images tests/image_regression/images` (Release, Intel Core Ultra 7
255H, one thread), REQ-CHAT-20261205-017 step 6 (after the line drawing was placed exactly in the area: these
replace the step 5 figures): the Lines profile and, from the same run, Photograph. With the desktop limits the line
drawing runs at Tier 1; with the ESP32 limits the bench has no free-heap figure, so its work memory is the 24 KiB
default and the tier is 3 (K = 0.75). "Joins" are the planner's, here the way in along the border: the route's own
joins across paper are part of its one line. Processing is framing, the line drawing (stages A-C), the route and the
planning. The bench's drawing area is 560 x 400 units with no margin.

Desktop limits (Tier 1):

| Image | Profile | Movements | Path length (units) | Joins (units) | Est. drawing time | Processing (ms) | Job size |
|---|---|---:|---:|---:|---:|---:|---:|
| fine_texture | Lines | 31214 | 159437 | 131 | 56m 41s | 128.7 | 62.4 KB |
| fine_texture | Photograph | 11933 | 59990 | 391 | 32m 52s | 3.3 | 24.4 KB |
| geometric | Lines | 9741 | 107610 | 82 | 34m 58s | 111.4 | 20.2 KB |
| geometric | Photograph | 8524 | 55333 | 391 | 27m 06s | 3.1 | 17.7 KB |
| high_contrast | Lines | 1033 | 68651 | 712 | 16m 58s | 50.2 | 3.5 KB |
| high_contrast | Photograph | 6133 | 57032 | 391 | 26m 09s | 3.6 | 13.1 KB |
| landscape | Lines | 893 | 34914 | 524 | 8m 55s | 30.1 | 3.0 KB |
| landscape | Photograph | 6265 | 37461 | 391 | 16m 48s | 2.1 | 13.3 KB |
| line_drawing | Lines | 973 | 7313 | 695 | 2m 24s | 17.1 | 3.0 KB |
| line_drawing | Photograph | 1028 | 23216 | 391 | 6m 24s | 0.8 | 3.2 KB |
| logo | Lines | 1795 | 50677 | 188 | 13m 34s | 35.7 | 4.9 KB |
| logo | Photograph | 4614 | 45610 | 391 | 19m 50s | 2.8 | 10.1 KB |
| low_contrast | Lines | 403 | 68443 | 89 | 16m 18s | 167.0 | 2.2 KB |
| low_contrast | Photograph | 10511 | 48980 | 391 | 25m 42s | 3.0 | 21.6 KB |
| photo_detail | Lines | 7426 | 95132 | 78 | 27m 44s | 95.5 | 15.9 KB |
| photo_detail | Photograph | 9672 | 50250 | 391 | 25m 44s | 3.2 | 20.0 KB |
| portrait | Lines | 1331 | 36330 | 800 | 9m 34s | 36.6 | 4.0 KB |
| portrait | Photograph | 8785 | 42893 | 391 | 21m 04s | 2.9 | 18.2 KB |

ESP32 limits (Tier 3):

| Image | Profile | Movements | Path length (units) | Joins (units) | Est. drawing time | Processing (ms) | Job size |
|---|---|---:|---:|---:|---:|---:|---:|
| fine_texture | Lines | 32391 | 171317 | 53 | 1h 02m | 122.0 | 64.7 KB |
| fine_texture | Photograph | 11933 | 59990 | 391 | 32m 52s | 3.1 | 24.4 KB |
| geometric | Lines | 10003 | 108314 | 85 | 35m 36s | 75.6 | 20.7 KB |
| geometric | Photograph | 8524 | 55333 | 391 | 27m 06s | 2.9 | 17.7 KB |
| high_contrast | Lines | 1145 | 74498 | 790 | 18m 29s | 30.8 | 3.8 KB |
| high_contrast | Photograph | 6133 | 57032 | 391 | 26m 09s | 3.8 | 13.1 KB |
| landscape | Lines | 1076 | 37778 | 751 | 9m 49s | 21.5 | 3.4 KB |
| landscape | Photograph | 6265 | 37461 | 391 | 16m 48s | 2.3 | 13.3 KB |
| line_drawing | Lines | 995 | 7186 | 166 | 2m 25s | 12.5 | 3.0 KB |
| line_drawing | Photograph | 1028 | 23216 | 391 | 6m 24s | 0.8 | 3.2 KB |
| logo | Lines | 2006 | 54204 | 168 | 14m 39s | 26.4 | 5.3 KB |
| logo | Photograph | 4614 | 45610 | 391 | 19m 50s | 2.4 | 10.1 KB |
| low_contrast | Lines | 432 | 73412 | 124 | 17m 32s | 77.7 | 2.3 KB |
| low_contrast | Photograph | 10511 | 48980 | 391 | 25m 42s | 2.9 | 21.6 KB |
| photo_detail | Lines | 7332 | 94561 | 118 | 27m 42s | 66.1 | 15.7 KB |
| photo_detail | Photograph | 9672 | 50250 | 391 | 25m 44s | 3.1 | 20.0 KB |
| portrait | Lines | 1245 | 35230 | 275 | 9m 16s | 22.5 | 3.8 KB |
| portrait | Photograph | 8785 | 42893 | 391 | 21m 04s | 2.9 | 18.2 KB |

The line drawing takes 13-167 ms on the host where Photograph takes 1-4 ms. At the default, uncalibrated speed it
is drawn in 2.4 to 62 minutes (Photograph: 6 to 33 minutes), with fewer movements than Photograph on seven of the nine
pictures (more on `fine_texture` and `geometric`).

### The line drawing per tier, host, and an estimate for the board (2026-12-05)

`sot-art-lab score-lines --jobs FILE --threads 1` (Release, the same host, one thread), REQ-CHAT-20261205-017 step 6:
each picture's stored copy through the device's pipeline with exactly each tier's work memory, the owner's machine
(559 x 388 units, margin 20). The stage times come from the pipeline's trace: framing, stages A-C (`lines`), the route
and the planning (in memory: the host writes no scratch files here). The accuracy of the same drawings is in
`docs/audits/line-drawing-on-device.md` section 12. Milliseconds, mean / maximum:

The 24 gallery pictures of the design study:

| Tier | Framing | Lines and tone (A-C) | Route | Planning | Total |
|---|---:|---:|---:|---:|---:|
| 1 | 0.2 / 0.2 | 17.3 / 43.2 | 25.3 / 72.8 | 0.8 / 1.7 | 43.6 / 95.4 |
| 2 | 0.2 / 0.3 | 17.0 / 40.9 | 16.8 / 43.4 | 0.8 / 1.6 | 34.9 / 74.1 |
| 3 | 0.2 / 0.3 | 10.9 / 24.3 | 18.3 / 55.5 | 0.8 / 1.9 | 30.2 / 71.2 |
| 4 | 0.2 / 0.3 | 5.7 / 11.6 | 15.8 / 45.0 | 0.8 / 1.8 | 22.5 / 55.6 |
| 5 | 0.2 / 0.3 | 3.5 / 8.5 | 13.5 / 34.2 | 1.0 / 2.5 | 18.2 / 44.9 |

The four bundled samples (`sot-art-lab export-samples`: as the device stores them):

| Tier | Framing | Lines and tone (A-C) | Route | Planning | Total |
|---|---:|---:|---:|---:|---:|
| 1 | 0.2 / 0.3 | 25.4 / 30.4 | 10.8 / 28.9 | 0.4 / 0.7 | 36.9 / 54.9 |
| 2 | 0.2 / 0.2 | 23.1 / 30.4 | 8.3 / 19.5 | 0.4 / 0.8 | 32.0 / 45.6 |
| 3 | 0.3 / 0.3 | 13.0 / 17.9 | 10.2 / 23.5 | 0.4 / 0.8 | 23.8 / 39.2 |
| 4 | 0.3 / 0.3 | 5.8 / 7.4 | 11.7 / 29.5 | 0.5 / 1.0 | 18.2 / 38.2 |
| 5 | 0.2 / 0.3 | 2.8 / 3.7 | 9.2 / 20.1 | 0.5 / 0.9 | 12.7 / 24.9 |

**Estimate for the board, not a measurement.** The only board figures for the same pictures are Photograph's in
"Conversion on the device" (Wi-Fi off). The same four samples at the ESP32 limits on this host, split the same way
(fastest of 20 runs; the board's "Convert" is framing, adjustment and the algorithm, "Path" the strokes, planning and
estimate):

| Sample | Photograph, host convert / path (ms) | Board convert / path (ms) | Board / host: convert, path |
|---|---:|---:|---:|
| Sketch-O-Tron | 0.32 / 2.12 | 465 / 1823 | 1450x, 860x |
| Rings | 0.33 / 2.47 | 467 / 2307 | 1410x, 930x |
| Mountains | 0.34 / 2.70 | 466 / 2336 | 1390x, 870x |
| Sphere | 0.36 / 1.29 | 465 / 1015 | 1310x, 790x |

Nearly all of the line drawing's time is on the path side (stages A-C, the route, the planning, with the stroke IR in
scratch files on the board), so scaled by the path's 790-930x: on the four samples about 19-22 s at Tier 3 and 29-34 s
at Tier 1 (mean), up to about 50 s; on the gallery's 24 pictures about 24-28 s at Tier 3 and 34-41 s at Tier 1 (mean),
up to about 90 s. Photograph takes 1.5-2.8 s there. The ratio includes the board's file writes, so the stages that
only compute may be faster than this; step 7 measures the board.

Peak heap of the whole conversion at each tier (`memory_line_drawing_at_each_tier_converts_within_the_device_heap`,
`SOT_MEMLAB=1`; 64-bit host, Debug, the four samples at the device's limits with exactly the tier's work memory, the
path to scratch storage): Tier 1 64.1 KB, Tier 2 54.6 KB, Tiers 3-5 42.4 KB, within the 90 KiB of a conversion at
160 px. By stage (`memory_lab_prints_peaks_when_asked`, `SOT_MEMLAB_WORK` = the tier's need): framing 0 KB above the
source, stages A-C 17 KB (the canvas, held to the end as the preview) plus up to the tier's need (25-53 KB in all),
the route 26-62 KB, the planning 24-41 KB.

### The route's reads and stack after the board run of 214c9e0 (host, 2026-12-06)

On the board, 214c9e0's Lines took 77 s on Pagoda (30 s before), 124 s on Celtic Knot (68 s), 40 s on Cat (29 s) and
24 s on F-1 Jet (18 s), Wi-Fi off, first conversion (5,219 to 8,207 movements on Pagoda: the strict joins go back over
ink). Crosshatch rebooted the board on Pagoda and Cat. The host measurements below cover the fix
(REQ-CRASH-20261206-001, ADR-000221); the board has not measured it yet.

Store reads of the route. On the device the stroke IR is a scratch file on the memory card, so each read is a seek and
a read. `line_route_reads_each_stroke_about_once_with_an_arena` routes in a scratch arena, as the device does, with
and without the cache; the line is the same:

| Picture, tier | Strokes | Reads without the cache | Reads with it |
|---|---:|---:|---:|
| Portrait, Tier 2 | 571 | 13,856 | 1,142 |
| Portrait, Tier 4 | 620 | 11,542 | 951 |
| Portrait, Tier 5 | 680 | 6,924 | 1,014 |
| Fine texture, Tier 2 | 12,057 | 92,404 | 12,207 |
| Fine texture, Tier 4 | 12,474 | 113,733 | 13,911 |
| Fine texture, Tier 5 | 17,892 | 149,393 | 18,008 |

On the model of the device heap (`memory_with_the_access_point_on_a_conversion_leaves_the_network_its_reserve`, every
route of its sequence) the route makes 4.2 reads a stroke. With every part as large as a failed one halved it makes
3.3, but Lines at Tier 5 then draws 8 % more blank paper; with no such halving it makes 9.3.

Stack of one conversion (`tests/support/stack_probe.h`, the same at 24, 13 and 6 KB of work memory): Crosshatch
11.9 KB in the Debug build and 12.0 KB in the Release build (13.9 KB at 24 KB and 16.9 KB at 13 KB before, Debug),
Lines 9.6 KB, Pattern 5.2 KB. On the device (`-fstack-usage`, cyd-i2c100) the frames along the board's crash chain now
add up to about 9 KB of the task's 12,288 bytes, against about 12.4 KB before; the firmware prints the measured figure
after each conversion ("sot-process: stack never used X of 12288").

### The conversion task's stack: host probe, device frames and the board (2026-12-06, REQ-CHAT-20261206-009)

The paragraph above is the state after ADR-000221. This section is the state after ADR-000227, with the figures before
it measured again on the same day for comparison. Three kinds of figure are kept apart, because they are not the same
thing:

* **Host probe**: bytes of a painted stack used on the host (`tests/support/stack_probe.h`, GCC 13.3, x86-64). The
  host's frames are not the device's.
* **Device frames**: the frames of the firmware's own code (`pio run -e cyd-i2c100` with `-fstack-usage`, and the
  `entry` instruction of each function in the image), added up along the chain a conversion takes. The chain was found
  by tracing every call of the same conversion on the host (`-finstrument-functions`) and weighting each with the
  device's frame of that function. Nothing here ran on the board.
* **Board**: the firmware's line `sot-process: stack never used N of 12288 bytes`, read by the coordinator.

Host probe, the device's path (`stack_budget_a_conversion_task_stays_within_its_stack_budget_in_every_look`:
`Application`'s processing entry with the device's limits, arena and path store; `SOT_STACK_REPORT=1` for the whole
gallery, 288 conversions of 56 pictures; "before" is 1f7d8ff with only the test added):

| Look | Debug before | Debug now | Release before | Release now |
|---|---|---|---|---|
| Crosshatch, deepest of the gallery | 12,160 | 10,880 | 11,048 | 9,240 |
| Crosshatch, Pagoda | 12,128 | 10,848 | 11,048 | 8,896 |
| Lines, an uploaded SVG's own lines (deepest) | 12,432 | 11,152 | 11,080 | 8,984 |
| Lines, a photograph's line drawing (deepest) | 10,432 | 9,808 | 9,280 | 8,368 |
| Lines, a gallery line drawing drawn as written | 6,144 | 5,584 | 5,672 | 4,016 |
| Pattern (every picture the same) | 5,424 | 4,496 | 5,640 | 3,696 |
| Budget, one for every look | – | 11,392 | – | 9,752 |

Host probe, the pipeline alone (`join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`:
no path store, no `Application`; Pagoda, Cat, Celtic Knot and F-1 Jet at 24, 13 and 6 KB of work memory, the largest):

| Look | Debug before | Debug now | Release before | Release now |
|---|---|---|---|---|
| Crosshatch | 11,904 | 10,784 | 10,840 | 9,392 |
| Lines | 9,648 | 9,024 | 9,576 | 8,616 |
| Pattern | 5,168 | 4,400 | 5,192 | 3,592 |

Device frames (cyd-i2c100; "before" is the code of 097e104, the same in core as 1f7d8ff). "At the file-system call" is
the application's chain down to the `IFileSystem` call that is deepest; "with the deepest write" adds the most the
firmware's call graph gives below such a call (3,152 bytes below `writeFile`: an upper estimate, indirect calls
resolved by hand); "application only" is the deepest chain that calls no file system.

| Look | At the file-system call, before | now | With the deepest write, before | now | Application only, before | now |
|---|---|---|---|---|---|---|
| Crosshatch (Pagoda; the gallery's deepest now 6,640 / 9,792 / 7,872) | 8,400 | 6,608 | 11,552 | 9,760 | 9,312 | 7,648 |
| Lines, an uploaded SVG's own lines | not traced | 6,608 | not traced | 9,760 | not traced | 7,648 |
| Lines, a photograph's line drawing (Pagoda; Celtic Knot 7,504 and 7,440 application only) | 5,968 | 5,904 | 9,120 | 9,056 | 6,784 | 6,720 |
| Lines, a gallery line drawing drawn as written | not traced | 3,856 | not traced | 7,008 | not traced | 4,608 |
| Pattern | 4,960 | 3,344 | 8,112 | 6,496 | 5,872 | 4,384 |

The frames of the Crosshatch chain, before and now, are in `docs/decisions/ADR-000227-conversion-stack-stages-in-frames-of-their-own.md`.

Board (the coordinator's runs; 12,288 less the figure is the stack used):

| Firmware | Conversion | Never used | Used | Used less the application's chain |
|---|---|---|---|---|
| 88cbcf7 | Crosshatch, Pagoda (hatch angle 45, tone 50) | 1,732 | 10,556 | 2,156 |
| 097e104 | Crosshatch, Cat | 1,888 | 10,400 | 2,000 |
| 097e104 | Crosshatch, Pagoda | 1,484 | 10,804 | 2,404 |
| 097e104 | Pattern, Cat | 5,244 | 7,044 | 2,084 |
| f39efa7 (ADR-000227) | Crosshatch, Cat | 3,268 | 9,020 | 2,412 |
| f39efa7 | Crosshatch, Pagoda | 3,676 | 8,612 | 2,004 |
| f39efa7 | Pattern, Cat | 6,564 | 5,724 | 2,380 |
| f39efa7 | Pattern, Pagoda | 6,792 | 5,496 | 2,152 |

The last column is what the device adds to the host's picture: the file system below the path's write and about 200
bytes of the task's own start. It differs by 400 bytes between two pictures on one firmware. The application's chain
has the same frames at 88cbcf7 and 097e104 (every function of it, `-fstack-usage` of both builds), so the 248 bytes
between the two Pagoda figures are in that column too.

**The board after ADR-000227** (firmware f39efa7 with the shipped libraries, 2026-12-06; the coordinator's
`python3 tmp/memtest/looksnew.py f39efa7`: one start, Pattern and Crosshatch on Cat, Pagoda, Celtic Knot and F-1 Jet
with Wi-Fi off, then F-1 Jet in both with the access point on; log `looksnew-f39efa7.log` in `evidence/VER-000137/`,
with the same script's logs of 097e104 and 1f7d8ff). The lowest figure of the ten conversions is 3,268 bytes never
used, in Crosshatch on Cat (1,484 on 097e104 and 1,500 on 1f7d8ff, both in Crosshatch on Pagoda): 1,220 above the
floor of 2,048 that ADR-000227 sets. The estimates were 3,276 for Crosshatch on Pagoda, 3,680 on Cat and 6,860 for
Pattern on Cat; the board says 3,676, 3,268 and 6,564, so the two Crosshatch pictures changed places and Pattern is
about 300 bytes lower than expected, within the "some hundred bytes" a single figure was said to vary by. The other
figures the log has: Pattern 6,776 on Celtic Knot and 6,888 on F-1 Jet. The rows' last column uses the chain "now" of
the table above (6,608 for Crosshatch, 3,344 for Pattern) for both pictures, as the rows before it use one chain for
both; it is 2.0 to 2.4 KB again (2,412 on Cat, 8 bytes more than the 2,404 from which ADR-000227 derived its
floor). The movements of all ten conversions are the same as on 097e104 and 1f7d8ff (2,685,
1,296, 4,972, 2,215, 7,075, 3,225, 1,960, 390, 1,043, 239), no allocation failed and the board did not restart. Not in
this run: a Lines conversion.

Firmware size (cyd-i2c100, same toolchain and libraries, built apart from the shared build directory): 2,121,294 bytes
of flash at 1f7d8ff, 2,121,850 with this change (556 more); `firmware.bin` 2,195,232 and 2,196,352; static RAM 81,884
in both.

* Slowest desktop case: about 33 ms for 44,000 movements.
* Simulator speed: a complete 4-minute drawing runs in about 30 ms of host
  time in the headless tests; the interactive simulator offers 0.25× to 64×
  real time.
* Largest drawing in the regression set: 44,365 movements, an 88 KB job
  file (about 2 bytes per movement).
* Test suites: 87 unit, 31 integration, 14 simulator/network, 4 regression
  (81 image/profile combinations) and the browser end-to-end test; together
  under 40 s.

## Observations for the algorithms

From the regression table (`tests/image_regression/reference.tsv`, rendered
paths in `tests/image_regression/reference/`):

* Raster profiles (Photograph, High Contrast, Fine Detail) give the most
  faithful tone but the longest drawings (tens of minutes to over an hour at
  the default, uncalibrated speed) and the most movements.
* Crosshatch and outline styles are much shorter, but 25–50 % of their line
  length is joining strokes, which are visible on a real Etch A Sketch.
* Line Art produces nothing for images without sharp edges (low-contrast and
  fine-texture test images): it is refused with a message.

Drawing times assume the default machine (4 steps per unit, 90 units/s) and
say nothing about real motors.
