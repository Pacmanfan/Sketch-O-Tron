# ADR-000214: A 2.5 MB application partition taken from LittleFS; the build refuses an image that does not fit; the internal store is moved by a host tool

**Status:** ACCEPTED
**Date:** 2026-12-05
**Type:** architecture (flash layout, firmware build, device migration)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-STO-003 (amended)
**Request:** REQ-CHAT-20261205-018, Phase 2 step 2.0 (`docs/audits/memory-pipeline-audit.md` §1.1 F10, §12, §13 item 2)

## Context

* **The application partition was full.** `firmware/partitions.csv` had one
  application partition of 0x200000 (2,097,152 bytes, no OTA) and the rest of
  the 4 MB flash as LittleFS (0x1F0000 = 2,031,616 bytes at 0x210000). At
  commit e1ed747, `firmware.bin` (env `cyd-i2c100`) was **2,059,376 bytes:
  98.2 % full, 37,776 bytes left**.
* **The owner wants more on the board.** REQ-CHAT-20261205-017 ports the PC
  vectorizer (centre lines, hatching, least-paper route) to the firmware, and
  phases 3–5 of this request add code. The owner answered the audit's §13
  item 2 on 2026-12-05: "Do what you need to do to make room and to optimize
  for memory. I very much want the more accurate drawings and the supporting
  algorithm on the board."
* **The build did not say when it was too big.** PlatformIO compares the ELF's
  section sizes with the board's 4 MB flash, because its partition logic only
  recognises an `ota_0` partition, not `factory`: "Flash: 47.5 % (used
  1,992,374 bytes from 4,194,304 bytes)". An image larger than the partition
  would have been built, and flashing it would have overwritten the start of
  LittleFS.
* **What LittleFS holds** (from the code, and from the owner's board in the
  full-flash backup `hardware/backup/cyd-board-2026-12-05-before-8240941-flash-4MB.bin`,
  read on the host with `mklittlefs -l`):
  * always: `/cfg/settings` (machine profile, motion, display, **touch
    calibration**, network, kiosk), `/cfg/profiles` (saved conversion
    profiles), the start flags `/cfg/seeded` and `/cfg/gallery-starters`,
    and the scratch files of a conversion under `/tmp` (`path.scratch`,
    `strokes-<n>.scratch`), removed at start and when a conversion is
    replaced;
  * without a memory card: the artwork (`/art`: about 28 KB of LittleFS each,
    7 blocks: picture, thumbnail, metadata; more with a kept original), the
    jobs (`/jobs`) and the history files under `/cfg`.
  * The owner's board: 4 stored pictures, `/cfg/ids`, `/cfg/seeded`,
    `/cfg/settings`; 90,988 bytes of files.
