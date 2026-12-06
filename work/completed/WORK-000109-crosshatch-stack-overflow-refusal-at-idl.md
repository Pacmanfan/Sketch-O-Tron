# WORK-000109: Crosshatch stack overflow, refusal at idle memory and slow line drawing after the strict no-lift joins (board run of 214c9e0)

**Test-Run:** 20261206T041325-4184873
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-board-results-for-214c9e0-flas-req-crash-20261206-001.md
**Requirements:** SOT-DRAW-002, SOT-STO-003, SOT-IMG-007
**Decision:** ADR-000221
**Evidence:** VER-000114

## Scope

The board's run of 214c9e0 (env cyd-i2c100, reported by the coordinator):

1. CRASH: Crosshatch rebooted the board on Pagoda and Cat ("Stack canary watchpoint triggered (sot-process)", plan stage,
   `tmp/memtest/crash-214c9e0.log`): `routePart` recursed three times (880 B a level on xtensa) on top of
   planPathTo / runConversionPipeline / runProcessing / DrawingTimeEstimator::window; about 12.4 KB of the 12,288 B task stack.
2. REFUSAL: Celtic Knot in Crosshatch refused at idle memory ("cannot be joined ... in the memory free now"): the halving's
   8-byte sort keys did not fit.
3. TIME: Lines conversion on the board 30 -> 77 s (Pagoda) and more for the others: the strict route's contact sweep re-read
   strokes from the store (a scratch file on the memory card on the device) about 16 times each.

The gallery refresh (item 4 of the same report) is its own request, REQ-CHAT-20261206-002.

## Implementation

- `core/drawing/line_route.cpp`:
  - `Router::routePart` is a loop over a fixed list of parts (`Range todo[40]`, at most log2(n) + 1 waiting), not recursion;
    `Router::routeOnce` is one attempt.
  - `Router::halve` orders a part by its strokes' ends' midpoints (noted at gather time in `gatheredMid_`) with an in-place
    heap sort keyed (midpoint, offset), the order of before; the median halves; no allocation, no store reads.
  - `tooMany_`: a part one and a half times one that did not fit is halved untried.
  - `StrokeCache`: per tile, the strokes read (1/8 px int16 ring, FIFO eviction, exact round trip), only in the scratch
    arena's far end (`Buf::alloc(..., aside)`), at most min(8 KB, room / 4); `Budget::onShort` / `reclaim` make it give
    memory back before anything is refused. `TileRouter::load`/`build`/`contacts`/`walk` use it; `reads_` counted.
- `core/drawing/line_route.h`: `LineRouteStats::reads`.
- `core/drawing/planner.cpp`: `routeSet` caps tiles at memory / 64 ends; `DrawingTimeEstimator::window` recomputes segment
  lengths instead of holding an array (frame 1,664 -> 896 B on the device).
- `core/common/arena.h/.cpp`: `scratchAllocateInArena(n, farEnd)` (from the thread's arena only).

## Tests

- `tests/unit/test_join_rule.cpp`: `join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`
  (Pagoda, Cat, Celtic Knot, F-1 Jet in Lines at Tiers 1 and 5, Pattern and Crosshatch at 24, 13 and 6 KB: every one
  converts, inside the margin, blank paper counted; its stack measured on a probed thread is at most 13 KB on the host
  and no deeper at less memory). On HEAD 44e3399 without the change it fails: Crosshatch 13.9 / 16.9 KB, and Pagoda,
  Cat and Celtic Knot refused at 6 KB. `checkCounted` gained the ink map's cell (2-pixel cells at 6 KB).
- `tests/support/stack_probe.h` (new): `runOnProbedStack`, the high-water mark of a function on a painted pthread stack.
- `tests/unit/test_line_route.cpp`: `line_route_reads_each_stroke_about_once_with_an_arena` (with an arena the line is
  the same to the point, the reads at most a quarter of those without and at most 4 a stroke, the route's memory within
  its budget, nothing left in the arena).
- **Test-Run:** 20261206T041325-4184873 (t2, PASS: 243 unit, 86 integration, 35 simulator, 4 regression, 28 browser,
  firmware build, audits; built with REQ-CHAT-20261205-017's then uncommitted files).
- **Test-Run:** 20261206T043514-112350 (t2 on 059e096, REQ-017's push, + this change, with the documentation: PASS; the
  unit, integration, simulator and regression binaries unchanged since the run above). HEAD 44e3399 + this change alone (a scratch worktree): 241 unit, 86 integration, 35
  simulator, 4 regression pass. `python3 firmware/build_check.py cyd-i2c100`: PASS.

## Regression impact and documentation

- Lines: the halves are those of before; Tier 1 blank paper unchanged (2,808 units on the nine regression pictures),
  Tier 5 9,098 -> 9,558 (more parts from the pre-split at one and a half times a failed part). Crosshatch 2,943 ->
  2,633 (tiles sized to the memory). Pattern, vector and gallery unchanged. Image regression references unchanged.
- Memory: the cache is in the arena only; the device heap model's tests pass (access point on and off).
- Documentation: ADR-000221 (new), ADR-000220 (amended by), SOT-DRAW-002 and SOT-STO-003 extended; IMAGE_PROCESSING
  section 6/8, KNOWN_LIMITATIONS, PERFORMANCE (held exclusively by REQ-CHAT-20261205-017: see below).
- Not measured: the device time and stack. The board has to measure both (the firmware prints "sot-process: stack never used").

## Traceability

REQ-CRASH-20261206-001 -> SOT-DRAW-002, SOT-STO-003, SOT-IMG-007 -> ADR-000221 -> WORK-000109 -> VER-000114

## Transitions

- 2026-12-06T09:08:58.978912+00:00 created in active by agent-dev-20261206000835-7a5092
- 2026-12-06T09:36:26.097945+00:00 active -> completed by agent-dev-20261206000835-7a5092
