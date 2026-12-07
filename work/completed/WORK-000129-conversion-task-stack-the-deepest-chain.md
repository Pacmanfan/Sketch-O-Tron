# WORK-000129: Conversion task stack: the deepest chain, less stack in the plan stage, a budget check on the host probe

**Test-Run:** 20261206T211645-3968396
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-the-conversion-task-s-stack-ma-req-chat-20261206-009.md
**Requirements:** SOT-STO-003, SOT-DRAW-002
**Decision:** ADR-000227
**Evidence:** VER-000135

## Scope

REQ-CHAT-20261206-009. On the board the conversion task's stack (12,288 bytes)
had 1,484 bytes never used after Crosshatch on Pagoda at 097e104 and 1,732 at
88cbcf7; the host's probe had predicted a change of 16 to 48 bytes.

1. Find the deepest chain in Crosshatch and its frames; explain the 248
   bytes and how far the host probe is from the device.
2. Bring the margin to a safe figure by using less stack. The stack is not
   made larger.
3. The looks' output does not change (image-regression references byte for
   byte; the no-lift join rule and the margin rule untouched).
4. A check that fails when the host probe's figure rises above a budget.
5. Lines, Pattern and the gallery's pictures against the same budget.

The board was in use: nothing ran on it. The board check is the
coordinator's.

## Findings

* **The deepest chain** (device frames, `-fstack-usage` and the image's
  `entry` instructions; found by tracing the conversion's calls on the host
  and weighting each with the device's frame): `runProcessing` 1,152 →
  `runConversionPipeline` 1,440 → `planPathTo` 1,520 → its route of a stored
  set 400 → `routeLineDrawing` 736 → `Router::routeTile` 1,376 →
  `TileRouter::route` 624 → eight callback frames 304 → `addStroke` 224 →
  `emit` 64 → `PathWriter::add` 32 → `PathWriter::out` 288 →
  `PathStore::add` 240 = **8,400 bytes**, then the device's file system for
  the write of the path's scratch file. The board's figures put 2.0 to 2.4
  KB below that; the firmware's call graph gives at most 3,152.
* **The 248 bytes** are not in the application: every frame of the chain is
  the same in the builds of 88cbcf7 and 097e104, and the look values change
  the chain by 0 to 32 bytes. They are below it: the file system's work for
  the deepest of the few writes a conversion makes, or an interrupt's frame
  (192). Located, not proven: it cannot be told from one figure per build.
* **The host probe** that made the prediction runs the pipeline without a
  path store: it never reaches the device's deepest point and has no file
  system. It was right about the part it measures.

## Implementation

- `core/common/util.h`: `SOT_NOINLINE`.
- `core/application/pipeline.cpp`: `runConversionPipeline`'s stages are
  functions with frames of their own (`frameStage`, `lineDrawingSet`,
  `vectorStrokes`, `planStage`); the line drawing's framing settings are
  copied where they are used. 1,440 bytes under the planner became 224 + 192.
- `core/drawing/planner.cpp`: `planPathTo` draws each kind of set in a local
  function with its own frame (readers, batch, a hand-made set's store); no
  reader is held open while the route runs; refusal messages built out of
  line. `planPathTo` 1,520 → 1,200, `PathWriter::out` 288 → 96.
- `core/jobs/path_store.cpp`: the storage-full messages built out of line.
  `PathStore::add` 240 → 112.
- `core/drawing/line_route.cpp`: the route's list of waiting parts 40 → 24
  entries (23 halvings one inside another). `Router::routeTile` 1,376 → 1,248.
- `core/application/app.cpp` was registered and is unchanged
  (`runProcessing`'s 1,152 bytes stay: moving its pipeline input and output
  to the heap would cost the heap the same bytes at its lowest; ADR-000227).

The chain at the file-system call is now **6,608 bytes** (1,792 less);
Pattern's 3,344 (4,960 before), a photograph's line drawing 5,904 (5,968).
Firmware: 556 bytes more flash, static RAM unchanged.

## Tests

- New: `stack_budget_a_conversion_task_stays_within_its_stack_budget_in_every_look`
  (`tests/unit/test_stack_budget.cpp`, in `sot_unit_tests`): the task's
  whole entry through `Application` on the device's limits and paths, on a
  painted stack; one budget for every look (Debug 11,392, Release 9,752).
  It fails on 1f7d8ff (9 conversions over, both builds) and passes with the
  change. `SOT_STACK_REPORT=1` runs the whole gallery (288 conversions).
- Host probe, the device's path, Crosshatch / Lines / Pattern, deepest of
  the gallery: Debug 12,160 / 12,432 / 5,424 before, 10,880 / 11,152 / 4,496
  now; Release 11,048 / 11,080 / 5,640 before, 9,240 / 8,984 / 3,696 now.
- Host probe, the pipeline alone (`join_rule_gallery_pictures_…`):
  Debug 11,904 / 9,648 / 5,168 before, 10,784 / 9,024 / 4,400 now; Release
  10,840 / 9,576 / 5,192 before, 9,392 / 8,616 / 3,592 now.
- `sot_image_regression`: 4 of 4 against the unchanged references.
- t2: run 20261206T211645-3968396 on the final files, PASS (linked above); before it 20261206T210116-3907728 (every group ran) and 20261206T211300-3948735, both PASS (VER-000135, Runs).
- `pio run -e cyd-i2c100` and `-e cyd` succeed in private build directories.

## Regression impact and documentation

- No output changes: the image-regression references are untouched, and the
  agent of REQ-CHAT-20261206-006 found its sixteen drawings' measures and
  join report the same byte for byte with these core changes.
- An unreadable stroke store is still refused before anything is drawn; when
  the route is used, the refusal now comes from the route's own open of the
  store, not from a reader `planPathTo` opened beforehand and did not use.
- Documentation: `docs/decisions/ADR-000227-…`, `docs/requirements/sketch_o_tron.md`
  (SOT-STO-003), `docs/PERFORMANCE.md` ("The conversion task's stack"),
  `docs/BUILD_AND_TEST.md`, `docs/KNOWN_LIMITATIONS.md`,
  `docs/audits/look-settings-evaluation.md` (§5.2).

## Open

- **The board after this change is not measured.** Expected (estimates):
  Crosshatch about 3,276 never used on Pagoda and 3,680 on Cat, Pattern
  about 6,860 on Cat. Floor: 2,048 (ADR-000227).
- The cause of the 248 bytes is located below the application, not proven.

## Traceability

REQ-CHAT-20261206-009 -> SOT-STO-003, SOT-DRAW-002 -> ADR-000227 -> WORK-000129 -> VER-000135

## Transitions

- 2026-12-07T01:21:45.815712+00:00 created in active by agent-dev-20261206195710-d4db95
- 2026-12-07T02:21:28.442857+00:00 active -> completed by agent-dev-20261206195710-d4db95
