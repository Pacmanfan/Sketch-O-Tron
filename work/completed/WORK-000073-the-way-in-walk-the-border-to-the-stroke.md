# WORK-000073: The way in: walk the border to the stroke nearest it, start near the border

**Test-Run:** 20261205T111435-4177802

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-so-one-thing-i-noticied-while--req-chat-20261205-009.md
**Requirements:** SOT-DRAW-002
**Evidence:** VER-000075

## Scope

The owner saw, drawing on the device, that the first movement ran from the origin (top-left) straight across the
screen to the first drawing point. Wanted: travel along the edges to the spot nearest the start before going in, and
a start close to the edge.

"Along the edges" is the border of the picture's area, the margin's line (SOT-DRAW-002 keeps the stylus off the
screen's edges, where it scrapes and misses steps); with margin 0 it is the area's edge.

## Implementation

- `core/drawing/planner.cpp`:
  - The way in: after entering the area at its corner, the path walks along the canvas border (clockwise, or
    anticlockwise when shorter) to the border point nearest the first stroke's start, then joins it.
    Helpers: `borderPosition`, `borderWalkLength`, `nearestBorderPoint`, `borderWalk`.
  - The first stroke of an unordered set (stored greedy index and in-memory `orderStrokes`) is the one with the best
    way in: `entryCost` = distance to the nearest border point + walk / 10.
  - A closed first stroke (an outline) is turned to start at its point with the best way in
    (`startClosedStrokeNearBorder`).
  - The walk counts in the connector length. Ordered and generated sets (raster, crosshatch, connected) keep their
    order; their first stroke is reached along the border too.
- `core/drawing/planner.h`: header comment.

## Tests

- New `drawing_the_way_in_walks_the_border_to_the_stroke_nearest_it` (unit), covering:
  - an unordered set: the stroke at the right edge is drawn first, reached along the top and down the right;
  - a closed outline turned to its bottom-left corner, reached down the left edge;
  - an ordered set keeping its order;
  - a stroke on the border, where the walk ends on it;
  - with a margin, the walk on the margin's line, with every point inside it.
- Image regression references updated on purpose (`SOT_UPDATE_REFERENCES=1`), 52 of 81 rows:
  - every converted CRC is unchanged; only the paths changed;
  - path length: median +0.03 %, from -1.9 % to +24.4 %; the largest is the Logo profile on the portrait, where the
    walk along the left and bottom edge replaces a diagonal across the face;
  - before/after of `portrait__logo` reviewed.
- t2 run 20261205T111435-4177802: PASS. `sim_kiosk_tapping_the_picture_cycles_the_looks` FLAKY: it passed when
  re-run alone. This is EXPECTED / PRE-EXISTING; it was flaky in earlier runs as well (WORK-000071).
- `pio run`: SUCCESS.

## Regression impact and documentation

- Every newly converted drawing starts differently. Jobs saved before keep their path; the job format and its
  validation are unchanged (the walk lies on the margin's line, inside the allowed area).
- The time estimate grows by the walk, typically under 1 %.
- `docs/IMAGE_PROCESSING.md`: section 1 and planning steps 1, 2, 4 and 6 (also the margin scaling, which the steps had
  not described), and the connector length.
- `docs/requirements/sketch_o_tron.md` SOT-DRAW-002: extended with the way in, and the new test named.

## Traceability

REQ-CHAT-20261205-009 -> SOT-DRAW-002 -> WORK-000073 -> evidence (pending)

## Transitions

- 2026-12-05T16:14:26.535134+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T16:16:13.366602+00:00 active -> completed by agent-dev-20261205003406-502352
