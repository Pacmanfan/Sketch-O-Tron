# Sketch-O-Tron — Build, Flash and Test

Two builds share the same sources: the **desktop** build (CMake: core,
simulator, tests) and the **firmware** build (PlatformIO: ESP32-2432S028R).

## Requirements

| For | Needed | Verified with |
|---|---|---|
| Desktop build | Linux, a C++17 compiler, CMake ≥ 3.16, Ninja or Make, X11 development headers (optional: without them the simulator is headless only), git and network access on the first configure (LVGL is fetched) | g++ 13.3, CMake 3.28, Ninja 1.11 |
| Firmware | PlatformIO Core 6 with the pioarduino ESP32 platform 55.03.313 (Arduino core 3.3.13); fetched automatically from `platformio.ini` | PlatformIO 6.2 |
| Browser test | Node.js ≥ 22 and Chrome or Chromium | Node 22.23, Chrome |
| Regenerating test images | Python 3 with Pillow | Pillow 12.1 |

Pinned dependencies: LVGL 9.2.2 (CMake `SOT_LVGL_VERSION`, PlatformIO
`lib_deps`), ESPAsyncWebServer 3.7.10, AsyncTCP 3.4.5, the ESP32 platform
archive by URL, and `third_party/stb` (stb_image 2.30, stb_image_write 1.16,
vendored at commit `f58f558`).

## Desktop

```bash
cmake -S . -B build/debug -G Ninja            # Debug; fetches LVGL into build/debug/_deps
cmake --build build/debug
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/release
```

Options: `-DSOT_BUILD_SIMULATOR=OFF` (core and core tests only, no LVGL),
`-DSOT_BUILD_TESTS=OFF`, `-DSOT_LVGL_DIR=<path>` (use an existing LVGL 9.2.2
tree instead of downloading).

### Simulator

```bash
build/debug/sketch-o-tron-sim                         # touchscreen window + virtual Etch A Sketch window
build/debug/sketch-o-tron-sim --wifi --port 8080      # also serve the browser interface on http://127.0.0.1:8080/
build/debug/sketch-o-tron-sim --headless --wifi       # browser interface only
build/debug/sketch-o-tron-sim --embedded-limits       # behave like the ESP32 regarding sizes
build/debug/sketch-o-tron-sim --speed 8 --data my-data --skip-setup
build/debug/sketch-o-tron-sim --full                  # start in full mode instead of the simple mode
```

Storage is a host directory (`--data`, default `sim-data`), limited to the
size of the device's filesystem. Delete it to start from a factory state.
The second window shows the virtual screen with stylus, origin and travel
limits, simulation speed, pause, single step, erase ("shake"), and the
command inspection view.

Command-line tools on the same core:

```bash
build/debug/sketch-o-tron-sim profiles
build/debug/sketch-o-tron-sim convert --image photo.jpg --profile "Portrait" --out out/ [--set contrast=30] [--embedded-limits]
build/debug/sketch-o-tron-sim screenshots --out shots/          # PNG of every touchscreen screen, then a touch-driven simple-mode session
build/debug/sketch-o-tron-sim looks --out looks/                # the simple mode's looks and control extremes on the samples (PNGs, looks.tsv)
build/debug/sketch-o-tron-sim bench --images tests/image_regression/images --out bench.md
```

## Firmware

```bash
pio run                                   # build (environment "cyd": ILI9341 panel)
pio run -t upload --upload-port /dev/ttyUSB0
pio device monitor                        # 115200 baud
pio run -e cyd-st7789                     # ST7789 panel variant (builds; not verified on hardware)
pio run -e cyd-i2c100                     # as "cyd" with the V3 motor bus at 100 kHz (the owner's board while its SDA edge is slow)
```

There is no filesystem upload step: the browser files are embedded by
`firmware/embed_web.py` at build time, and the LittleFS partition is created
and formatted by the firmware on first start. The partition table
(`firmware/partitions.csv`, ADR-000214) has one 2.5 MB application partition
and a 1.44 MB LittleFS partition; over-the-air update is not part of V1.
After every build `firmware/size_check.py` prints the image's size against
its partition; an image that does not fit is deleted and the build fails.
A firmware with a different partition table erases the internal store when
it is flashed: move it first with `firmware/flash_layout.py migrate`
(`docs/CYD_CONFIGURATION.md`, "Flash layout"). The test suite `sot_firmware`
(`firmware/build_check.py`) runs the tests of these tools
(`python3 -m unittest discover -s firmware/tests`) before it builds;
`PLATFORMIO_BUILD_DIR=build/<name>-pio` keeps a build out of the shared
`build/pio` tree.

