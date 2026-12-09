# ADR-000225: The firmware with a project sdkconfig is a candidate, built apart from the repository and from the shared PlatformIO directory; an item is adopted only on the board's figures

**Status:** ACCEPTED (the way the candidate is built and judged). **ADOPTED 2026-12-08: the set of all seven items (`all`) is the device's firmware, by the owner's decision ("Adoption", below); `firmware/device_libraries.txt` names it.** Until that day no item was adopted. Item 5, how an accepted configuration becomes the device's build, is DECIDED by the owner on 2026-12-06: option A (the device's firmware through `firmware/sdk_build.py`) with its three additions, which are built; the candidate was to become the device's firmware only after one drawing on it with the owner present, and until then `firmware/device_libraries.txt` said `stock`
**Date:** 2026-12-06
**Type:** architecture (firmware build, framework configuration)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-STO-003 (not changed: the default firmware is built as before)
**Request:** REQ-CHAT-20261206-007 (the owner's decision of 2026-12-06 on `docs/audits/memory-pipeline-audit.md` §16.8: "Do it now")

## Context

* **The proposal.** The Arduino framework comes with its ESP-IDF libraries
  already compiled, with settings made for every board and every use: FAT
  for 4,096-byte sectors with a sector buffer in every open file, Bluetooth,
  PSRAM, 16 sockets, large task stacks. §16.8 of the memory audit proposed
  to compile them with the project's own settings (pioarduino's
  `custom_sdkconfig`): FAT with 512-byte sectors and no per-file cache,
  Bluetooth off, smaller lwIP windows, fewer sockets, the esp_timer and
  event task stacks sized to their measured use. The owner chose to do it
  now, each item to be measured on the board by the coordinator before it is
  kept.
* **How `custom_sdkconfig` works in the installed platform** (pioarduino
  platform-espressif32 55.03.313, Arduino core 3.3.13, ESP-IDF 5.5.6; read
  from `~/.platformio/platforms/espressif32/builder/frameworks/arduino.py`
  and `espidf.py`, then observed in the builds of this request):
  1. An environment that has `custom_sdkconfig` gets the framework `espidf`
     added (`platform.py`), and `arduino.py` runs `espidf.py` before the
     Arduino build ("hybrid compile").
  2. `espidf.py` writes `<project>/sdkconfig.defaults`: the framework's own
     `sdkconfig` as the template, then settings it derives from the board
     definition (flash mode, flash frequency, CPU frequency, flash size, no
     PSRAM), then the lines of `custom_sdkconfig`. The first line is a hash
     of the option's text.
  3. It builds a dummy ESP-IDF project: `<project>/.dummy/` (a copy of the
     platform's `builder/build_lib`), `<project>/CMakeLists.txt` (written
     only when there is none), ESP-IDF's managed components downloaded into
     `<project>/managed_components/` (network), objects in the
     environment's build directory.
  4. Afterwards it copies the rebuilt archives **into the installed package**
     `<core>/packages/framework-arduinoespressif32-libs`: `esp32/lib/*.a`,
     `esp32/ld/memory.ld` and `sections.ld`,
     `esp32/dio_qspi/include/sdkconfig.h`, and the generated configuration
     as a marker file `sdkconfig` in the package's root. It empties the
     build directory and **deletes `<project>/dependencies.lock` and
     `<project>/CMakeLists.txt`**. Then it runs `pio run -e <env>` again as
     a child process for the Arduino build against the rebuilt libraries.
  5. From then on, any environment *without* `custom_sdkconfig` finds the
     marker, deletes both Arduino packages and downloads them again; an
     environment with other settings does the same and then compiles.
* **What that would do here.** The repository's root is the PlatformIO
  project, and its `CMakeLists.txt` is the desktop build (simulator and
  tests): the rebuild would use it as an ESP-IDF project file and delete
  it. `~/.platformio` is shared by every agent working in this tree and by
  other projects: the rebuild would replace the libraries under builds that
  are running, and the next `pio run -e cyd-i2c100` would delete and
  download 2.5 GB. The rebuild's files (`sdkconfig.defaults`,
  `sdkconfig.<env>`, `.dummy/`, `managed_components/`) would lie in the
  repository's root.
* **The memory figures it is judged by** are the board's (§16.9 of the
  audit), not the build's: only the coordinator has the board.

## Decision

