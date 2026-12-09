# WORK-000141: A split outline is the unsplit line: minimum length and simplification by the chain, Sketch's irregularity by the line

**Test-Run:** 20261208T223610-3722915
**Status:** completed
**Type:** bugfix
**Request:** requests/processing/2026-12-06-two-outline-styles-of-the-full-req-chat-20261206-018.md
**Requirements:** SOT-DRAW-001, SOT-STO-003
**Evidence:** VER-000155
**Test-Suites:** sot_unit, sot_image_regression, sot_integration, sot_firmware

## Scope

Intent (REQ-CHAT-20261206-018, BUG; the owner chose option C of WORK-000134 on 2026-12-08, of which
this is the code part): under the device's limits two outline defects made a drawing depend on
the working memory.

1. `traceOutlines()` applied `contour_min_length` and the simplification to each piece of a
   chain that was too long for one stroke: a last piece shorter than the minimum length was
   dropped, and each piece was simplified between its own ends (measured in WORK-000134: 4.9 of
   758.5 pixels missing, Line Art on Mountains at 6,144 bytes).
2. `roughenStrokes()` seeded Sketch's irregularity by the stroke's number, so one chain more in
   pieces changed every stroke after it.

Expected: a split outline is the unsplit line, and the wobble does not depend on the splitting.
Limits set for the fix: no whole-chain copy under `ResourceLimits::embedded()`; nothing changes
at unlimited memory (the regression references stay byte for byte); `core/` stays portable and
there is one implementation.

Not in scope: SOT-IMG-004's wording and the other points of WORK-000134 (REQ-CHAT-20261206-015);
the planner (how it routes and simplifies the strokes it is given).

## What is guaranteed now, and what is not

Guaranteed, at every stroke length the working memory allows, and tested on the host:

- The strokes `traceOutlines()` stores, each run of strokes that continue one another put end
  to end, are **point for point** the strokes it stores without a limit: the same lines in the
  same order and direction, no piece dropped, no point moved, none added. The minimum length and
  the simplification are decided for the whole chain.
- Sketch draws the **same line segments, coordinate for coordinate**, whatever pieces an outline
  came in: the irregularity is seeded by the line's number and the pass and goes on from piece to
  piece.
- No stroke is longer than the working memory's stroke (`workBudget / 96`, 64..4096 points),
  for outlines and for roughened lines.
- A chain too long to hold is never held: tracing one chain of 4,608 pixels in strokes of 64
  points takes 1.3 KB beside the mask's working copy, where tracing it without a limit takes
  108 KB (host heap accounting).

Not guaranteed:

- **How many strokes a line comes in.** It follows the working memory, and with it the path the
  planner makes: the planner takes the strokes as they come (a stroke end is a node of its route;
  what it draws is simplified record by record), so the order and direction the pieces are drawn
  in, the joins, and the points the planner's own simplification keeps can differ. The lines the
  path follows are the same; the path is not promised to be. That is the planner's part and
  belongs to SOT-IMG-004 (REQ-CHAT-20261206-015).
- **The time on the device.** A chain too long to hold is gone over in the mask several times
  instead of being copied. On the host that is about twice the tracing of the same chain held in
  memory (0.8 ms against 0.4 ms for 4,600 pixels; piece by piece, as before, it took 0.1 ms); on
  the nine regression pictures 0.6 to 1.9 times the time before, 3.2 times in one case
  (`evidence/VER-000155/timing.txt`). Nothing was measured on the board. INFERENCE: tens of milliseconds
  there for a chain of a few thousand pixels. The simplification's worst case is quadratic in the
  chain's length, as it is in memory; the platform is let breathe every 4,096 steps and the
  conversion can be cancelled.
- **Bit-identical arithmetic on the device** is by construction, not by measurement: both ways of
  simplifying call one function that is never inlined (`segDist`), and the comparison of the two
  ran on the host only.

## Implementation

