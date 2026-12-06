# WORK-000104: Memory pass C: the memory card mounted with 3 file slots instead of 4 (the mount is one block of about 22.8 KB; about 4.5 KB less), and the most read streams open at once shown by the sd command

**Test-Run:** 20261205T222522-2415826
**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-DIAG-001
**Evidence:** VER-000106

## Scope

The board (REQ-CHAT-20261205-017's reading of `tmp/memtest/before-d9e9888.log`)
shows that a card mount is one block of 22,792 B: the FAT driver's state and
a 4 KB sector buffer for each of the 4 file slots. When no free block of
that size is left, the card cannot be mounted. The memtest then failed with
"File not found: /art/art-0005.gray". Fewer slots make the block smaller.

## Implementation

- `firmware/include/board.h`: `SOT_SD_MAX_FILES` 4 → 3, with the reason.
  Every card operation except a read stream opens and closes its file under
  the card's recursive lock (`SOT_CARD_OP` in `firmware/src/esp_platform.cpp`),
  so at most one such file is open at a time. The other slots are for read
  streams (a running drawing, a browser download, a copy). Scratch files
  are on the internal store. Three slots leave two read streams beside an
  operation. When all slots are taken, `openRead` returns nothing and the
  caller reports that the file could not be read; nothing crashes.
- `SdCardFileSystem` counts the most read streams open at once
  (`mostStreams()`), and the `sd` console command prints it with the open
  count and the number of slots. A board figure that never passes 1 would
  justify 2 slots (another 4.5 KB).
- Documentation:
  - `docs/CYD_CONFIGURATION.md`: the mount's cost, measured as one block,
    and the default of 3;
  - audit §16.6 C1 and §16.7 steps 10–11 (the mount's size on the board,
    and `lvmem` per screen for the LVGL pool proposal).

## Tests

- Firmware build (`sot_firmware/build`). The card exists only on the device,
  so there is no host test.
- t2 for the request (run linked below).
- Board, by the coordinator: audit §16.7 step 10.

## Regression impact and documentation

- If three read streams on the card are ever open at once while an operation
  runs, the fourth open fails with a read error instead of succeeding. The
  `sd` figure shows whether that ever comes close.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003, SOT-DIAG-001 -> WORK-000104 -> VER-000106 -> docs/audits/memory-pipeline-audit.md §16 (C1)

## Transitions

- 2026-12-06T03:24:39.281936+00:00 created in active by agent-dev-20261205143528-44238c
- 2026-12-06T03:26:54.924908+00:00 active -> completed by agent-dev-20261205143528-44238c: Card mounted with 3 file slots; VER-000106, run 20261205T222522-2415826 PASS, gate PASS