1. **The candidate is built in isolation, by a tool that refuses anything
   else.** `firmware/sdk_build.py` builds
   * from a **shadow project**, `build/sdk/project`: `platformio.ini`,
     `firmware/`, `core/`, `ui/` and `third_party/` of one commit (`git
     archive`; `--source worktree` copies the working tree instead). It has
     no desktop `CMakeLists.txt`, and everything the rebuild leaves stays in
     it;
   * with a **private copy of the PlatformIO core directory**,
     `build/sdk/.platformio` (`PLATFORMIO_CORE_DIR`; about 5 GB, made once):
     packages, platform, both virtual environments, with the paths in them
     rewritten to the copy. The rebuilt libraries land in the copy's
     `packages/framework-arduinoespressif32-libs`. ESP-IDF's component cache
     is kept in `build/sdk/cache` (`IDF_COMPONENT_CACHE_PATH`).

   `build/` is ignored by git. The tool checks before it runs that the
   private directory and the shadow project are apart from the shared
   directory and from the repository, and after every build that the shared
   Arduino packages are unchanged, that the repository's `CMakeLists.txt`
   is there and that none of the rebuild's files is in the repository's
   root (`sdk_build.py check` does the same alone).
2. **The environment is not in the repository's `platformio.ini`.**
   `cyd-i2c100-sdk` (`extends = env:cyd-i2c100` plus `custom_sdkconfig`) is
   written by the tool into the shadow project's `platformio.ini` only. An
   environment with `custom_sdkconfig` in the repository's own file would
   make a plain `pio run -e <it>` do everything listed above; a test fails
   when the file contains one (`firmware/tests/test_sdk_build.py`).
