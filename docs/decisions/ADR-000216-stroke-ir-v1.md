# ADR-000216: Stroke IR v1: integer 1/8-pixel coordinates as zig-zag varint deltas, a versioned header and a checksummed end record

**Status:** ACCEPTED
**Date:** 2026-12-05
**Type:** architecture (memory use, intermediate format)
**Requirements:** SOT-STO-003.
**Request:** REQ-CHAT-20261205-017 (step 1 of ADR-000215's plan, audit step 4.1). **Work:** WORK-000090.

## Context

* Every stroke set of a conversion is a `StrokeStore` (`core/drawing/stroke_store.h`). Before this decision a
  record held the point count, the first and last points and every point as two 32-bit floats: 8 bytes a point.
* The on-device line drawing (ADR-000215) writes its centre lines and its hatching into a store, and its router
  reads them back and writes the ordered line into another. A traced line has a point every pixel or two, so most
  of a store's bytes were mantissas that carry no information at the drawing's resolution.
* The store was not versioned and carried no checksum: a scratch file cut short by full storage, or damaged, could
  be read as fewer or different strokes.

## Decision

The stroke IR v1, the same bytes in memory and in the scratch file:

* **Header (16 bytes):** `SOTS`, version 1, flags (bit 0: the strokes are already in drawing order), scale shift 3
  (coordinates in 1/8 working pixel), frame width and height in working pixels (0 when not given), reserved zeros.
* **Record:** varint point count (at least 1), varint payload bytes, first and last point as zig-zag varints, then
  the points between them as zig-zag varint deltas from the point before. The head can be read without the points,
  so the planner's index of a set it reorders and its batch ordering are unchanged.
* **End record:** varint 0 and the CRC-32 of every byte before it. A reader stops with `failed()` at a record that
  runs past the end record or past the data; `verify()` checks structure and checksum.
* Points are rounded to the nearest 1/8 pixel when they are added (at most 1/16 pixel). Reading returns the rounded
  values exactly, in memory and on storage.

## Consequences

* A traced or hatched line takes about two bytes a point instead of eight (test
  `stroke_ir_is_smaller_than_float_records`), so the same `strokeMemoryBytes` holds about four times as many
  points before a store spills, and a scratch file is a quarter of its size.
* The rounding changes the drawn paths of the styles whose strokes go through a store (Portrait outline, Landscape,
  Crosshatched Sketch) by less than a step in most points: 27 of the 81 image-regression references changed their
  path checksum, path lengths by at most 0.69 %, movement counts by -6.2 % to +8.1 % (collinear merging sees
  different points); no conversion preview changed. The references were updated for this intended change.
* The stroke IR is a working format, never stored across sessions or sent to a browser; its version is for the
  scratch file and the tools that read it. A change of the record layout needs a new version.
* Tests: `stroke_ir_*` (round trip in memory and on storage, header and end record, size, damage and truncation,
  empty stores), `memory_stroke_store_*`.
