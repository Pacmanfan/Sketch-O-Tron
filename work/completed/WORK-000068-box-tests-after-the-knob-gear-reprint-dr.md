# WORK-000068: Box tests after the knob-gear reprint; drawing area re-measured at 559 x 388

**Test-Run:** 20261205T004701-1702430
**Status:** completed
**Type:** investigation
**Request:** requests/processing/2026-12-05-reboot-the-system-and-let-s-co-req-chat-20261205-001.md
**Requirements:** SOT-PERF-001, SOT-MOT-009
**Evidence:** VER-000070

## Scope

Box tests after the knob-gear reprint; drawing area re-measured at 559 x 388

## Implementation

- No code change. On the board: restarted (tmp/sotbridge.py), systems check; whole-area rectangles at 30/90/150 units/s; the area re-measured from the owner's bottom-right corner (559 x 388) and set with `PUT /settings` (draw_width/height, travel_max_x/y; margin kept at 20); a rectangle along the margin at 120 units/s (tmp/outline_test.py gained `--inset`).
- `docs/PERFORMANCE.md`: calibration table (area, margin) and the box traces; `hardware/electrical/v3/README.md`: the dated record; `docs/manual/index.html`: the reference machine's area.

## Tests

- Hardware: the traces above, counts from `mcp`, verdicts from the owner (recorded in docs/PERFORMANCE.md and tmp/outline_test.jsonl). Repository: the t2 run linked as **Test-Run:**.

## Regression impact and documentation

- The smaller area makes the saved jobs made for 588 x 446 and 560 x 400 too big for the drawing area (refused at start); the pictures remain and can be converted again. The margin as a safe zone for all drawings and in the settings UI follows as its own request.

## Traceability

REQ-CHAT-20261205-001 -> SOT-PERF-001, SOT-MOT-009 -> WORK-000068 -> evidence (pending)

## Transitions

- 2026-12-05T05:46:01.158855+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T05:47:30.586261+00:00 active -> completed by agent-dev-20261205003406-502352