3. **The items, each selectable by itself** (`sdk_build.py items`;
   `build --items all | none | <keys>`):

   | Key | Setting | The framework's |
   |---|---|---|
   | `fat-sector` | `CONFIG_WL_SECTOR_SIZE_512=y` (FatFs for 512-byte sectors only) | 4,096 |
   | `fat-cache` | `CONFIG_FATFS_PER_FILE_CACHE` off (open files share the volume's sector buffer) | on |
   | `bt` | `CONFIG_BT_ENABLED` off | on (Bluedroid and the controller) |
   | `lwip-windows` | `CONFIG_LWIP_TCP_SND_BUF_DEFAULT=2920`, `CONFIG_LWIP_TCP_WND_DEFAULT=2920` | 5,744 and 5,760 |
   | `sockets` | `CONFIG_LWIP_MAX_SOCKETS=4` | 16 |
   | `timer-stack` | `CONFIG_ESP_TIMER_TASK_STACK_SIZE=3584` (ESP-IDF's own default; the task gets 512 more) | 8,192 |
   | `event-stack` | `CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE=1024` (the task gets 2,560 more: 512, and 2,048 for lwIP's core locking) | 2,048 |

   `--items none` runs the rebuild with the framework's own values: what the
   rebuild changes by itself (below) is then seen apart from the items.
4. **An item is adopted only on the board's figures.** The coordinator
   flashes a candidate image, runs the checks of
   `docs/BUILD_AND_TEST.md` ("The device's firmware: libraries built with a
   project sdkconfig"; "Candidate build with a project sdkconfig" until
   2026-12-08)
   and compares with the stock image of the same commit. An item is kept
   when its gain shows and nothing is lost: the access point, a phone's
   upload, the card and a drawing. Until that is recorded here, **the
   firmware of the device is the default environment's, built with the
   shipped libraries, exactly as before**; `platformio.ini`, the default
   build and the test suite's firmware build are unchanged.
5. **How an adopted configuration becomes the device's build: through
   `firmware/sdk_build.py`, with three additions** (the owner, 2026-12-06,
   on the proposal below: "4 - library rebuild - go with your
   suggestions"; option A). It cannot be a `custom_sdkconfig` in the
   repository's `platformio.ini` (item 2), and nothing in the repository's
   own build moves. The additions close the option's one trap, that `pio
   run -t upload` writes the firmware with the shipped libraries without a
   word, and they are built (2026-12-07):
   * **The firmware names its libraries.** `firmware/src/library_set.h`
     makes the name from the `sdkconfig.h` the image was compiled with:
     `stock`, `all`, or the items' keys joined by `+` (`+other` for
     settings that are neither the framework's nor an item's). It is the
     end of the `ready:` line (`..., libraries all`), the console's `libs`
     shows it with the settings, and the image carries one constant
     (`sot-libraries: fat-sector bt;`) for the tool to find.
   * **One file says which libraries the device is to have:**
     `firmware/device_libraries.txt`, one name. `firmware/devtool.py boot`
     ends with a line that compares the board's `ready:` with it and is a
     WARNING when they differ, when the firmware names none or when there
     is no `ready:` line. `sdk_build.py build --items accepted` builds that
     set.
   * **`sdk_build.py upload`** writes a built image to the board: one
     file, `firmware.bin`, at 0x10000, after `devtool.py busy` has said the
     board is idle. It never writes the boot loader, the partition table,
     the settings or the internal store, and refuses a command that would
     (`only_the_application`). A board in use is never written to; one
     that does not answer only with `--no-answer`.
   * **Every image the tool builds or uploads is checked**
     (`check_image`): it is an application image, it fits the application
     partition of the table it was built with, that partition is the
     board's (`firmware/partitions.csv`, at 0x10000), and it names the
     libraries of the variant it is filed under.
   **Not done by this decision:** no item is adopted. Which items are kept
   is decided after one drawing on the candidate with the owner present,
   with the motion queue's figures read afterwards (the coordinator's
   suggestion: all seven if the drawing is clean, the set without
   `fat-cache` if it stutters). Until that is recorded, item 4's last
   sentence holds: `firmware/device_libraries.txt` says `stock`, and the
   tool's tests hold it there
   (`test_the_devices_libraries_are_the_shipped_ones_until_the_owner_accepts_a_set`).
   Adopting a set is then one line in that file, with its request, the
   board's figures, SOT-STO-003 and `AGENTS.md` ("Deployment": a process
   document, changed only by the owner's request).

## Item 5: how an accepted configuration becomes the device's build (the proposal of 2026-12-06; the owner chose A with its three additions the same day, see item 5 above)

**Where things stand.** The image with all seven items (`sdk_build.py build
--source 1f7d8ff --items all`) ran one round on the board beside the
ordinary firmware of the same commit, without a failure: about 10.6 KB more
free heap from the start on, 16.6 KB more whenever the card is mounted, a
largest free block 10 KB larger with the access point on and 34 to 44 KB
larger after an upload, both reduced stacks with room (audit §16.10,
VER-000136). Not
measured: a drawing (the job file is read from the card while the motors
run, without a buffer per file), a real phone, anything longer than ten
minutes, and the items one by one. The board runs the ordinary firmware.

**Two decisions, in this order.**

1. *Which items*, after a drawing on the candidate with the owner at the
   machine: all seven; all but `fat-cache` if the drawing stutters and that
   item is the cause (the image is built:
   `build/sdk/out/1f7d8ff/fat-sector+bt+lwip-windows+sockets+timer-stack+event-stack/`,
   an open file then keeps a 512-byte buffer and the card's mount costs
   about 1.5 KB more for three files, computed from the structure sizes);
   or none. No item can be had without
   compiling the libraries: stack sizes, FatFs' layout and Bluetooth are
   compiled into them, not set at run time.
2. *How the device's firmware is then built.* Four options.

| | A. Through `firmware/sdk_build.py` | B. The PlatformIO project leaves the repository's root | C. A prebuilt library package | D. Not adopted |
|---|---|---|---|---|
| The device's image | `sdk_build.py build --items <accepted>`: the generated copy of the sources with the private PlatformIO directory, as measured | `pio run` in a project directory of its own (for example `firmware/`), with `custom_sdkconfig` in its `platformio.ini` and a private `core_dir` | `pio run` as today; the default environment links a package of rebuilt libraries named in `platform_packages` | `pio run` as today, the shipped libraries |
| Changes in the repository | none in the build. The accepted keys in one file the tool reads; an `upload` command in the tool; documents (`docs/BUILD_AND_TEST.md`, `AGENTS.md` "Deployment", SOT-STO-003) | `platformio.ini`, `firmware/embed_web.py` and every path they hold move; `devsys.json`'s build adapter, the `sot_firmware` suite, `firmware/devtool.py`, every documented command and every agent's private build directory follow; the rebuild's files need ignoring in the new directory | two `build_unflags`, `-D _MAX_SS=512` and one `platform_packages` line in `platformio.ini`; a place outside git for a 187 MB package and a way to make it again | none |
| `pio run -t upload` | flashes the **ordinary** libraries, silently: the one trap of this option | flashes the device's image | flashes the device's image | as today |
| What the test suite compiles | the ordinary build (a compile check of the sources); the device's image is built by the tool, 2 to 5 minutes, on request | the device's image | the device's image | the device's image |
| Cost on each machine | 5.0 GB private directory (6.6 GB with its build directories), network at the first build; made again after a platform update | the same private directory for every clone and worktree, or one shared by all of them (then two item sets compile the libraries under each other) | a download of the package | none |
| Known from this work | built and measured: it is the image of the board round. Two builds of one commit differ in 81 bytes | the arrangement is what the tool generates, so the mechanism works; the move itself is not tried | tried at the link only (below); not installed as a package, not on the board | the tool and the figures stay as a record |
| Undone by | flashing the ordinary image | moving back | removing three lines | — |

**The trial behind C** (2026-12-06, entirely in `build/sdk`; the plain
environment `cyd-i2c100` of 1f7d8ff against the private directory's rebuilt
package with its marker file put aside, so that the platform does not
reinstall the shipped libraries): it does not link as it is (72 undefined
references to `__wrap_log_printf` and `__atomic_*`: the platform takes
`-Wl,--wrap=log_printf` and `-mdisable-hardware-atomics` away only in an
environment that rebuilds). With these two in `build_unflags` and
`-D _MAX_SS=512` it links, and the image has the same RAM sections as the
tool's image of the same libraries (data 24,319, zeroed data 55,328, code
in RAM 73,763 B) and 1,968 B more flash: it lacks the ROM linker script the
platform adds for a rebuild, so that for example `div` and `bzero` come
from the library instead of the ROM (naming the script in the build flags
failed: "appears multiple times"). Not tried: such a package installed
through `platform_packages`, where it would be kept, what a platform update
does with it, and the board. The settings would no longer be in the
repository's build but in a binary beside it.

**Proposed** (for the owner; A with its additions was chosen and the additions are built, item 5 above):

* If the drawing is clean: **A**, with three additions made in the same
  change, because they close its one trap: (1) the firmware says which
  libraries it runs on, in the `ready:` line and a console command, from
  the values of `sdkconfig.h` it was compiled with, and `firmware/devtool.py
  boot` warns when a board that should have the accepted set has not;
  (2) `sdk_build.py upload` (the application at 0x10000 only, after `busy`);
  (3) the size check of the partition on the tool's image too (it is 13,472
  B larger than the ordinary one; 412,832 B of the partition stay free).
  A is the only option whose image has been on the board, it changes
  nothing that other work builds on, and it is undone by one flash.
* **B** only if two builds of the firmware prove a burden in practice. It
  is the cleanest end state (one build, the native upload) and the largest
  change, and it touches every agent's build while they work.
* **C** not before it has been shown end to end; today it is a link that
  succeeded.
* **D** if the drawing is disturbed with every set of items, or the owner
  finds the gain not worth a second build path.

Whatever is chosen gets its own request and record: the requirement
SOT-STO-003 and the audit's figures change with the build, `AGENTS.md`
("Deployment") is a process document and changes only by the owner's
request, and after every platform or framework update the candidate is
built and measured again, because the settings rest on ESP-IDF 5.5.6's.

## Adoption: all seven items are the device's firmware (the owner, 2026-12-08)

**The decision.** Asked on 2026-12-08 "should the rebuilt libraries become
the device's official firmware (REQ-CHAT-20261206-007)?", with the
coordinator's recommendation to adopt, the owner answered: "adopt". The set
is `all`, the seven items of item 3. `firmware/device_libraries.txt` names
it, and the tools' tests hold the name
(`test_the_devices_libraries_are_the_set_the_owner_accepted`,
`test_the_accepted_set_comes_from_the_repositorys_file`,
`test_boot_ends_with_the_line`).

**What it rests on** (items 4 and 5 asked for the board's figures and one
drawing with the owner):

* *The drawing.* The owner's own drawing of Elephant on the board, with the
  firmware of REQ-CHAT-20261206-014's last code built with `all` (2,223,360
  bytes, sha256 e7822196..., written on 2026-12-07): job-0053, 10,741
  points, completed. Read from the board afterwards (2026-12-08, 22.3 h
  after its start; the evidence of WORK-000128 of 2026-12-08): the motion
  queue never below 26 of 32, no near-underrun, no failed allocation, lowest free heap since the
  start 56,248 bytes. The owner was not asked how the drawing looked and
  was told so with the question; the coordinator's alternative for a
  stuttering drawing (the set without `fat-cache`) was not called for by
  those figures.
* *A phone.* The owner, 2026-12-08: "phone tests went well." There is no
  log of that session; that it ran on this image is an inference from what
  the board held (read back byte for byte the same day).
* *The figures.* §16.10 of `docs/audits/memory-pipeline-audit.md` (one
  round beside the ordinary firmware); five fresh starts and ten
  conversions with the access point on, on 2026-12-08, for
  REQ-CHAT-20261206-013 (`docs/PERFORMANCE.md`): no restart, nothing
  refused, about 31 KB more of the heap free at `ready:` than with the
  shipped libraries (166 KB against 135 KB).

**Not done, and said to the owner before the decision:** the scripted phone
sessions of REQ-CHAT-20261206-014's third to fifth part were run with the
shipped libraries only; the items were not judged one by one on the board
(§16.10's table), they are kept as the set that was measured; no soak run.

**What changes.**

* `firmware/device_libraries.txt`: `all`. The device's firmware is built
  with `python3 firmware/sdk_build.py build --items accepted` and written
  with `python3 firmware/sdk_build.py upload` (the application at 0x10000
  only, after `devtool.py busy`).
* `firmware/devtool.py boot` now warns on a board with the *shipped*
  libraries, which is what `pio run -t upload` writes.
* `pio run`, `platformio.ini` and the default environment do not change:
  they build the shipped libraries and stay the build check of every change
  (`sot_firmware`). `custom_sdkconfig` still never goes into the
  repository's `platformio.ini`, for the reasons of the Context.
* SOT-STO-003 names the set. Figures in the documents that were measured
  "with the shipped libraries" stay as they are: they describe a board
  written by `pio run -t upload`, and the firmware of before 2026-12-08.
* `AGENTS.md`, "Deployment", still describes `pio run -t upload` as the
  deliverable. It is a protected artifact: its wording is proposed in
  REQ-AUTO-20261208-002 for the owner's review and is not changed here.

**Consequences.** The device's firmware needs `build/sdk` (the private
PlatformIO copy, about 5 GB at first, 6.6 GB on 2026-12-08, and the network
for its first build). A change of the set is again the owner's decision
through a request. The board itself was not written to for this record: it
runs the image above, whose code is older than the repository's head.

## What the rebuild changes beside the items

Found by comparing the generated `sdkconfig` with the framework's, and the
images of the same commit (`sdk_build.py report`; the figures are in
`docs/audits/memory-pipeline-audit.md` §16.10 and in the request's evidence
record):

* **PSRAM support is compiled out** (`CONFIG_SPIRAM` off: the builder
  derives it from the board definition, which has no PSRAM). The shipped
  libraries carry it, and with it the workaround for a PSRAM cache fault,
  which keeps copies of C library functions in RAM. Without it those
  functions are the ROM's, and the code in RAM shrinks by 15,740 bytes
  (20,640 with the items). That enlarges only the heap region that holds
  32-bit words, not what `malloc` can use.
* **The CPU starts at 240 MHz** instead of 160 (`CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ`,
  from the board definition). Arduino's start-up sets 240 MHz in both
  builds (`F_CPU`), so only the first moments of the start differ.
* **The flash frequency in the configuration is the board's 40 MHz
  instead of 80 MHz** (corrected 2026-12-06; this record first said "DIO,
  40 MHz instead of QIO, 80 MHz", comparing with the framework's base
  `sdkconfig`). The header the ordinary firmware is compiled with
  (`esp32/dio_qspi/include/sdkconfig.h`) has DIO and 80 MHz; the rebuilt
  one has DIO and 40 MHz, from the board definition. The boot loader and
  the partition table of the image are the same files as before, so the
  start and the code read from flash are unchanged. What may differ is the
  speed of the flash driver's own reads and writes, through which the
  internal store goes (LittleFS: the settings and a conversion's scratch
  files). Read from the configuration, not measured; the Pattern
  conversions of the board round, which write such files, took the same
  time on both. A line `CONFIG_ESPTOOLPY_FLASHFREQ_80M=y` among the
  settings would be the way to keep the shipped value; not tried.
* **Components the rebuild does not contain** (Matter, RainMaker, the
  camera driver and others) lose their options; the firmware links none of
  them.
* **With `bt`:** the software coexistence of Wi-Fi and Bluetooth is off too
  (`CONFIG_ESP_COEX_SW_COEXIST_ENABLE` follows; the radio library is linked
  without it), and the RAM the Bluetooth controller reserved (56 KB below
  the firmware's data, which Arduino hands to the heap at start as a region
  of its own) is part of the main region from the start: the firmware's data
  begins at 0x3FFB0000 and the heap 58,400 bytes earlier.

* **The libraries' C code gets unwind tables: about 61 KB more flash.**
  PlatformIO applies the project's build flags before the library pass
  starts, so the libraries are compiled with the project's definitions and
  with its `-fexceptions` (`platformio.ini`; the project's C++ needs it).
  The shipped libraries' C code is compiled without, and has no `.eh_frame`
  entries. The image is larger by that much although its code is smaller;
  no RAM is involved. `-fno-exceptions` given to the library pass through
  ESP-IDF's `EXTRA_CFLAGS` was tried and does nothing: the project's flag
  comes after it on the compiler's command line. Not solved here; it costs
  flash only, and the image keeps more than 400 KB of the partition free.

One thing had to be handled for the rebuild to compile at all:

* **Arduino's SD library does not compile against a FatFs for 512-byte
  sectors only.** `SD.cpp`, `SD_MMC.cpp` and `USBMSCFS.cpp` choose between
  `FATFS::ssize` and a fixed 512 by `#if _MAX_SS != 512`, the name FatFs
  gave its setting before R0.13. It is defined nowhere any more, so they
  always read `ssize`, a field FatFs only has when it supports several
  sector sizes. With `fat-sector` the tool defines `_MAX_SS=512` in both
  compile passes, which selects the libraries' own 512 branch. Nothing else
  reads that name.

## Rejected

* **`custom_sdkconfig` in an environment of the repository's
  `platformio.ini`.** One command would replace the shared libraries and
  delete the desktop build's `CMakeLists.txt` (Context).
* **A private packages directory only** (`PLATFORMIO_PACKAGES_DIR`). The
  rebuild also writes into the core directory's virtual environments and
  ESP-IDF tools, and its project files and the deleted `CMakeLists.txt` are
  a matter of the project directory, not of the packages.
* **A git worktree as the project directory.** The rebuild would still
  delete the worktree's tracked `CMakeLists.txt` and leave its files among
  tracked ones. A copy of the five paths the firmware is built from is
  smaller and cannot be committed by mistake.
* **Patching the Arduino SD library in the private copy.** The definition
  the library itself tests does the same without a changed source file.
* **Arduino as an ESP-IDF component** (`framework = arduino, espidf` with an
  `sdkconfig` in the repository). It makes the firmware an ESP-IDF project:
  a second `CMakeLists.txt` scheme in the repository's root and another
  build for every environment. Too large a change for a measurement.
* **Building the libraries with Espressif's library builder by hand.** Not
  pinned by the platform, and a second tool chain to keep.

## Consequences

* The first candidate build copies about 5 GB and needs the network
  (ESP-IDF's managed components, kept in `build/sdk/cache`). Libraries and
  firmware together took 115 s on the development PC with nothing else
  running and up to 275 s beside other builds. Each other set of items
  compiles the libraries again: the tool first puts the installed Arduino
  packages back into the private directory, so nothing is downloaded again.
* The private copy belongs to the installed platform. After a platform or
  framework update, `build/sdk` is deleted and made again.
* A candidate image is built from a commit, not from the working tree
  (unless asked), so it is the same firmware as the stock image it is
  compared with, apart from the libraries. Two builds of the same commit
  and items differ only in the build time and the checksums that follow
  from it (81 bytes).
* The definition `_MAX_SS=512` rests on Arduino core 3.3.13's source. A
  core update may make it unnecessary or wrong; the tool's report and the
  board's `sd` command (the card's size and use) show it.
* No behaviour of the device changed with this record as written on
  2026-12-06. When an item is adopted, SOT-STO-003 and the audit's figures
  are updated in the same change as the build: done on 2026-12-08
  ("Adoption").
