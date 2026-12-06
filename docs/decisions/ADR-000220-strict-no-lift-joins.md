# ADR-000220: Strict no-lift joins: every unordered set is one route that goes back over its own lines, blank paper only between parts no ink connects, counted, never relaxed for memory

**Status:** ACCEPTED
**Date:** 2026-12-06
**Type:** architecture (path planning: joins)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-DRAW-002, SOT-IMG-007 (extended), SOT-STO-003 (its straight-join fallback removed)
**Request:** REQ-CHAT-20261206-001
**Amends:** ADR-000215 (the route's pairing), ADR-000218 (the fallback "straight joins when the join routing has no memory")
**Amended by:** ADR-000221 (REQ-CRASH-20261206-001): a tile that does not fit is halved in a loop, not by recursion (on the board the recursion overflowed the conversion task's stack in Crosshatch), without sort keys (their memory refused Celtic Knot), and each stroke is read about once

## Context

* The owner: "the device cannot 'lift' and stop drawing - so it is important
  that the algorithm retrace it's steps to a common point before moving in
  another direction - we need to preserve not drawing in areas that have not
  been drawn in already."
* Before this decision a join could still draw a new line over blank paper
  where ink connected its ends:
  * the line drawing's route (ADR-000215) paired odd stroke ends by a
    retrace *or a straight join*, whichever cost less, and joined parts by
    straight joins between stroke ends;
  * the planner ordered other unordered sets greedily and routed a join
    along ink only when that was "clearly less visible" (InkGrid, a coarse
    48 x 36 grid, REQ-CHAT-20261205-010);
  * when the grid's memory could not be had, every join was straight
    (ADR-000218).
* Measured before the change on the owner's machine (559 x 388 units, margin
  20) under the device's limits (`join_rule_blank_paper_of_every_look_is_measured`,
  nine regression pictures): 6,467 units of new line on blank paper in Lines
  at Tier 1, 10,536 at Tier 5, 42,448 in Crosshatch, 5,546 for the vector
  gallery.
* Constraints: about 157 KB of heap (87 KB with Wi-Fi), the line drawing's
  tiers (44 / 31 / 19 / 13 / 7 KB), `core/` portable, one implementation for
  the device, the simulator and the tools (SOT-UI-009), every path inside the
  margin.

## Decision

1. **One router for every unordered set.** The planner draws an unordered set
   with Shortest joins (Lines, the hatching of Crosshatch, Pattern and the
   other styles, the shapes of an SVG the planner orders) through
   `routeLineDrawing()`, the router of the Lines look, instead of the greedy
   order and InkGrid (removed). The route's records go to the path as
   written.
2. **The route never pairs ends by a new line.** In a tile:
   * strokes are cut where they touch another (1 px): the graph is connected
     wherever the strokes are;
   * parts up to 12 drawing units apart are joined across the gap at their
     closest points (passes of 3 px, then 1.5 times more): the shortest
     bridge between them;
   * the rest are joined by a minimum spanning tree of bridges costed by the
     blank paper they cross; a bridge goes over the ink map's inked cells when
     they connect its ends;
   * odd nodes are paired only by Dijkstra retraces over the graph, nearest
     first, then however far;
   * the Euler walk is the line, and the way in from the tile before goes over
     ink or is a counted bridge.
3. **A way over ink stays on ink.** The search over the ink map (`InkPath`,
   now also `inkWay()`) returns a way only when every segment of it lies on
   inked cells: a coarse window only guides it, and each step is found on the
   map's own cells. The map is of the strokes (not of the picture's dark
   pixels). For the line drawing it is on cells of about 2 drawing units,
   taken from the tier's memory. For the planner's sets it is kept within
   `min(8 KB, memory / 4)`.
4. **Joins outside a route** (an ordered set whose strokes do not continue one
   another, joins between sets) go over one shared ink map of every stroke and
   of everything drawn when ink connects their ends; otherwise they are
   straight bridges, counted.
5. **Counted.** `PathStats::blankLength` and `PathStats::bridges` (and
   `LineRouteStats::paper`, `bridges`, `gaps` for the line drawing) count every
   crossing of blank paper; the pipeline adds the line drawing's route to the
   path's figures.
6. **Never relaxed for memory.** A tile that does not fit its memory is routed
   in halves (in a loop, ADR-000221). A set whose route or ink path cannot have its memory refuses the
   conversion: "The drawing's lines cannot be joined without crossing blank
   paper in the memory free now; lower the detail or try again with fewer apps
   running". There is no straight fallback. The planner gives the route the
   work memory free (`PlanOptions::routeMemoryBytes`).
7. **The gallery's SVG line drawings** (`tools/vectorize/vectorize.py`) use the
   same rule on the PC: contacts cut, minimum spanning tree bridges counted,
   odd ends paired only by retraces. The 24 pictures were made again with their
   chosen parameters (`--reroute`).

## Consequences

* Measured after the change, same set (blank paper, before → after; path
  length; drawing time):
  * Lines Tier 1: 6,467 → 2,808 units, +42 % length, 142 → 207 minutes;
  * Lines Tier 5: 10,536 → 9,098 units, +27 % length, 205 → 258 minutes;
  * Crosshatch: 42,448 → 2,943 units, +3 % length, 78 → 94 minutes;
  * vector gallery: 5,546 → 1,467 units, -4 % length;
  * Pattern: 0 → 0;
  * the 24 SVG line drawings: 4,382 → 1,005 units, 367 → 542 minutes, mean
    accuracy 94.6 → 94.3.

  What is left is counted: measured blank paper exceeds the count by at most
  0.9 % of a path (the test's bound is 1 %).
* Memory: the line drawing's route stays within its tier: at most 44,426 of
  45,056 B at Tier 1, 6,633 of 7,168 B at Tier 5. The memory tests on the
  model of the device heap pass for every look in any order, with and without
  the access point. The longest path measured is 32,450 points (Lines Tier 5,
  fine texture), within `maxPathPoints` (400,000), which the planner enforces.
* Drawings take longer (lines are drawn twice where the route goes back) and
  the SVG files are about twice as large (7.4 MB for the 24 instead of
  3.6 MB).
* Of the image-regression references, 49 path references changed and no
  converted image.
* Still open (`docs/KNOWN_LIMITATIONS.md`):
  * parts more than 12 units apart are bridged between stroke ends and
    contacts, not at their closest points;
  * a way over ink can run up to one ink-map cell beside the strokes;
  * the Artistic connect keeps its curves.

## Rejected

* **Keeping straight joins when they are short or "clearly" cheaper**: the
  owner's rule has no threshold.
* **A straight fallback when memory is short** (ADR-000218's): it relaxes the
  rule exactly when the device is busiest; a refusal with a message is
  honest, and the route splits tiles before it gets there.
* **The picture's dark pixels as the ink map**: they include areas no stroke
  draws, so a way "over ink" could cross paper that stays blank.
* **Coarse-cell ways without refinement**: their steps cut corners across
  blank paper (up to 30 px measured), which the count did not see.
* **Bridges at the closest points for every distance**: comparing every pair
  of strokes of different parts costs time and memory on large tiles. Up to
  12 units it gave the best totals; beyond that, hatching is better joined
  between ends over the other layer's ink.