**Flashing overwrites the board's previous firmware.** A backup of the
original contents of the development board is in
`hardware/backup/cyd-original-flash-4MB.bin`; restore it with
`esptool --port /dev/ttyUSB0 write-flash 0 hardware/backup/cyd-original-flash-4MB.bin`.

Board-specific settings (panel type, rotation, colour order, touch mapping)
are build flags described in `docs/CYD_CONFIGURATION.md`.

### Serial console and device helper

The firmware has a console on the USB serial port for bring-up and
measurement. It uses the same validated API as the browser.

```text
status | diag | heap | heapmap [<hex address> <bytes>] | tasks | lvmem | where
screen <n> | settings <category> | tap <x> <y>      switch screens / press the screen
api <METHOD> <path> [json]                           e.g. api GET /status
i2cscan | i2cdiag | mcp | mcptest <rate> <s> [...]   V3 motor bus: scan, line and wiring check, state, pulse test
```

`heap` prints the heap malloc can use and internal RAM (free, largest block,
lowest since start), the failed allocations since start (with the size of
the last; after the first failure a line `last failed allocation in <task>
at 0x... 0x...` names the task that asked and its first return addresses,
to decode with the toolchain's `addr2line -e build/pio/cyd/firmware.elf`
of the same build: `sot-process` is the conversion trying a tier or a
picture size, the Wi-Fi and IP tasks are the radio) and the last
conversion's lowest free heap per stage; `tasks` prints every task's stack
high-water mark (bytes never used), lowest first, and the conversion task's
lowest over its runs. After each conversion the console prints
`sot-process: stack never used N of 12288 bytes` and
`conversion heap (lowest free / largest block at the end): frame A/B ...`.
`heapmap` lists, per heap region, every free block of 2 KB or more and the
used blocks that keep two of them apart (at most six, 2 KB together; longer
runs are counted), each with its address, size and first 32 bytes (the
first 24 as words, all as text; with heap poisoning the first 8 are the
allocator's): a log line or a file name shows what made it, a word such as
`3f4xxxxx` or `400dxxxx` is a pointer to look up in `firmware.elf` of the same
build (`xtensa-esp32-elf-addr2line`, `nm`). After a conversion the block its
arena came from should be whole again; a small used block in the middle of
it is what keeps the largest block down. `heapmap <hex address> <bytes>`
lists every block, free or used, that starts in that range, one by one (at
most 72), the same way: a place looked at closely, such as the 20,480 bytes
the Picture screen's buffer leaves while the access point is on.

The host tests' heap model has lab switches for the same question:
`SOT_MEMLAB_TRACE=<bytes>` prints every allocation and release of at least
that size with its place in the model, `SOT_MEMLAB_STACK=",<n>,"` adds the
call stack of allocations of exactly `n` bytes (resolve with `addr2line -e`
the test binary), and the model's runs report what the conversion's task
left behind ("left by the task"). `SOT_MEMLAB=1 SOT_MEMLAB_ORDER="look:lines,
carve:21492/19456/11780,look:lines" build/debug/sot_unit_tests
memory_lab_runs` runs a sequence of looks (or profiles) on the model and
prints it; `split:<bytes>` cuts the free memory into pieces of that size,
`carve:<a>/<b>/...` leaves exactly blocks of those sizes free (a heap as the
board's `heapmap` listed it), `unsplit` undoes either; `SOT_MEMLAB_IDLE`
sets the idle free heap and `SOT_MEMLAB_WIFI=1` reports the access point on
(any value; unset it for off). With the access point on, the model's task
runner also takes the radio's frames as the conversion goes on (five
1,600-byte blocks renewed, calibrated to the board's 3,208-3,628 bytes free
of 44e3399; `SOT_MEMLAB_NORADIO=1` leaves them out). `apon` and `apoff` in
the order switch the access point on and off with what it takes on the
board (16 KB kept from its first start, the radio's 37 KB given back, the
Picture screen's buffer given up and made again, the picture read from the
card; `SOT_MEMLAB_CARDSTAYS=1` leaves the card mounted after that read),
`map` prints the model's heap map at that point (like the board's
`heapmap`; `map:<bytes>` lists the free blocks from that size and every
used one from it, with the bytes asked for), and `SOT_MEMLAB_NOTES=1` adds
each run's note and the arena and picture-read log lines.
`SOT_MEMLAB_KEPT=1` lists the blocks each conversion left on the main loop
and on its task (the runs report them as "kept"; a conversion keeps none),
`SOT_MEMLAB_NOOTHERS=1` stops the other tasks' small blocks the model makes
as a conversion goes on (the board's heap maps show none of them in the
Picture screen's buffer's place), and `SOT_MEMLAB_PICTURE=<w>x<h>` converts
a photograph of that size instead of 160 x 160 (the board's F-1 Jet is
3:2, `160x106`). `upload` in the order sends a phone's photograph (160 x
114 JPEG) to `POST /artworks` as the board's web server hands it to the
main loop, and counts what the main loop keeps of it; `pick:upload` and
`pick:start` make the looks that follow convert the uploaded picture or the
first one again.
Like ESP-IDF's TLSF (16 classes per power of two), the model gives a request
the size of its class: on the board a 25,600-byte picture takes a block of
26,624 and a 3,072-byte thumbnail one of 3,200.

