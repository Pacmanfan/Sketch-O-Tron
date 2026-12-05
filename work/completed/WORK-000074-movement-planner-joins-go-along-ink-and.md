# WORK-000074: Movement planner: joins go along ink and the border instead of across open paper

**Test-Run:** 20261205T113537-108236

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-adding-to-this-i-think-some-so-req-chat-20261205-010.md
**Requirements:** SOT-DRAW-002
**Evidence:** VER-000076

## Scope

Movement planner: joins go along ink and the border instead of across open paper

Owner, after REQ-CHAT-20261205-009: "some sort of 'movement planner' that would help avoid drawing across an image ...
would prefer to draw across edges when moving from one point to another in a drawing". The joins between strokes
inside a drawing should go along lines (drawn, or still to be drawn) and the border, not across open paper.

## Implementation

- `core/drawing/planner.cpp`, `InkGrid`:
  - A coarse grid (at most 48 x 36 cells) marks where ink is: every stroke of the stored and in-memory sets before
    the first point (ink still to come), then every drawn segment. The border cells count as ink.
  - Each inked cell keeps one point of its line.
  - `route()`: an A* search (8 neighbours) where blank cells cost 5 times as much. The route passes through the
    cells' ink points.
  - A route replaces the straight join only when its seen cost is at most 60 % of the straight line's and it is at
    most 4 times as long.
  - Joins shorter than 1.5 cells, joins crossing less than about a cell of paper, the way in, and Artistic joins are
    left alone.
- Ordering: with Shortest joins, the greedy order (stored and in-memory sets) chooses by the join's seen cost
  (`joinCost`, pruned by distance). In-memory sets are now ordered one stroke at a time, like stored sets, so both
  give the same path.
- Memory:
  - The grid is made only when routing is on (`PlanOptions::routeJoins`, default on, Shortest joins) and the drawing
    has a set that is not generated.
  - Points are packed into 32 bits; the search tables are made on first use.
  - 7 KB for the grid, 12 KB while searching, 26 KB at most.
- `core/drawing/planner.h`: `PlanOptions::routeJoins`.

## Tests

- New `drawing_joins_go_along_ink_instead_of_across_open_paper`:
  - a bracket whose straight join crosses its open middle; routed, every point and every segment's midpoint lies on
    the bracket;
  - the route is counted as a join;
  - Artistic joins keep their curve.
- `drawing_artistic_connections_add_curved_joins` compares against straight joins (`routeJoins = false`).
- `memory_every_style_at_its_densest_converts_within_the_device_heap` and
  `memory_stored_strokes_are_ordered_like_in_memory_and_in_batches` failed with the first version and pass now:
  - the connected style ran out of the heap budget, fixed by not routing generated-only drawings and by packing;
  - in-memory and stored ordering differed, fixed by incremental in-memory ordering.
- Image regression references updated on purpose, 19 of 81 rows (Portrait, Line Art and Logo profiles):
  - converted CRCs unchanged;
  - drawing time: Portrait (crosshatch) +9.9 % mean (+0.9 to +29.4), Line Art +4.1 % (to +10.2), Logo +2.6 %
    (to +7.0);
  - before/after reviewed: the crosshatched logo keeps its white shapes clear (before, the joins filled them); the
    line drawing loses its long joins across blank paper.
- Gallery (sot-art-lab, 39 pictures, the owner's machine):
  - crosshatch: score +2.5 points, ink match 0.791 to 0.811 (26 better, 4 worse), time +4.9 %;
  - line art: score +0.3, ink match 0.623 to 0.620 (13 better, 16 worse: coarse routes can run beside a line),
    time +2.0 %; on the F-1 jet the long diagonals across the wings and body are gone (rendered and reviewed);
  - the other looks are unchanged: raster, dithers and the connected path are generated, and sketch and outline +
    shading use Artistic joins.

## Regression impact and documentation

- Newly converted drawings with Shortest joins change; saved jobs keep their path; the job format is unchanged.
- Processing on the device:
  - routing costs about 7 to 26 KB during planning (the device heap test passes);
  - one A* search per join that crosses open paper.
- Drawing time: up to +29 % on crosshatched pictures, typically a few %.
- Documentation:
  - `docs/IMAGE_PROCESSING.md`: sections 1 and 8 (ordering, step 5 routing, connector length) and 13 (limitations);
  - `docs/requirements/sketch_o_tron.md`: SOT-DRAW-002 extended, test named.

## Traceability

REQ-CHAT-20261205-010 -> SOT-DRAW-002 -> WORK-000074 -> evidence (pending)

## Transitions

- 2026-12-05T16:28:46.320952+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T16:36:34.346578+00:00 active -> completed by agent-dev-20261205003406-502352
