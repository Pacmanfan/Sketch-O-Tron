# WORK-000090: Step 1: stroke IR v1 - integer 1/8-px delta-varint stroke records with header, CRC and completion record

**Test-Run:** 20261205T154918-957493
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-STO-003
**Decision:** ADR-000216
**Evidence:** VER-000092

## Scope

Step 1 of ADR-000215's plan (report `docs/audits/line-drawing-on-device.md` section 9; audit step 4.1): the stroke IR v1, the compact working format every stroke set of a conversion is held in, in memory and in the scratch file. It is the format the on-device line drawing (steps 2 to 4) writes and its router reads. The planner's interface (record heads read without the points, points fetched per stroke) stays as it was.

## Implementation

- `core/drawing/stroke_store.h`, `core/drawing/stroke_store.cpp`: the stroke IR v1 (ADR-000216). A 16-byte header (`SOTS`, version 1, ordered flag, scale shift 3, frame width and height; `describe()`), records of varint count, varint payload bytes, first and last point as zig-zag varints and the points between as zig-zag varint deltas, integer coordinates in 1/8 working pixel (`strokeIrRound`), and an end record with the CRC-32 of everything before it written by `finish()`. The bytes are the same in memory and on storage. `verify()` checks structure and checksum; the reader stops with `failed()` at a record that runs past the end or the data, and an unfinished store refuses to open (`InvalidState`); a finished store refuses more strokes.
- `docs/decisions/ADR-000216-stroke-ir-v1.md` (new) and its row in `docs/decisions/decisions.txt`.

## Tests

- `tests/unit/test_stroke_ir.cpp` (new): `stroke_ir_round_trip_rounds_to_an_eighth_pixel_in_memory_and_on_storage` (400 random strokes with multi-byte deltas, both places, header bytes, end record and CRC checked against the file), `stroke_ir_is_smaller_than_float_records` (a traced line: under a third of the old size, about two bytes a point), `stroke_ir_single_points_heads_and_random_access`, `stroke_ir_refuses_damage_and_unfinished_stores` (flipped bit fails `verify()`, a truncated file stops the reader with `failed()`), `stroke_ir_empty_store_is_valid`.
- `tests/unit/test_memory.cpp`: `memory_stored_strokes_are_ordered_like_in_memory_and_in_batches` puts its random points on the IR's 1/8-pixel grid, where a stored point is the point itself, so the stored and in-memory orders still compare exactly.
- `tests/image_regression/reference.tsv` and 27 reference images: updated for this intended change (reviewed: see below).
- The t2 run is linked below as **Test-Run:**; the firmware is built with `pio run -e cyd-i2c100`.

## Regression impact and documentation

- Every style whose strokes go through a store (Portrait outline, Landscape, Crosshatched Sketch) draws points rounded to 1/8 working pixel. Reviewed `reference.tsv` diff: 27 of 81 rows changed, all in those three profiles, only the path checksum, movements (-6.2 % to +8.1 %, collinear merging sees different points), path length (at most 0.69 %), join length and time; no converted (preview) checksum changed. Generated sets (rasters, connected paths) and SVG sets in memory are unaffected.
- Scratch storage of the densest conversion of the built-in artwork: 65 KB (measured, `SOT_MEMLAB=1 sot_unit_tests memory_scratch_storage`); the document's earlier 145 KB was replaced.
- Documentation: `docs/IMAGE_PROCESSING.md` section 11 (the IR's layout, rounding, damage handling, scratch figure); `docs/requirements/sketch_o_tron.md` SOT-STO-003 (stroke IR v1 sentence, `stroke_ir_*` tests).

## Traceability

REQ-CHAT-20261205-017 -> SOT-STO-003 -> ADR-000216 -> WORK-000090 -> evidence (pending)

## Transitions

- 2026-12-05T20:39:50.988338+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-05T20:50:07.692437+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