`firmware/devtool.py` (run with PlatformIO's Python, which has pyserial)
wraps it: `boot`, `cmd`, `api`, and `bench`, which converts every sample
with every built-in profile on the device and prints time and heap.
Opening the serial port resets the board.

## Tests

| Suite | Binary / command | What it covers |
|---|---|---|
| Unit | `build/debug/sot_unit_tests` | JSON, CRC, RNG, logger, image algorithms, drawing styles and planner, position, motion engine, job format and state machine, storage, configuration; V3: the MCP23017 output and the step executor against the register model (`mcp_`, `executor_`) |
| Integration | `build/debug/sot_integration_tests` | the application end to end on in-memory storage (workflow, safety, restart, limits, control authority) and the browser API; V3: the motion engine and a whole drawing through the MCP23017 backend (`mcp_motion_`, `app_draws_a_job_through_the_mcp23017_backend`) |
| Simulator | `build/debug/sot_simulator_tests` | the LVGL interface driven by simulated touches, the virtual screen, HTTP and WebSocket over real sockets, command-line tools |
| Image regression | `build/debug/sot_image_regression` | nine images × ten profiles against stored references |
| Browser | `node tests/web/e2e.mjs build/debug/sketch-o-tron-sim [screenshot-dir]` | the real web UI in headless Chrome against a headless simulator |
| Electrical | `python3 hardware/electrical/v3/wiring.py check` (and `wiring.py`, `v2/wiring.py`) | the V3 wiring rules, the agreement with the firmware's pin and bus definitions, generated files current, a self-test; V1 and V2 preserved |
| Device | `firmware/devtool.py bench`, `firmware/mcp_check.py`, `firmware/machine_test.py`, console | measurements on the real board (recorded in `docs/PERFORMANCE.md`); `mcp_check.py` runs the V3 pulse-train timing (`--model` without the chip); `machine_test.py` draws the aspect, repeatability and speed tests, asks for the verdicts and appends them to `docs/measurements/machine_tests.tsv` (`--http URL` runs it against a simulator started with `--wifi --port`) |

Memory checks. The test binaries replace `operator new` and, on Linux
(GNU ld, gold or lld), are linked with `--wrap` for `malloc`, `free`,
`realloc` and `calloc` (`tests/support/alloc_track.h`, `CMakeLists.txt`), so
a test can measure and cap everything the project's code allocates, image
pixels and stb_image's buffers included. The charge per block is the device
heap's (size rounded to 8 plus 8 bytes); pointers are twice as large on a
64-bit host, so the figures are an upper estimate. `SOT_MEMLAB=1
build/debug/sot_unit_tests memory_every_style image_decode_memory` prints the
measured peaks.

```bash
ctest --test-dir build/debug --output-on-failure      # the four binaries
build/debug/sot_unit_tests motion_                    # run cases whose name contains "motion_"
build/debug/sot_unit_tests --list
python3 scripts/run_tests.py --tier t2                # through the development-control framework
build/debug/sketch-o-tron-sim motionbus --out tmp/mb  # V3: every look through the MCP23017 backend on the modeled bus
```

Each binary prints one `PASS`/`FAIL` line per case and writes a JUnit file
when `PROJECT_TEST_JUNIT` is set.

### Image regression references

`tests/image_regression/images/*.png` are generated by
`tests/image_regression/make_images.py` (deterministic, committed).
`reference.tsv` holds, per image and profile, the checksum of the converted
image, the checksum of the path, the movement count, path length, joining
length and estimated time; `reference/*.png` are the rendered paths for
visual comparison. After an intended change of an algorithm:

```bash
SOT_UPDATE_REFERENCES=1 build/debug/sot_image_regression
git diff tests/image_regression/reference.tsv          # review what changed
```

The run also writes a comparison table to `tmp/image-regression-table.md`.
