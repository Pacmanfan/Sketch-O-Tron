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
(`firmware/build_check.py`) runs the tests of these tools and of the device
helper's handling of the serial port (`firmware/tests/test_devtool.py`, below)
(`python3 -m unittest discover -s firmware/tests`) before it builds;
`PLATFORMIO_BUILD_DIR=build/<name>-pio` keeps a build out of the shared
`build/pio` tree.

**Flashing overwrites the board's previous firmware.** A backup of the
original contents of the development board is in
`hardware/backup/cyd-original-flash-4MB.bin`; restore it with
`esptool --port /dev/ttyUSB0 write-flash 0 hardware/backup/cyd-original-flash-4MB.bin`.

**Flashing restarts the board, and a restart ends a drawing for good.**
`pio run -t upload` and every `esptool` command, also `read-flash` for a
backup, put the chip into its boot loader through its reset line. Nothing in
this repository can prevent that, and an interrupted drawing is never resumed
(SOT-PROD-004). So ask the board first, and flash only when it says idle:

```bash
~/.platformio/penv/bin/python firmware/devtool.py busy && pio run -t upload --upload-port /dev/ttyUSB0
```

`devtool.py busy` connects without restarting the board (next section),
calls `GET /status` once and prints one line: `idle` or `IN USE (...)` with
the reasons, the job's state, name and progress, the motion state, whether a
conversion is running, how long the answer took, and whether the board was
seen restarting when the port was opened. Its exit code is 0 when the board
is idle, 1 when it is in use and 2 when it did not answer within 20 s, which
is to be treated as in use. In use means: a job is being imported or
converted, is prepared or ready to draw, is being drawn or is paused; the
machine is moving (also a jog or a shape from the Manual screen); or a
conversion is running. A finished, stopped, interrupted or failed job and an
empty workspace are idle.

Board-specific settings (panel type, rotation, colour order, touch mapping)
are build flags described in `docs/CYD_CONFIGURATION.md`.

### The device's firmware: libraries built with a project sdkconfig

`pio run` links the firmware against the ESP-IDF libraries that come
compiled with the Arduino framework (the "shipped" libraries, `stock`).
`firmware/sdk_build.py` builds a firmware whose libraries are compiled with
the project's own settings (pioarduino's `custom_sdkconfig`; ADR-000225,
`docs/audits/memory-pipeline-audit.md` §16.10). **Since 2026-12-08 that is
the device's firmware:** the owner accepted the set of all seven items
(`all`, REQ-CHAT-20261206-007). It is built with `python3
firmware/sdk_build.py build --items accepted` and written with `python3
firmware/sdk_build.py upload` (below). `pio run` and the default environment
are unchanged: they build the shipped libraries and remain the build check
of every change (`sot_firmware`, above), and other sets are still built as
candidates to be measured against the device's.

