# WORK-000092: Step 3: tone producer - banded canvas blurs, bilinear rows, XDoG lines, island fill, hatching with joins, ink map

**Test-Run:** 20261205T161226-1025780
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-IMG-007
**Evidence:** VER-000094

## Scope

Step 3 of ADR-000215's plan (report section 9): the tone producer - stage A (XDoG lines from integer Gaussians run in bands on the 160 px canvas and upsampled row by row), stage C (two tone levels, island removal by a bounded fill, hatching with joins) and the ink map the route needs, writing the strokes (with stage B's centre lines) into the stroke IR. Not yet used by a look (step 5 wires it).

## Implementation

- `core/drawing/line_drawing.h/.cpp` (new): `LineDrawingParams` (ADR-000215 defaults), `lineTiers()` / `chooseLineTier()` (K, tile cap, candidates, ink cell, needs 44/31/19/13/7 KB), `lineWorkingSize`, `InkMap` (one bit a cell, `paper()`), `lineEdgeMask` (stage A), `removeSpecks`, `lineToneMask`, `hatchMask` (stage C), `lineInkMap`, and `lineDrawingStrokes` (A, B, C, then the ink map, each freeing its memory before the next; progress 0-100 and cancel). Blurs: `BandBlur` (ring of 2R+1 rows at canvas width); upsampling: `Bilinear` (OpenCV INTER_LINEAR coefficients computed per column, no table).
- `core/drawing/centerline.cpp/.h`: the tracer keeps no node list (a node is recognised from the skeleton: 8 lookups instead of a binary search), walks a chain once to decide and again into a buffer reserved to its length, and smooths in place in that buffer (the separate point copy is gone); `traceCenterlines` loses its memory parameter. Same strokes (fixtures unchanged).
- `core/drawing/stroke_store.cpp`: a buffer that may spill is reserved once at memoryBytes + 256 B, so it does not double (doubling briefly held three times the allowance).

## Tests

- `tests/unit/test_line_drawing.cpp` (new): `line_drawing_masks_match_the_prototype` (edge, both tone masks and the ink map bit for bit at K = 1 and 0.5 on a 64 x 48 piece of ancient-tree's canvas: 0 differing pixels), `line_drawing_strokes_match_the_prototype` (all 654 strokes of the prototype's method_tone_src, point for point within 1/16 px), `line_drawing_memory_stays_within_the_tier_and_never_holds_a_grey_image` (the nine regression pictures at every tier under a heap cap of the tier's need, strokes spilling to a file with the device's 2 KB buffer; peaks 28,328 / 28,328 / 17,744 / 10,608 / 7,032 B), `line_drawing_cancel_stops_every_stage`, `line_drawing_blank_and_black_pictures`, `line_drawing_tiers_follow_the_free_memory`.
- `tests/unit/test_centerline.cpp`: no node-list refusal any more; new `centerline_pathological_masks_checkerboard_and_solid` (checkerboard: 10,383 strokes, 160 B beyond the mask; solid block: one line).
- `tests/unit/line_drawing/make_fixtures.py` + `fixtures.txt` (new).
- t2 linked below as **Test-Run:**; `pio run -e cyd-i2c100`.

## Regression impact and documentation

- Nothing uses the line drawing yet. The stroke store change affects every spilling set's memory only (same bytes); the tracer change keeps its output (fixtures identical).
- Documentation: `docs/IMAGE_PROCESSING.md` section 6 (stages A and C, the ink map, measured peaks, cancel; the tracer without a node list) and section 11 (reserved spill buffer); SOT-IMG-007 extended.

## Traceability

REQ-CHAT-20261205-017 -> SOT-IMG-007 -> WORK-000092 -> evidence (pending)

## Transitions

- 2026-12-05T21:11:49.320735+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-05T21:14:23.820187+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
