# WORK-000091: Step 2: one-bit image, Zhang-Suen thinning in place and the read-only centre-line tracer (spurs, smoothing, Douglas-Peucker)

**Test-Run:** 20261205T155814-986109
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-IMG-007
**Evidence:** VER-000093

## Scope

Step 2 of ADR-000215's plan (report `docs/audits/line-drawing-on-device.md` section 9, stage B): the one-bit image, Zhang-Suen thinning in place and the read-only centre-line tracer with the spur filter, smoothing and Douglas-Peucker, ported from tools/vectorize/vectorize.py and the design prototype's tracer, writing strokes through a callback (the line drawing of step 3 writes them into the stroke IR of step 1). Not yet used by any look.

## Implementation

- `core/image/bitset.h/.cpp` (new): `BitImage`, one bit per pixel, rows packed into bytes; allocation without exceptions (`create()` returns false).
- `core/drawing/centerline.h/.cpp` (new): `thinZhangSuen` (in place, row-delayed removals so each sub-iteration decides from the image before it, exactly the parallel algorithm), `traceCenterlines` (nodes in a sorted list bounded by `memoryBytes`, chains walked from nodes in raster and neighbour order, kept once, node-less loops, spur filter, exact smoothing in sixteenths of a pixel in place, OpenCV `approxPolyDP` ported over 16-bit point indices, `minLen`), and the pieces `smoothChain` / `approxPolyDP` for tests and tools. Cancel through `Progress` (which also lets the device's other tasks run).

## Tests

- `tests/unit/test_centerline.cpp` (new): `centerline_thinning_matches_the_prototype` and `centerline_trace_gives_the_prototypes_strokes_in_its_order` compare skeleton and strokes pixel for pixel / point for point with the Python output for three masks (a synthetic one with a T junction, a spur, a ring, a staircase, a filled square, an X and an isolated pixel; a border frame with a spiral; a 120 x 90 crop of the XDoG line mask of the gallery picture ancient-tree at K = 1) - all equal; `centerline_bitset_reads_clear_outside_and_counts`; `centerline_smoothing_and_simplification_pieces`; `centerline_memory_is_bounded_and_cancel_stops` (trace peak 8,888 bytes beyond the skeleton for 709 strokes of a dense 200 x 120 mask, under a 32 KiB heap cap; node list over budget refused with the reason; cancel by Progress and by the callback).
- `tests/unit/centerline/make_fixtures.py` (new) writes `tests/unit/centerline/fixtures.txt` (masks, the prototype's skeletons and strokes).
- t2 linked below as **Test-Run:**; `pio run -e cyd-i2c100`.

## Regression impact and documentation

- No behaviour changes yet: nothing calls the new code until step 3/5. Flash grows by the new code only if linked (it is not referenced by the firmware yet).
- Documentation: `docs/IMAGE_PROCESSING.md` section 6 (centre lines of a one-bit image); `docs/requirements/sketch_o_tron.md` new SOT-IMG-007 (grows with steps 3-6) and its line in `docs/requirements/requirements.txt`.

## Traceability

REQ-CHAT-20261205-017 -> SOT-IMG-007 -> WORK-000091 -> evidence (pending)

## Transitions

- 2026-12-05T20:57:09.729157+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-05T20:59:28.607033+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