**Never put `custom_sdkconfig` into the repository's `platformio.ini`.** The
platform would copy the rebuilt libraries into the installed package
`~/.platformio/packages/framework-arduinoespressif32-libs`, delete the
repository's `CMakeLists.txt` (the desktop build) and make every other
environment delete and download both Arduino packages again. The tool
therefore builds a copy of the firmware's sources of one commit
(`build/sdk/project`) with a private copy of the PlatformIO directory
(`build/sdk/.platformio`, about 5 GB, made at the first build), and checks
after each build that the shared packages and the repository's root are as
they were. The first build needs the network (ESP-IDF's components).

```bash
python3 firmware/sdk_build.py items                              # the settings, by key
python3 firmware/sdk_build.py stock --source 097e104             # the ordinary image of that commit, for comparison
python3 firmware/sdk_build.py build --source 097e104             # every item (about 5 minutes: the libraries, then the firmware)
python3 firmware/sdk_build.py build --source 097e104 --items none            # the rebuild alone, the framework's values
python3 firmware/sdk_build.py build --source 097e104 --items fat-sector,bt   # some items
python3 firmware/sdk_build.py report --source 097e104 --variant all          # the comparison again
python3 firmware/sdk_build.py check                              # the repository and the shared packages untouched?
```

`--source` is a commit (default `HEAD`) or `worktree`. The private directory
holds the libraries of one set of items at a time: another set compiles them
again, the same set with another commit compiles the firmware only. The
results are in `build/sdk/out/<commit>/<variant>/` (`stock`, `all`, `none`
or the keys joined by `+`; for the working tree the folder is
`build/sdk/out/worktree/<variant>/`, whatever state the tree is in):

| File | What |
|---|---|
| `firmware.bin` | the application image, for 0x10000 |
| `firmware.elf`, `firmware.map` | for sizes and for decoding a backtrace of this image |
| `sdkconfig`, `sdkconfig.h` | the configuration the libraries were compiled with, and the header the firmware was |
| `report.txt` | each wanted setting against both files; the other options that differ from the framework's; sections, symbols and structure sizes against `stock` |
| `build.log` | the whole build (`--verbose`: with every compiler command) |
| `source.txt` | what the image was built from (the commit, or the working tree and the commit it stood at), and a digest of those sources: every file of `firmware/`, `core/`, `ui/` and `third_party/` and `platformio.ini` |
| `build-failed.log` | the log of the last build that failed in this folder; later builds leave it |

**An image lies in that folder only when the build that made it ended with
exit code 0.** A build that begins removes what an earlier build left there.
One that fails, or whose checks fail, ends with `NO IMAGE:` and leaves no
`firmware.bin` (the ELF and the settings stay when there are any), so that
`upload` asks for a build instead of finding the image of an earlier try or
of other code. The lines of PlatformIO's output that name an error are
printed as they come; when the build fails and none did, that is said and
the last 20 lines are printed. (Before 2026-12-08 a failed build of the
working tree left the previous image in place: on that day one failed after
9 seconds with no error line, and `upload --dry-run` then passed its checks
on an image built the day before from other code, REQ-AUTO-20261208-003.
That failure did not come again in the builds since, and its cause is not
known.)

The exit code is 0 when the image is built, every setting is as wanted and
nothing outside `build/sdk` changed; 1 when the build or one of these checks
failed (also the image's own: too large for the application partition, or
naming other libraries than its variant); 2 when the tool refuses (for
example a `custom_sdkconfig` in the repository's `platformio.ini`, or an
upload to a board in use); 3 when PlatformIO is not installed.
The tool's own tests (`firmware/tests/test_sdk_build.py`) run with the
`sot_firmware` suite; they build nothing.

**Which libraries a board runs, and which it is to run.** The firmware
names the libraries it was compiled for at the end of its `ready:` line:
`libraries stock` (the framework's own), `libraries all`, or the items'
keys joined by `+` (`firmware/src/library_set.h`; the console's `libs`
shows the name with the settings it is made from). The libraries the
device's firmware is to have are one name in
`firmware/device_libraries.txt`: `all` since 2026-12-08, the owner's
decision after the owner's own drawing and phone tests on the board with
that set (REQ-CHAT-20261206-007, ADR-000225 item 5); it was `stock` before.
A set is changed there only by such a decision, through a request, and
`firmware/tests/test_sdk_build.py` holds the name.
`firmware/devtool.py boot` ends with one line that compares the two:

```text
libraries: `all`, as the device's firmware is to have (firmware/device_libraries.txt)
WARNING: this board runs a firmware built with the libraries `stock`; the device's firmware is to have `all` ...
WARNING: this firmware does not name its libraries (it was built before it could): ...
```

`pio run -t upload` always writes the firmware with the shipped libraries:
that warning is how it shows on the board. It does no harm to the settings,
the pictures or the jobs, and `python3 firmware/sdk_build.py upload` puts
the device's firmware back.

**On the board** (the operator's step; it restarts the board, see above).
The boot loader and the partition table of a candidate are the same files
as the ordinary build's, so only the application is written; settings,
pictures and jobs stay:

```bash
python3 firmware/sdk_build.py build --items accepted                           # the device's firmware of HEAD (the accepted set)
python3 firmware/sdk_build.py upload                                           # ... written to the board
python3 firmware/sdk_build.py upload --source 097e104 --variant stock          # another set of one commit, for a measurement
python3 firmware/sdk_build.py upload --source 097e104 --variant all            # the accepted set of that commit
python3 firmware/sdk_build.py upload --source worktree --variant all --dry-run # the checks and the command, no board
```

`upload` writes one file, `firmware.bin`, at 0x10000 and nothing else. It
first checks the image (it fits the application partition of
`firmware/partitions.csv`, and it names the libraries of the variant it is
filed under; the same checks end every `build` and `stock`), then asks the
board (`devtool.py busy`): a board in use is never written to (exit code
2), one that does not answer only with `--no-answer` (a firmware that does
not start). A variant other than the accepted one is written with a note.
It prints what the image was built from. An image of the working tree
(`--source worktree`) is written only while the tree's sources are what it
was built from: after any change to them, and for an image built before
2026-12-08 (its `source.txt` has no digest), `upload` refuses and names the
build command. A commit's image needs no such comparison: its folder has
the commit's name.
Afterwards run `devtool.py boot`: its `ready:` line must end with the
variant's name. By hand the same is `esptool --chip esp32 --port
/dev/ttyUSB0 --baud 460800 write-flash 0x10000 <image>` after `devtool.py
busy`. Do not write `firmware.factory.bin` at 0: it also overwrites the NVS
area (0x9000); the tool refuses to. An image of sources from before
2026-12-07 names no libraries: such a candidate with `timer-stack`
is recognised by `tasks` (esp_timer's unused stack is below 4,096 bytes;
the ordinary firmware shows 7,856 to 8,208). What to run on the board for
each item, and the figures of the ordinary firmware to compare
with, are in §16.10 of the audit. Compare what `malloc` can use (the
console's `heap`, and `free` in the `boot heap:` lines), not `internal free`
or the `free heap` of the start-up lines: those include the region that
holds only 32-bit words, and a candidate has 15.7 to 20.6 KB less code in
RAM, which enlarges that region and nothing else.

### Serial console and device helper

The firmware has a console on the USB serial port for bring-up and
measurement. It uses the same validated API as the browser.

```text
status | diag | heap | heap fails | heapmap [<hex address> <bytes>] | tasks | libs | lvmem | where
heap regions | heap watch on|off                     the heap region by region / each period of a conversion so
web | wifi on|off                                    the page's server and its port / the access point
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
conversion's lowest free heap per period; `tasks` prints every task's stack
high-water mark (bytes never used), lowest first, and the conversion task's
lowest over its runs. After each conversion the console prints
`sot-process: stack never used N of 12288 bytes` and
`conversion heap (lowest free / largest block at the end): before A/B start
A/B arena A/B read A/B frame A/B ... store A/B`.

What `min` is (REQ-CHAT-20261206-013): the lowest of the readings of named
periods since start, and a reading is ESP-IDF's figure for its period,
which adds up every heap region's own lowest point in it, whenever each
region had its own. It is never above the least that was free at one
moment, and below it whenever two regions were low at different moments of
one period; it is that least only in a period in which one region was
used. So the periods are short, and every moment has one: `before` (from
the end of the last conversion, or of start-up, to the next conversion's
task), the task's `start`, `arena` (the scratch arena is taken: for a
moment the heap's largest block is in use whole) and `read` (the picture),
the pipeline's stages, and `store` (the path's end, the images stored, the
arena given back); a conversion made once more is listed as one of its own
(`before`, `again`, ...). `heap` says where the lowest reading was made
(`min read in plan of conversion 2`, `before conversion 2`, `since
conversion 2 ended`, `during start-up`). `heap regions` lists every region
with what is free in it now and its lowest point in the running period,
between `heap regions: ...` and `heap regions end`. `heap watch on` makes
every period print itself region by region as it ends (`heap period arena:
read 34012, lowest <one per region> | free <one per region>`; `heap watch
off` ends it): when all regions but one show what they had free at the
period's start, the reading is what was free at one moment. The watch
keeps nothing in memory; while it is on, each mark of a conversion costs
its task one serial line. It answers `off (the regions do not add up ...)`
and stays off if the regions cannot be read on this build.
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

`heap` ends with the failed allocations by size, and `heap fails` lists the
last twelve one by one (REQ-CHAT-20261206-014): `#314 at 912345 ms: 25600
bytes in loopTask, free 83748, largest 30708, from 0x4008fc49 ...` (the
return addresses above the allocator, for `addr2line`; "largest -" where the
heap was not walked for that one: at most five times a second). The same is
in `GET /api/v1/diagnostics` (`runtime.failed_allocations_by_size`,
`failed_allocation_log`), and each burst of failures writes one line in the
device's log, tag `memory`: how many in how long, the largest of the kept
ones with its task and callers, the Wi-Fi's state, the stations joined and
the page's sockets. Read them before the board is restarted: they are in
memory only.

`heap` then has one more line, always: `main loop steps cut short for want
of memory: 0; web server's task 0` (REQ-CHAT-20261206-014, ADR-000229). A
step of the main loop (`screen`, `tick`, `ui`, `status`, `console`) or a
request handler that could not get memory for what it was doing is cut
short and counted here instead of ending the firmware; the steps that
were are named with their counts, and the serial port says `memory: N
step(s) cut short since the last line` at most once a second. Anything
but zero means the heap was used up: read `heap fails` for who asked.

`tasks` ends with the tasks that have thread-local values, where their list
begins and every entry with its key:

```text
task loopTask         thread-local values: list at 0x..., first entry at 0x...
  entry at 0x...: key 1, value at 0x... (the task's exception record)
1 task(s) with thread-local values
```

The C++ library keeps a task's exception record there (8 bytes and a
12-byte entry), made at the task's first exception and kept as long as the
task. The main loop's is made in `setup()` (`espMakeExceptionRecord()`):
right after a start `tasks` must show `loopTask` with that one entry and no
other task, and a start that could not make it says `WARNING: the main
loop's exception record was not made at the start`. Other entries are the
libraries' own (the radio's event task has one while the access point is
on). A lone used block `{<key>, <address>, 0}` in a `heapmap` is such an
entry (its data begins 8 bytes after the block's address in the map): the
`entry at` line with that address names the task. Until 2026-12-07 the
main loop's record was not made at the start, although a line in `setup()`
stood for it (`(void)std::uncaught_exceptions();`: the library declares
the function free of side effects and the compiler left the call out); it
was made at the main loop's first refused allocation, and on the board
with the shipped libraries it then lay where the Picture screen's buffer
belongs (REQ-CHAT-20261206-014). A call made only for what it leaves
behind must use its result; `xtensa-esp32-elf-objdump -d -C firmware.elf`
shows whether `setup()` has it.

Whose `rand()` the image has is read from the build, not from the board:
`xtensa-esp32-elf-nm firmware.elf | grep ' rand$'` and `addr2line` on that
address must name `firmware/src/task_state.cpp` (the firmware's own, with
no state per task; the C library's makes 24 bytes for every task that
calls it, which is what lay in the middle of the heap after a browser's
session). `python3 -m unittest discover -s firmware/tests` compiles the
file on the host (`test_task_state.py`).

`web` reports the browser page's server (SOT-NET-006, ADR-000228). The
access point being on does not mean that the page answers: the server is
started with it, and the firmware asks on every pass of the main loop
whether port 80 is listening.

```text
web: page wanted 1, listening 1 (asked now: 1) | starts 3, tries 3, failed 0, starts after dropping closed connections 1 (dropped 1), listener lost 0
web: no failed try since start
web: port 80 in the IP stack: listen 1, open 1, time-wait 0 (oldest 0 s), bound 0 | all ports: open 1, time-wait 0
web: status sockets 1 connected of 1, a request waiting for the main loop: no
```

`wanted` is the access point's state as the main loop last saw it,
`listening` what the screens and `network.page` show, `asked now` the web
server library's own answer at this moment. `starts` counts the times the
port opened, `tries` every attempt, `failed` the attempts that left it
closed; `starts after dropping closed connections` are the starts that lwIP
refused until the TIME-WAIT connections of port 80 were removed (a
connection that the server closed first, a status socket's, is kept there
for two minutes and outlives the access point). The third line is lwIP's
own lists at this moment: with `listen 0` nothing answers on the port,
whatever the first line says. The log has a line of the subsystem `web` for
every start: `page server listening`, or
`page server: start refused (port 80: listen 0, open 0, time-wait 1 (61 s), bound 0; heap F/B); 1 closed connection(s) dropped, listening`,
or `page server NOT listening, try N (...); next try in S s` followed, once
it is back, by `page server listening after N failed tries, S s`; and one
for every end of an access point session with what it leaves on the port,
`page server closed (port 80: listen 0, open 0, time-wait 1 (2 s), bound 0; heap F/B)`
(`heap`: free bytes and the largest block malloc can use). A `time-wait`
count above 0 there is what refuses the next start for two minutes.
`wifi on` answers `access point on, the page is NOT answering (see `web`)`
when the page is not listening as the command returns.

To see on the board that a start is refused and cleared (the failure of
REQ-CHAT-20261206-011): with the access point on, open the page in a
browser (or hold the status socket, `ws://192.168.4.1/ws`), close it,
`wifi off`, and `wifi on` again within two minutes. The log then has the
`start refused ... time-wait 1 ... dropped, listening` line, `web` shows
`starts after dropping closed connections 1`, and `GET /` answers. Without
the line the start was not refused in that round (a client that closes its
side first leaves nothing in TIME-WAIT). Just before the firmware's line
the web server library prints its own on the serial port,
`[E][AsyncTCP.cpp:1499] begin(): bind error: -8`. This was seen on the
board on 2026-12-06 with a `GET /` whose socket the PC held open until the
board had closed its side, in place of the browser (`evidence/VER-000150/`,
with the script and the logs of a firmware without the change and of
feb4f0f; `docs/KNOWN_LIMITATIONS.md` says what was not run).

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
A stored picture's requests outside a conversion (REQ-CHAT-20261206-014) are
operations too: `whole` (the picture read into one block of its size, as up
to firmware f39efa7), `show` / `hide` (the touchscreen's large picture, read
to fit and held), `copy` (the gallery's copy, file to file), `page:image`
(`GET /artworks/<id>/image`) and `card:<bytes>` (the card's mount is one
block of that size from there on: 18656 the shipped libraries, 2780 the
rebuilt ones); each run reports the allocations the heap refused during it.
`SOT_MEMLAB_PHONE="card:18656,carve:30788/11860/8284,show,look:lines"` runs
such a sequence on a picture that has lines of its own (an SVG artwork),
with `SOT_MEMLAB_WIFI=1` the access point on:
`build/debug/sot_unit_tests memory_lab_runs_a_given_sequence_with`. The
model's memory card stays mounted while one of its files is open, as the
device's does: an SVG conversion holds the mount while the SVG is read and
gives it back before the route is planned (REQ-CHAT-20261206-014).
`carve:<a>/<b>/...` leaves the heap in free pieces of those sizes, the
largest first. The allocator rounds a request up to its size class before
it looks for a block, so a piece must be somewhat larger than what is to
fit in it: 21000 for the shipped libraries' 18,656-byte mount, 13000 for
the conversion task's 12,288-byte stack.
`SOT_MEMLAB_PHONE="card:18656,apon,carve:21000/13900/13000/2048/1300,look:lines"`
is the board's heap with a phone's page open, as far as two figures of its
log give it (19,720 bytes free, no block over 13,812, once the stack and
the mount are taken).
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

What the model is asked for is the board's, never the host's
(REQ-CHAT-20261206-012). Its two stores are host directories, and the host
file system code makes a string of its root and the path for every
operation, as the board's file system layer does of its mount point and the
path. So a model run works in its scratch directory
(`tmp/tests/<name>-<process id>` of the source tree) and the stores' roots
are the relative names `_littlefs` and `_sd`, as long as the board's
`/littlefs` and `/sd`: the strings have the board's size, and the tree's
path and the process id are in none of them. The tables the application
makes once on first use (line tiers, built-in pictures, looks, built-in
profiles) are made before a model starts. A model that ends with a block of
its run still held fails the case ("block(s) ... made on the model's heap
are still held at its end", the blocks listed as `LAB held`): something was
made for the life of the process and belongs in `makeProcessTables()` of
`tests/unit/test_memory.cpp`. With `SOT_MEMLAB=1` each run prints its
`history`, a digest of every request the model got and the place it gave
(size, address, release, in order): the same sequence prints the same
history in every tree, build kind and order of cases, and
`memory_the_model_is_the_same_wherever_the_tree_is_and_whatever_ran_before`
fails when a first run, a second run and a run from a scratch directory 60
characters longer do not agree. A model case that fails in a copy of the
tree therefore fails in the repository's directory too, and the reverse.

The same rule holds for a case that counts the host's heap around a store
without the model (`HeapBudget`; REQ-CHAT-20261206-017): it enters its
scratch directory with `BoardDir` and gives its store the root
`kBoardInternal` or `kBoardCard` (`tests/support/fixtures.h`), never
`scratchDir()` itself. With the directory as the root its path was in the
count: `line_drawing_memory_stays_within_the_tier_and_never_holds_a_grey_image`
refused a picture at Tier 5 as out of memory once that path had 242
characters (a source tree at 207, with a seven-digit process id), which
reads like a memory regression of the product and is none. Such a case also ends each counted
piece of work with nothing it made still held (a block that stayed would be
something made on first use, which only the first run of a process would
count), and a second case
(`line_drawing_memory_is_the_same_wherever_the_tree_is_and_whatever_ran_before`,
`storage_a_stored_picture_read_is_the_same_wherever_the_tree_is_and_whatever_ran_before`)
does the work in two scratch directories whose names differ by 180
characters and fails unless both ask the heap for the same blocks in the
same order (`heapRequestsOf()` of `tests/support/alloc_track.h`). One case
still has the directory as its store's root,
`line_route_memory_stays_within_the_tier`: nothing it prints moves below a
directory path of 800 characters and it passes at 1,000 (it fails at
1,500); `docs/PERFORMANCE.md` has the figures.

`firmware/devtool.py` (run with PlatformIO's Python, which has pyserial)
wraps it:

| Command | What it does | The board |
|---|---|---|
| `busy` | says whether the board is in use; exit code 0 idle, 1 in use, 2 no answer ("Firmware", above) | keeps running |
| `cmd "<console command>"` | sends one console command and prints its reply | keeps running |
| `api <METHOD> <path> [json]` | one API call, as the browser makes it | keeps running |
| `boot [seconds]` | prints the start-up log (8 s unless said) | **restarts** |
| `bench` | converts every sample with every built-in profile on the device and prints time and heap | **restarts** first, so that the lowest free heap is the run's own |
| `dense [wifi\|nowifi] [artwork]` | every algorithm and style at its densest settings | **restarts**, and once more when it has to switch the access point |

Connecting does not restart the board (SOT-DIAG-002). The ESP32's automatic
reset circuit sits between the USB-serial bridge's DTR and RTS lines and the
chip's EN (reset) and IO0 (boot mode) pins:

| DTR | RTS | The chip |
|---|---|---|
| asserted | asserted | runs (a port that is open) |
| released | released | runs (a port that is closed) |
| released | asserted | **held in reset** |
| asserted | released | IO0 low: the boot loader, if it is reset now |

Linux asserts both lines when the port is opened and, with HUPCL set (the
default, and set on `/dev/ttyUSB0`), releases both when it is closed. Each
time the CH340's driver changes both in one request (`ch341_dtr_rts()`), so
neither an open nor a close passes through the reset state. pyserial then
applies its own `dtr` and `rts` settings, DTR first, each in a request of its
own. Until 2026-12-06 the tool set both to false before `open()`, meaning to
keep its hands off the lines: pyserial released DTR while RTS was still
asserted, and the board restarted on every open, also for `cmd` and `api`
(REQ-CHAT-20261206-003; it ended a drawing). Now the port is opened with both
asserted (`open_port()`), which changes nothing, and the lines are driven in
one place only, `Device.reset()`: DTR is released for 0.15 s while RTS stays
asserted, so IO0 stays high and the firmware starts, not the boot loader.

Measured on the board with this tool on 2026-12-06 (firmware b8bb25d, by
the coordinating session, which had found the defect; VER-000127):

* Connecting. `devtool.py busy` on the idle board, 4 of 4 runs: exit code 0,
  `first call 0.15 s`, `no restart seen on open`. `Device()` sessions in
  between left what the board holds in RAM only as it was: the screen, the
  workspace and the state of the access point. Before the fix (firmware
  88cbcf7) the first call after every open took 6.7 s and a `ready:` line
  followed.
* Restarting. `devtool.py boot 45`: one restart, and the log ends with
  `storage: LittleFS mounted` and `ready:`, so the pulse on DTR starts the
  firmware on this board, not the boot loader. `Device(reset=True)` restarted
  it the same way.
* Refusing. With a job prepared (the path an API conversion leaves), `busy`
  printed `IN USE (job prepared)` and exited with 1, and `boot` printed
  `NOT RESTARTED: the board is in use (job prepared).`; `boot --force`
  restarted it.

Earlier the same day, before the tool was changed, pyserial's plain
`serial.Serial(port, 115200)`, which leaves the lines as `open_port()` does,
had been tried on firmware 88cbcf7: 8 of 8 opens left the board running, with
the first `GET /status` answered in 0.10 s, and a close did not restart it.

`boot`, `bench` and `dense`, and the scripts `firmware/kiosk_check.py` and
`firmware/mcp_check.py`, restart the board on purpose: their figures are
taken from a fresh start. They ask the board first, as `busy` does, and do
nothing (exit code 3, "NOT RESTARTED") while it is in use or does not
answer; `--force` restarts it all the same. `firmware/machine_test.py`
connects without a restart, so an origin that is set stays set. In a script,
`Device()` connects, `Device(reset=True)` and `Device.reset()` restart
without asking, and `fresh()` asks first and raises `BoardInUse`.
`Device.restarted` is true when the boot ROM's first line (`rst:0x...`) was
read just after the open: `busy` then prints THE BOARD RESTARTED WHEN THE
PORT WAS OPENED, and `cmd` and `api` print a warning.

Other programs drive the lines their own way. `esptool` and `pio run -t
upload` always restart the board. `pio device monitor` opens the port as
pyserial does by default, with both lines asserted, unless `--dtr`, `--rts`,
`monitor_dtr` or `monitor_rts` say otherwise (`platformio.ini` sets none);
that is read from PlatformIO's code, not measured on the board.

`firmware/tests/test_devtool.py` (no board, no serial port) drives the tool
against a serial object that changes the two lines in pyserial's and Linux's
order and a board that restarts whenever they pass through the reset state.
It checks that an open and a close leave the board running, that the old
settings restarted it, that a reset is one pulse on DTR which never selects
the boot loader, what counts as in use, `busy`'s exit codes, and that the
restarting commands ask first and refuse.

## Tests

| Suite | Binary / command | What it covers |
|---|---|---|
| Unit | `build/debug/sot_unit_tests` | JSON, CRC, RNG, logger, image algorithms, drawing styles and planner, position, motion engine, job format and state machine, storage, configuration; V3: the MCP23017 output and the step executor against the register model (`mcp_`, `executor_`) |
| Integration | `build/debug/sot_integration_tests` | the application end to end on in-memory storage (workflow, safety, restart, limits, control authority) and the browser API; V3: the motion engine and a whole drawing through the MCP23017 backend (`mcp_motion_`, `app_draws_a_job_through_the_mcp23017_backend`) |
| Simulator | `build/debug/sot_simulator_tests` | the LVGL interface driven by simulated touches, the virtual screen, HTTP and WebSocket over real sockets, command-line tools |
| Image regression | `build/debug/sot_image_regression` | nine images × ten profiles against stored references |
| Gallery line art | `python3 examples/gallery/make_line_art.py --check` | the gallery's own line art as committed (SOT-GAL-008): each drawing one line from the corner, inside the area and filling it, at most 400 points a shape, 10 to 25 minutes in its measures, the one-line classics never back over themselves, the catalog in step with the drawing code. Needs Python alone. What the device makes of the same drawings is the unit test `join_rule_the_gallerys_own_line_art_*` |
| Browser | `node tests/web/e2e.mjs build/debug/sketch-o-tron-sim [screenshot-dir]` (in `run_tests.py`: the simulator of the run's `--build-dir`, given as `$SOT_SIM`) | the real web UI in headless Chrome against a headless simulator; among the rest, that the page never has two requests to the device under way at once (REQ-CHAT-20261206-014) |
| A phone's session | `node tests/web/phone_session.mjs [--pictures A,B] [--no-path] [--rounds N] [--log FILE] [http://192.168.4.1]` | headless Chrome as a phone on the page of the device (join its access point first) or of a simulator: dashboard, the artwork list with every thumbnail, Convert and Generate drawing path on each picture; reports the requests per path, the most requests to the device and the most picture requests under way at once (1 each: the page asks for one thing at a time), HTTP errors with their message, the page's notices and the device's failed allocations. Never opens Drawing or Manual. Not part of a tier: it needs the board, whose console (`heap`, `heap fails`, `heapmap`) is read beside it (REQ-CHAT-20261206-014) |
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

### The device's LVGL pool on the host

The touchscreen's widgets live in LVGL's own pool: 28 KB on the device, 512
KB in the ordinary desktop build, where a widget is also about 1.7 times as
large (64-bit pointers). The `sim_pool_` cases of the simulator tests
(SOT-UI-017) therefore check in the ordinary build only what does not depend
on the size: that no screen grows with the stores, that every entry of a
paged list or menu can be reached, that a pool made short gives the notice,
and that every widget is made through the check. The bytes are checked in a second, 32-bit build with the device's
pool (`SOT_LVGL_DEVICE_POOL` in `ui/cyd/lv_conf.h`), headless, built by hand:

```bash
cmake -S . -B build/pool32 -G Ninja -DSOT_DEVICE_POOL=ON
cmake --build build/pool32 --target sot_simulator_tests
build/pool32/sot_simulator_tests sim_pool_     # every screen with full stores: the table of docs/PERFORMANCE.md
```

Its figures are the board's `lvmem` figures within 72 bytes on the screens
compared (`docs/PERFORMANCE.md`). It needs the compiler's 32-bit libraries
(Debian/Ubuntu: `g++-multilib`). Where they cannot be installed, the three
packages `libc6-dev-i386`, `lib32gcc-13-dev` and `lib32stdc++-13-dev` can be
unpacked into a folder (`apt-get download`, `dpkg-deb -x`) and given to the
compiler; with `S` that folder:

```bash
INC="-m32 -isystem $S/usr/include/x86_64-linux-gnu/c++/13/32 -isystem $S/usr/include/x86_64-linux-gnu -isystem /usr/include/x86_64-linux-gnu"
LNK="-m32 -static -B$S/usr/lib32 -B$S/usr/lib/gcc/x86_64-linux-gnu/13/32 -L$S/usr/lib32 -L$S/usr/lib/gcc/x86_64-linux-gnu/13/32"
cmake -S . -B build/pool32 -G Ninja -DSOT_DEVICE_POOL=ON -DCMAKE_C_FLAGS="$INC" -DCMAKE_CXX_FLAGS="$INC" -DCMAKE_EXE_LINKER_FLAGS="$LNK"
```

This build is not a suite of `scripts/run_tests.py`, and it is not one to
run the other tests in: six simulator cases use the Manual and settings
screens together with the simulator's workbench, which takes about 9 KB of
the same pool and which the device does not have, and get the short-pool
notice there. Run `sim_pool_` in it after any change that adds widgets to a
screen, a row to a list or a choice to a menu.

### The conversion task's stack on the host

On the device a conversion runs on the task `sot-process` with a stack of
12,288 bytes; a deeper chain of calls restarts the board. Two unit tests
measure the stack on the host, on a thread whose stack was filled with a
pattern beforehand (`tests/support/stack_probe.h`):

* `stack_budget_a_conversion_task_stays_within_its_stack_budget_in_every_look`
  (`tests/unit/test_stack_budget.cpp`, SOT-STO-003, ADR-000227) runs what
  the task runs: `Application`'s processing entry on the device's limits,
  with the scratch arena, the strokes in scratch storage and the path
  written to its scratch file from the first point. Pagoda, Cat, Celtic
  Knot and F-1 Jet in the three looks, as an upload and as the gallery
  gives them, and Pagoda once more with the heap the board reports while
  the access point is on. It fails above one budget for every look: 11,392 bytes in a
  Debug build, 9,752 in a Release build (GCC 13.3, x86-64; another compiler
  needs the figures measured again, see the test's head).
  `SOT_STACK_REPORT=1 build/debug/sot_unit_tests stack_budget` runs every
  picture of the gallery (288 conversions, about 35 s in a Debug build) and
  prints each figure.
* `join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`
  runs the pipeline alone at 24, 13 and 6 KB of work memory and checks that
  the stack does not grow when the route splits more.

Neither is the device's figure. The host's frames are not the device's, and
the host has no file system under the path's writes, which on the device is
the deepest part of a conversion (2.0 to 2.4 KB by the board's figures) and
the part that varies. After a change under `core/` or in the firmware's file
system, read the board's line `sot-process: stack never used N of 12288
bytes` after a Crosshatch conversion: 2,048 or more is the floor. The
figures and how the device's frames were added up are in
`docs/PERFORMANCE.md` ("The conversion task's stack").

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
