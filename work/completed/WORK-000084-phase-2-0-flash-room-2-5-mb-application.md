# WORK-000084: Phase 2.0 flash room: 2.5 MB application partition from LittleFS, build fails when the firmware outgrows it, LittleFS migration

**Test-Run:** 20261205T145507-772045
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-PERF-001
**Decision:** ADR-000214
**Evidence:** VER-000086
**Test-Suites:** sot_firmware, sot_unit, sot_integration

## Scope

Phase 2.0 flash room: 2.5 MB application partition from LittleFS, build fails when the firmware outgrows it, LittleFS migration

## Implementation

Audit §12 step 2.0, decided by the owner on 2026-12-05 ("Do what you need to
do to make room"). ADR-000214.

- `firmware/partitions.csv`: factory 0x10000 + **0x280000** (was 0x200000),
  littlefs **0x290000 + 0x170000** (was 0x210000 + 0x1F0000). nvs and
  phy_init unchanged. No OTA.
- `firmware/size_check.py` (new, PlatformIO `post:` script): compares the
  real `firmware.bin` with the factory partition of the table in use, prints
  `firmware.bin: N of M bytes ... K bytes left`, and when it does not fit
  prints the excess, deletes `firmware.bin` and `firmware.factory.bin` and
  fails the build.
- `platformio.ini`: `board_build.app_partition_name = factory` (PlatformIO's
  own line now counts against 2,621,440 bytes, not the 4 MB flash) and the
  post script.
- `firmware/flash_layout.py` (new, host only): partition CSV and binary
  table parser and writer (byte-identical to the build's `partitions.bin`),
  the size check, and `migrate <full-flash backup> <image>`: reads the old
  table from the backup at 0x8000, unpacks the old LittleFS with mklittlefs,
  leaves `/tmp` out, packs the rest into an image of the new partition's
  size, unpacks it again and compares every file, prints the esptool
  command (`write-flash 0x290000`) and the settings as one
  `devtool.py api PUT /settings` command per category (each under the
  console's 700-character limit) as a fallback.
- `firmware/build_check.py` (suite `sot_firmware`): runs
  `firmware/tests` before the build. No new suite: a change of
  `scripts/test_manifest.json` would select `scripts/unit`, which fails at
  HEAD on `test_root_readme` (README.md 97 > 80 lines, pre-existing).

What LittleFS holds and what the reflash would lose (from the code and from
the owner's last full-flash backup, `hardware/backup/cyd-board-2026-12-05-before-8240941-flash-4MB.bin`,
read on the host only with `mklittlefs -l`): `/cfg/settings` (machine
profile "V3 hardware", calibrated, motion, display with the touch
calibration, network, kiosk), `/cfg/ids`, `/cfg/seeded`, and four pictures
in `/art` (stored before the memory card was used; invisible while a card is
present); `/jobs` and `/tmp` empty. 15 files, 90,988 bytes. Pictures, jobs
and history on the memory card are not affected.

Sizing: densest conversion's scratch peak 160,670 bytes (host, device
limits, `SOT_MEMLAB=1 sot_unit_tests memory_scratch_storage`); the gallery's
longest SVG has 18,132 movements. 1,507,328 bytes of LittleFS is nine times
the scratch need; without a card about 40 pictures fit (28 KB of LittleFS
each).

## Tests

- `firmware/tests/test_flash_layout.py` (16 cases, run by `firmware/build_check.py`):
  the table (factory ≥ 0x280000, LittleFS directly after it to the end of
  the 4 MB, alignment, no overlap), binary round trip, size check (fits,
  exactly full, one byte over, OTA-only table, CLI exit codes), the settings
  fallback (one command per category under 700 characters, touch
  calibration included, damaged file refused), and the move with mklittlefs:
  a 4 MB image under the old table with settings, ids, a picture, a job and
  a scratch file → every file but the scratch file identical in an image of
  exactly 0x170000 bytes, read back independently; CLI; a backup without a
  table and a truncated backup are refused.
- Build: `pio run -e cyd-i2c100` (private `PLATFORMIO_BUILD_DIR`) PASS,
  size line printed; **negative test**: the same build against a 0x1F0000
  application partition fails, PlatformIO's own check having passed it
  (98.1 % of the ELF sections), and both images are deleted.
- Dry run on the owner's real backup (host only): 15 files kept, read back
  identical, `write-flash 0x290000`.
- t2: `python3 scripts/run_tests.py --tier t2 --request <request> --build
  --build-dir build/req018-debug` — PASS (devsys, audits, sot_unit 178,
  sot_integration 73, sot_firmware).

## Regression impact and documentation

- The code is unchanged: the image is the same 2,059,376 bytes; only the
  partitions around it moved. Flashing master from this commit on rewrites
  the table: without the migration the board starts with default settings
  and the built-in touch calibration (the backup keeps everything; the
  migration can be run afterwards).
- Documentation: `docs/CYD_CONFIGURATION.md` (new "Flash layout" section
  with the backup, migrate, flash, write, check commands),
  `docs/PERFORMANCE.md` (Firmware size), `docs/KNOWN_LIMITATIONS.md`,
  `docs/BUILD_AND_TEST.md`, `docs/ARCHITECTURE.md`, SOT-STO-003 amended,
  ADR-000214 with `docs/decisions/decisions.txt`.
- **Board steps (main session; this work did not touch the board):** the
  backup, `flash_layout.py migrate`, upload, `write-flash 0x290000`, `devtool.py boot`
  (`storage: LittleFS mounted, N of 1507328 bytes used`), `api GET /settings`
  and `cmd touchcal` compared with the backup.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003, SOT-PERF-001 -> WORK-000084 -> VER-000086 -> ADR-000214, firmware/partitions.csv, firmware/size_check.py, firmware/flash_layout.py

## Transitions

- 2026-12-05T19:54:51.514471+00:00 created in active by agent-dev-20261205143528-44238c
- 2026-12-05T20:00:01.470812+00:00 active -> completed by agent-dev-20261205143528-44238c: Step 2.0 delivered: 2.5 MB application partition, build size check, LittleFS migration tool; gate PASS on run 20261205T145507-772045. The migration on the board is run by the main session (docs/CYD_CONFIGURATION.md, Flash layout).
