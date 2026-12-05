# WORK-000075: Flash record: 138e5cd on the board (way in, movement planner), pushed

**Test-Run:** 20261205T114242-159355

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-flash-now-answer-to-flash-the--req-chat-20261205-011.md
**Requirements:** SOT-DRAW-002
**Evidence:** VER-000077

## Scope

Flash record: 138e5cd on the board (way in, movement planner), pushed

The owner chose "Flash now" for the way in (b99669f) and the movement planner (138e5cd), and asked to "push any
code also".

## Implementation

- Built `cyd-i2c100` in a clean worktree of 138e5cd (`git worktree add --detach`, removed afterwards), so the
  uncommitted gallery work (REQ-CHAT-20261205-008) was not in the image: 1,979,616 bytes, about 117 KB below the
  2 MB application partition.
- The board was idle (`devtool.py api GET /status`: no job, motion idle).
- Backed up the whole flash (esptool `read-flash`, 460800 baud, 100.8 s) to
  `hardware/backup/cyd-board-2026-12-05-before-138e5cd-flash-4MB.bin` (not committed; bootloader and application
  magic 0xE9 checked).
- Flashed with `pio run -e cyd-i2c100 -t upload --upload-port /dev/ttyUSB0`: hash of data verified.
- `firmware/devtool.py boot`: LittleFS mounted, the card found, motion initialized, `ready: free heap 148304`; the
  two known `i2cWrite()` lines.
- `GET /settings`: 559 x 388, margin 20, `swap_xy`, `invert_x`, calibrated, `mcp23017`.
- `GET /status`: motion idle, no fault.
- `hardware/electrical/v3/README.md`: flash log entry.
- Pushed master to origin, up to and including this record's commit: b99669f, 138e5cd and this commit. The gallery
  work and the owner's 24 pictures are not committed and were not pushed (licence unconfirmed).

## Tests

- t2 run 20261205T114242-159355: PASS (static and process checks; no code changed in this request). The code it
  flashed passed t2 in WORK-000073 (20261205T111435-4177802) and WORK-000074 (20261205T113537-108236), which
  included the firmware build.
- Drawing with the new paths on the machine is left to the owner.

## Regression impact and documentation

- The board runs 138e5cd. Only newly converted drawings change; the saved jobs keep their path.

## Traceability

REQ-CHAT-20261205-011 -> SOT-DRAW-002 -> WORK-000075 -> evidence (pending)

## Transitions

- 2026-12-05T16:42:39.348509+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T16:43:02.052766+00:00 active -> completed by agent-dev-20261205003406-502352
