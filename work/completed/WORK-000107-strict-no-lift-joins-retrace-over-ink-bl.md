# WORK-000107: Strict no-lift joins: retrace over ink, blank paper only between disconnected parts, counted, no memory fallback

**Test-Run:** 20261206T022403-3726243
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-so-the-device-cannot-lift-and--req-chat-20261206-001.md
**Requirements:** SOT-DRAW-002, SOT-IMG-007, SOT-STO-003
**Decision:** ADR-000220
**Evidence:** VER-000112
**Test-Suites:** sot_unit, sot_image_regression

## Scope

The owner's no-lift rule made strict (REQ-CHAT-20261206-001, ADR-000220):
- where ink connects (drawn before or still to come) the stylus goes back over it to a common point; odd ends are paired only by retracing;
- blank paper is crossed only between parts no ink connects, by the shortest bridges, and is counted;
- no memory fallback relaxes it: the straight-join fallback of REQ-CHAT-20261205-017 is replaced by splitting, then a refusal with a message;
- it applies to Lines, Pattern, Crosshatch, vector drawings and the gallery's SVG line drawings (tools/vectorize).

## Implementation

- `core/drawing/line_route.{h,cpp}`: the tile router:
  - strokes cut at contacts;
  - parts up to 12 units apart joined at their closest points (gaps, counted);
  - minimum spanning tree bridges over ink or straight and counted;
  - odd nodes paired by retrace only (nearest, then however far);
  - the way in from the tile before over ink or a counted bridge;
  - `InkPath` ways exact on the ink map (coarse windows refined step by step; the same-coarse-cell shortcut removed);
  - `inkWay()`, `markInkLine()`, `blankPaper()` for the planner;
  - a sink overload of `routeLineDrawing()`;
  - stroke buffers charged to the budget;
  - new stats: bridges, bridgeLength, retracedLength, contacts, gaps.
- `core/drawing/planner.{h,cpp}`:
  - InkGrid removed;
  - unordered Shortest sets routed by `routeLineDrawing()`;
  - ordered-set and between-set joins over a shared ink map (`inkWay()`) or counted straight bridges;
  - `noRoomToJoin()` refusal instead of a straight fallback;
  - `PlanOptions::routeMemoryBytes`;
  - `PathStats::blankLength` and `bridges`.
- `core/drawing/styles.cpp`: Crosshatch and Sketch hatch sets unordered (routed).
- `core/application/pipeline.cpp`:
  - the planner gets the work memory as route memory;
  - the line drawing's route gets its own ink map of the strokes on cells of about 2 units (the picture's map is given back first) and `gapReach` 12 units;
  - its blank paper is added to the path's figures.
- `tools/vectorize/vectorize.py`: the same strict route (contacts cut, MST bridges counted, retrace-only pairing, collinear points dropped), `--reroute`; `examples/gallery/svg/*.svg` and `measures.tsv` made again.

## Tests

- New: `tests/unit/test_join_rule.cpp`:
  - `join_rule_blank_paper_of_every_look_is_measured` measures blank paper independently of the router. Every look and SVG converts under `ResourceLimits::embedded()`, every point stays inside the margin, and the measured blank stays within the count + 1 % of the path. With `SOT_JOIN_REPORT` it runs the whole set;
  - `join_rule_a_connected_drawing_crosses_no_blank_paper`;
  - `join_rule_disconnected_parts_are_joined_by_the_shortest_counted_bridge`.
- Updated:
  - `tests/unit/test_line_route.cpp`: `line_route_tile_goes_back_over_ink_and_crosses_blank_paper_only_on_its_bridges`, and coverage measured on segments;
  - `tests/unit/test_drawing.cpp`: the way in, the outline start, the ordered bracket over ink;
  - `tests/unit/test_svg.cpp`: first visits measured on segments, the spill test with the device's work memory.
- `tests/image_regression/reference.tsv` and 49 reference PNGs regenerated (paths only; every converted CRC unchanged).

## Regression impact and documentation

- Every planned path of an unordered set changed. Paths are longer where they go back (Lines +42 % at Tier 1), and drawing times rise accordingly.
- Documentation:
  - `docs/requirements/sketch_o_tron.md`: SOT-DRAW-002 and SOT-IMG-007 extended, and SOT-STO-003's fallback clause removed;
  - `docs/IMAGE_PROCESSING.md` section 8;
  - `docs/KNOWN_LIMITATIONS.md`;
  - ADR-000220.

## Traceability

REQ-CHAT-20261206-001 -> SOT-DRAW-002, SOT-IMG-007, SOT-STO-003 (ADR-000220) -> WORK-000107 -> VER-000112

## Transitions

- 2026-12-06T06:54:17.384031+00:00 created in active by agent-dev-20261206000835-7a5092
- 2026-12-06T07:28:22.941046+00:00 active -> completed by agent-dev-20261206000835-7a5092