* **Scratch need.** The densest conversion of every algorithm and style on the
  built-in samples peaks at **160,670 bytes** of scratch files (host,
  `SOT_MEMLAB=1 sot_unit_tests memory_scratch_storage`, the device's limits);
  the test caps it at 400 KB. The gallery's longest SVG drawing has 18,132
  movements (about 40 KB of path). The path may take half of the free storage
  minus 32 KB (`core/application/app.cpp`).

## Decision

1. **Partition table** (`firmware/partitions.csv`):

   | Name | Type | Offset | Size | Was |
   |---|---|---|---|---|
   | nvs | data/nvs | 0x9000 | 0x5000 | unchanged |
   | phy_init | data/phy | 0xE000 | 0x1000 | unchanged |
   | factory | app/factory | 0x10000 | **0x280000** (2,621,440 B) | 0x200000 |
   | littlefs | data/littlefs | **0x290000** | **0x170000** (1,507,328 B) | 0x1F0000 at 0x210000 |

   The application gains 512 KB (562,064 bytes free at e1ed747). LittleFS
   keeps 1.44 MB: nine times the measured worst scratch need, and room for
   about 40 pictures when no card is used. No OTA partition (still deferred).
2. **The build refuses an image that does not fit.** `firmware/size_check.py`
   (a PlatformIO post step) compares the real `firmware.bin` with the
   application partition read from `partitions.csv`, prints the usage, and
   when it is too large prints an error, deletes `firmware.bin` and
   `firmware.factory.bin` (so nothing oversized can be flashed) and fails the
   build. `board_build.app_partition_name = factory` makes PlatformIO's own
   size line use the partition instead of the 4 MB flash.
3. **The internal store is moved on the host, not by the firmware.** The new
   table moves LittleFS: the first boot of the new firmware cannot mount the
   old store at the new offset and formats it, so everything on it would be
   lost. `firmware/flash_layout.py migrate <full-flash backup> <image>` reads
   the old partition table from the backup itself, unpacks the old LittleFS
   with mklittlefs, leaves out `/tmp`, packs every other file into an image of
   the new size, reads it back to check that every file is identical, and
   prints the esptool command that writes it at 0x290000. As a fallback it
   prints the stored settings as `devtool.py api PUT /settings` commands, one
   per category, each under the console's 700-character line limit. The
   full-flash backup is the one taken before every flash
   (`hardware/backup/`, AGENTS.md "Deployment").
4. **Procedure** (the main session runs it; agents never flash):
   backup (`esptool read-flash 0 0x400000 ...`) → `flash_layout.py migrate` →
   `pio run -e cyd-i2c100 -t upload` (writes the new table and firmware) →
   `esptool write-flash 0x290000 <image>` → `devtool.py boot` (`storage:
   LittleFS mounted, N of 1507328 bytes used` with N about the old usage) →
   `devtool.py api GET /settings` and `devtool.py cmd touchcal` compared with
   the backup. Written out in `docs/CYD_CONFIGURATION.md`.

## Rejected

* **Trimming code only.** About 38 KB were left. The vectorizer port and
  phases 3–5 cannot be bounded that tightly, and trimming would cost features
  the owner uses.
* **A 3 MB application (LittleFS 960 KB).** Enough for scratch, but without a
  card only about 25 pictures would fit. 512 KB more is about 25 % of the
  current image; it can be revisited with measurements.
* **OTA slots now.** Two 1.9 MB slots would leave too little for the code
  that is being added; over-the-air update stays deferred (V1).
* **A migration inside the firmware** (reading the old store at its old
  offset at the first boot). The new store overlaps the old one, so the old
  data must be read before anything formats; it needs a second LittleFS
  instance on an unregistered region, runs once, and cannot be tested on the
  host. The host tool is small, works from the backup that is taken anyway,
  and is tested with mklittlefs.
* **Settings export/import commands in the firmware.** The firmware on the
  board today has none, so they could not take the backup; the API already
  reads and writes the settings, which the fallback uses.
* **A copy of the settings on the memory card.** Not every board has a card,
  and it would not cover profiles or internally stored pictures.

## Consequences

* **Flashing master once this is committed rewrites the partition table.**
  Without the migration step the board starts with default settings, the
  setup wizard, no machine profile and the built-in touch calibration; the
  pictures stored internally are gone (pictures and jobs on the memory card
  are not touched). The backup still holds everything and the migration can
  be run afterwards.
* Without a memory card the internal store holds about 40 pictures instead of
  the library's limit of 64; a full store is reported as such (SOT-STO-002).
* A path may take at most about 690 KB of scratch storage with an empty store
  (was about 950 KB): about 345,000 movements, far beyond any measured
  drawing (23,639).
* The application has 562,064 bytes of room (at e1ed747) for
  REQ-CHAT-20261205-017 and phases 3–5; the build stops with the reason when
  it is used up.
* Older firmware cannot read a store written under the new table and the
  reverse; going back to an older firmware needs the same migration the other
  way (`flash_layout.py migrate` reads the table of the backup it is given;
  `--partitions <old csv>` names the target table).
