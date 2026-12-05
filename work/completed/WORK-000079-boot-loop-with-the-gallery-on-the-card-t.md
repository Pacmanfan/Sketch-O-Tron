# WORK-000079: Boot loop with the gallery on the card: the loop task's stack overflowed during a PNG decode at start; 16 KB loop stack

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-the-sdcard-is-now-back-in-the--req-chat-20261205-014.md
**Requirements:** SOT-STO-003
**Evidence:** VER-000081
**Test-Run:** 20261205T125626-376658

## Scope

Boot loop with the gallery on the card: the loop task's stack overflowed during a PNG decode at start; 16 KB loop stack

The owner put the card with the gallery back in the board, and the board
reset at every boot (the screen flashed). On the serial line, firmware ed9de0f
showed a TG1WDT reset, then `Guru Meditation Error ... LoadProhibited` in
`multi_heap_malloc`.

Cause:
- The Arduino loop task has an 8 KB stack by default.
- `setup` -> `Application::start` -> `seedArtwork` -> `galleryCopy` ->
  `Library::importImage` -> `decodeImage` used about 11.8 KB of it, because
  stb_image keeps its zlib tables and palette on the stack (about 7.9 KB).
- The overflow corrupted the heap.
- The library's own pictures are stored raw (`.gray`), so before the gallery
  no PNG had been decoded on this task.

## Implementation

- `firmware/src/main.cpp`:
  - The loop task has a 16 KB stack (`SET_LOOP_TASK_STACK_SIZE(kLoopStackBytes)`).
  - The ready line and the 60-second report print how much of the stack was
    never used.
- REQ-CHAT-20261205-015 then removed the decode from start-up altogether
  (gallery format 2). The 16 KB stays for any image decoded on this task.

## Tests

- No host test can show a task's stack. The check is the board:
  - The 16 KB build booted with the card in: 8 starters imported, 12
    artworks. `ready: free heap 124564, largest block 69620, min free 115180,
    loop stack never used 12032 of 16384`.
  - The next build imported 16 more PNG starters at start; at its lowest,
    3,888 bytes of the stack were never used. That is about 12.5 KB used,
    more than the old 8 KB.
  - Evidence VER logs.
- t2 (with the firmware build) is linked as **Test-Run:**.

## Regression impact and documentation

- **Cost:** 8 KB more for the loop task's stack, taken from the heap at
  start: 124,564 bytes free at ready against 148,304 on 138e5cd. The rest of
  the difference is the gallery's index and the starters' metadata.
- **Docs:**
  - `docs/ARCHITECTURE.md` (execution contexts): the loop task's stack and why;
  - SOT-STO-003.
- **Still to record:** `docs/PERFORMANCE.md` gets the boot figures of the
  committed build when it is flashed (the REQ-CHAT-20261205-012 flash record).

## Traceability

REQ-CHAT-20261205-014 -> SOT-STO-003 -> WORK-000079 -> evidence (pending)

## Transitions

- 2026-12-05T17:56:10.669165+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T17:57:13.208119+00:00 active -> completed by agent-dev-20261205003406-502352