- `core/drawing/styles.cpp`
  - `traceChains()`: a traced pixel no longer becomes 255 but holds the step to the next pixel
    of its chain (1 + direction, 9 at the chain's end). The walk itself is unchanged, so the
    chains and their order do not depend on the stroke length. A chain of at most
    `maxPoints` points is handed over as a stroke exactly as before; a longer one is not held as
    points at all: its first and last pixel are handed over (`ChainCursor`).
  - `storeLongChain()` (new): for a chain kept in the mask, the same minimum-length test (the
    same sum in the same order, stopped once it has reached the minimum) and the same
    Ramer-Douglas-Peucker decisions as `simplifyStroke()` (the same distances compared in the
    same order; a kept point is a bit in the mask's pixel instead of a byte in an array), worked
    from the first point on so that the kept points come out in order and need no stack. The line
    is stored in strokes of at most `cap` points that share their end points.
  - `traceOutlines()`: uses both; takes an optional `Progress` (cancellation, and the
    platform's other tasks) for the long chains.
  - `roughenStrokes()`: the random sequences are kept per pass for the line, a stroke that begins
    on the point the stroke before ended on continues the line (its first point is the displaced
    point already drawn), lines are numbered instead of strokes; a roughened line of more than
    `maxStrokePoints` points is stored in pieces. With no stroke continuing another, the seeds
    and the points are the ones of before (the references are unchanged).
  - `segDist()`: `SOT_NOINLINE`, so both simplifications run one compiled copy of it.
    `storeLongChain()` is `SOT_NOINLINE` too, so that a chain that fits a stroke is stored from
    `traceOutlines()`'s frame as before.
  - `generateStrokes()`: passes `progress` and the stroke length on.
- `core/drawing/styles.h`: the two functions' contracts, and their new last parameters
  (defaults: no limit, no progress).

## Tests

- `tests/unit/test_memory.cpp`
  - `memory_long_outlines_are_split_and_lose_nothing`, extended from its one setting to four
    masks (one chain of 2,373 pixels, the edges of a photograph, the boundary of a disc, random
    marks) x simplification 0, 0.3, 0.8, 2 and 5 pixels x minimum length 2, 6, 20 and 60 x
    strokes of 8, 64, 125 and 256 points (the last three are 6,144, 12,000 and 24,576 bytes): the
    pieces put end to end are the unlimited strokes point for point, bit for bit; no stroke is
    longer than the limit. 320 comparisons, in 200 a chain was longer than a stroke, in 89 a line
    came in pieces.
  - `memory_outlines_are_the_same_lines_at_every_working_memory_in_more_or_fewer_strokes` (new):
    `generateStrokes()` under `ResourceLimits::embedded()` at 6,144, 12,000, 24,576 and 48,000
    bytes against unlimited; Outline of a Contour and of a Threshold image and Outline + shading;
    three pictures, three minimum lengths, three simplifications. The hatching of Outline +
    shading is compared stroke for stroke.
  - `memory_sketch_draws_the_same_segments_whether_or_not_an_outline_came_in_pieces` (new): the
    two functions directly (1, 2 and 3 passes; outlines whole and in pieces; roughened with and
    without a stroke limit) and the Sketch style under the device's limits at three memories.
  - `memory_an_outline_of_any_length_is_simplified_whole_without_being_held_in_memory` (new):
    the heap a long chain takes beside the mask, with the store on a file as on the device.
  - `memory_a_long_outline_can_be_cancelled_while_it_is_simplified` (new).
- `tests/unit/test_drawing.cpp`:
  `drawing_sketch_wobble_belongs_to_the_line_not_to_the_strokes_it_comes_in` (new): hand-made
  strokes, a line whole and in three pieces, the line after it unchanged.
- Before the change the same comparison failed (scratch probe, `evidence/VER-000155/probe-summary.txt`): of
  3,600 traces at a stroke limit 2,243 were not the unlimited strokes, and 348 of 540 roughenings
  did not draw the unlimited segments; after it 0 and 0, and the 690 unlimited results are byte
  for byte the ones of before.
- The scripts/run_tests.py run is linked as **Test-Run:** (t2, PASS, on the final code; an earlier
  PASS run on the code before `storeLongChain()` had its own frame is kept in the evidence, not
  linked). The t2 browser group runs the shared tree's simulator: the browser test was also run
  by hand against this request's simulator (40 PASS; it has no run id).

## Regression impact and documentation

- Unlimited memory (desktop, the regression suite): no chain is longer than a stroke, so the old
  path runs unchanged. `tests/image_regression/reference.tsv` and `reference/` are untouched and
  `regression_results_match_the_stored_references` passes.
- Device limits: outline drawings (Outline, Sketch, Outline + shading: profiles Line Art, Logo,
  Landscape, Crosshatched Sketch; none of the three looks of the simple mode) can change where a
  chain was longer than a stroke: pieces that were dropped are drawn, and the line is the
  unlimited one. A long line now comes in fewer strokes than before (the limit counts simplified
  points). Sketch drawings at such a memory get the unlimited wobble.
- `traceOutlines()` and `roughenStrokes()` have one more optional parameter each; no caller
  outside `core/drawing/styles.cpp` and the tests.
- Documentation: `docs/IMAGE_PROCESSING.md` (section 7 Outline and Sketch; section 11, where the
  strokes go and what the working memory changes); `docs/requirements/sketch_o_tron.md`
  (SOT-DRAW-001 extended; one test added to SOT-STO-003's list); `docs/KNOWN_LIMITATIONS.md`
  (what still follows the memory for an outline). In the Sketch paragraph the shading set was
  described as ordered; the code has routed it as an unordered set since REQ-CHAT-20261206-001,
  and the paragraph now says so.
- Firmware: built by the t2 group `sot_firmware/build` in a private tree
  (`PLATFORMIO_BUILD_DIR`); `firmware.bin` is 1,248 bytes larger (2,214,048 bytes). Read in the image
  on the host: `segDist` is one function with two callers (`simplifyStroke`, `storeLongChain`);
  stack frames: `traceOutlines` 272 bytes as before (`storeLongChain` has a frame of its own, 208
  bytes, only while a long chain is stored: inlined it had made `traceOutlines` 416),
  `roughenStrokes` 512 bytes where it was 400 (the passes' random sequences are kept for the
  line). None of the three looks of the simple mode calls either function.
- **Nothing ran on the board**: no conversion, no timing, no stack figure
  (`sot-process: stack never used`) for an outline style with this change.

## Traceability

REQ-CHAT-20261206-018 -> SOT-DRAW-001 (extended), SOT-STO-003 (one test added to its list) -> WORK-000141 -> VER-000155 (PASS; test run 20261208T223610-3722915)

## Transitions

- 2026-12-09T03:08:09.180863+00:00 created in active by agent-dev-20261208220228-f79888
- 2026-12-09T03:41:57.417662+00:00 active -> completed by agent-dev-20261208220228-f79888
