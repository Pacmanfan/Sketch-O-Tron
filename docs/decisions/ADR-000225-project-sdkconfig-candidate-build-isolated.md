# ADR-000225: The firmware with a project sdkconfig is a candidate, built apart from the repository and from the shared PlatformIO directory; an item is adopted only on the board's figures

**Status:** ACCEPTED (the way the candidate is built and judged; no item is adopted yet)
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
   `docs/BUILD_AND_TEST.md` ("Candidate build with a project sdkconfig")
   and compares with the stock image of the same commit. An item is kept
   when its gain shows and nothing is lost: the access point, a phone's
   upload, the card and a drawing. Until that is recorded here, **the
   firmware of the device is the default environment's, built with the
   shipped libraries, exactly as before**; `platformio.ini`, the default
   build and the test suite's firmware build are unchanged.
5. **How an adopted configuration becomes the device's build is decided
   when the figures are in**, not here. It cannot be a `custom_sdkconfig` in
   the repository's `platformio.ini` (item 2). The choices then are: the
   device's firmware is built through `sdk_build.py`; or the PlatformIO
   project moves out of the repository's root; either with its own record.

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
* **Flash mode and frequency in the configuration** are the board's (DIO,
  40 MHz) instead of the library builder's (QIO, 80 MHz). The boot loader
  and the partition table of the image are the same files as before.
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
* No behaviour of the device changes with this record. When an item is
  adopted, SOT-STO-003 and the audit's figures are updated in the same
  change as the build.
