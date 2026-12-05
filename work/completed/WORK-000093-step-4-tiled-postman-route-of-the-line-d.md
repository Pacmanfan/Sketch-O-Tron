# WORK-000093: Step 4: tiled postman route of the line drawing into an ordered stroke IR

**Test-Run:** 20261205T165120-1130177
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-IMG-007
**Evidence:** VER-000095

## Scope

Step 4 of ADR-000215's plan (report section 9): stage D, the tiled postman route that orders the line drawing's unordered strokes (stroke IR) into one line in the working frame, written as an ordered stroke IR. Not yet used by a look (step 5 wires it).

## Implementation

- `core/drawing/line_route.h/.cpp` (new): `routeLineDrawing` (tiles found on counting grids by reading the IR's heads, regions first when the tile list would not fit an eighth of the memory; tiles nearest first; strokes gathered by offset; a tile that does not fit the route's memory routed in two parts), `routeLineTile` (one tile: ends merged within 1 px, Borůvka joins over 12 nearest = the prototype's Kruskal, groups loop, odd pairing with per-node candidates made again when needed = the prototype's sorted list, open pair / way in, retraces, Hierholzer walk), `lineRouteMemory`. All work arrays are taken from a counted budget.
- `core/drawing/stroke_store.h/.cpp`: `Reader::loadAt(offset)` and `Reader::rewind()` (random access by offset, a new pass over the heads).
- `core/drawing/line_drawing.h/.cpp`: `InkMap::paper` for double coordinates (the route's node positions); `lineDrawingStrokes` records the working frame in the IR header (the route needs it).

## Tests

- `tests/unit/test_line_route.cpp` (new): `line_route_tile_matches_the_prototype` (3 tiles of 654 / 200 / 354 strokes, per 4 and 2, with and without a way in: nodes, parts, odd nodes, retraced and total edges equal, and the line point for point: 2008 / 849 / 824 points), `line_route_draws_every_stroke_once_in_one_line_in_the_frame` (portrait, geometric, fine_texture at tiers 2 and 5: every stroke segment in the line, records contiguous, every point in the frame, two runs identical), `line_route_memory_stays_within_the_tier` (9 regression pictures x 5 tiers under a heap cap of the tier's need less the ink map: peaks with the ink map 44,606 / 30,182 / 19,031 / 12,863 / 6,380 B), `line_route_cancel_and_empty_sets`.
- `tests/unit/line_route/make_fixtures.py` + `fixtures.txt` (new): the prototype's route_postman on the strokes of tests/unit/line_drawing/fixtures.txt (rounded to 1/8 px), with its library-dependent orders fixed and node positions in single precision.
- t2 linked below as **Test-Run:**; `pio run -e cyd-i2c100`.

## Regression impact and documentation

- Nothing uses the route yet. `lineDrawingStrokes` now writes the frame into the IR header (no effect on other stores). The reader additions do not change reading.
- Deviations from the prototype, documented: the tile split works on counting grids (not exact medians; no list of midpoints), tile centres from the grid, regions first for many strokes, node positions in single precision. One tile equals the prototype's (with its open orders fixed).
- Documentation: `docs/IMAGE_PROCESSING.md` section 6 (stage D); SOT-IMG-007 extended (`line_route_*`).

## Traceability

REQ-CHAT-20261205-017 -> SOT-IMG-007 -> WORK-000093 -> evidence (pending)

## Transitions

- 2026-12-05T21:50:42.835849+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-05T21:53:05.291323+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
