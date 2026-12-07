# WORK-000134: SOT-IMG-004 and the working memory: what the code and the tests show; stopped before the wording, a decision is needed

**Status:** needs-review
**Type:** documentation
**Request:** requests/processing/2026-12-06-requirement-sot-img-004-says-i-req-chat-20261206-015.md
**Requirements:** SOT-IMG-004
**Evidence:** VER-000142

## Scope

SOT-IMG-004 says "Identical image and settings always give identical
results". The request wants it to state what is guaranteed and what is not
when the working memory differs, each claim checked against the code and an
existing test, and `docs/IMAGE_PROCESSING.md` and
`docs/KNOWN_LIMITATIONS.md` in agreement with it. Documents only.

**Stopped before any document was changed.** The check found places where
the code does not do what the documents already promise (below, "Where the
code and the documents disagree"). The coordinator's condition for this
request is to stop and report in that case and not to word around it. No
requirement, no document, no code and no test is changed by this work; it
holds the findings and the decision that is needed.

## What was checked, and how

Against the committed code (HEAD 8fb05dd, a clean worktree; the shared tree
held other requests' uncommitted changes under `core/`), the existing tests,
and a scratch test file that is not part of the sources
(`evidence/VER-000142/tools/test_req015_lab.cpp`): the three looks and the ten
built-in profiles on six pictures (160 pixels: a synthetic photo, two
built-in pictures, three regression pictures) through
`runConversionPipeline()` with the device's limits
(`ResourceLimits::embedded()`) and the working memory fixed at unlimited,
96,000, 48,000, 32,000, 24,576, 20,000, 12,000 and 6,144 bytes; the strokes
of the styles through `generateStrokes()` at the same memories. Host only.
No board. On the device the working memory is not a setting: it is the free
heap less a 20 KB reserve (and the network's share), at most the largest
free block, at least 6 KB, asked again each time a stage needs it
(`core/application/app.cpp`, `limits.workMemory`).

Where the working memory enters (`ResourceLimits::workBudget()`, four
places, read in the code):

| Place | What it sizes | Reported to the user |
|---|---|---|
| `core/image/convert.cpp` (stipple) | the most stipple points: `work * 3 / 4 / 20`, at least 200 | yes, a note ("Stippling was limited to … of … points") |
| `core/drawing/styles.cpp` `generateStrokes()` | `strokeCap` = `work / 96` within 64..4,096 points: a longer outline chain is handed on in pieces; `bandPoints` = `work / 2 / 8`, at least 256: a connected path is ordered band by band | no |
| `core/application/pipeline.cpp` `lineDrawingSet()` | the line drawing's tier (with the arena's free room and, with a scratch store, the canvas's) | yes below Tier 1, a note ("Less detail: … tier N of 5"); refused below Tier 5's need |
| `core/application/pipeline.cpp` `planStage()` to `core/drawing/planner.cpp` | `routeMemoryBytes` = `work`: the route's own memory (a tile that does not fit is routed in parts), its tiles (`tileCap` = `memory / 64` within 32..1,024 stroke ends), the ink map's cell (`inkCellFor`: the map within 8 KB and a quarter of the memory, cells of 1 to 16 pixels), the search of a join over ink (`wayCells` = `memory / 24` within 256..4,096). `orderBatch` = `work / 2 / sizeof(StrokeInfo)`, at least 32, is used only where a set is ordered greedily: Artistic joins, or routing off | no |

Apart from the working memory, the free heap below `lowMemoryThreshold`
(110 KiB) lowers the working width to 112 pixels, with a note
(`Application::lowerWorkingWidth`), and free storage bounds the path.

## Verified

OBSERVED FACT (scratch runs; `lab-summary.txt`, `lab.log`,
`crosshatch-by-memory.txt`):

1. **The same image, settings, limits and working memory give the same
   result.** 612 pipeline runs (13 looks and profiles x 6 pictures x 8
   memories, less the 12 a line drawing is refused in at 6,144 bytes) were
   each made twice: 0 pairs differ.
   Existing tests: `regression_identical_settings_give_identical_results`
   (every built-in profile on the nine regression pictures, twice, the path
   compared; desktop limits: working memory unlimited), `regression_results_match_the_stored_references`,
   `image_conversion_is_reproducible_for_every_algorithm` (the conversion
   only, desktop limits),
   `svg_pipeline_on_the_device_limits_spills_and_draws_the_same` (an SVG:
   the same path on the desktop's limits and the device's when the working
   memory is the same; its comment: "the route's tiles depend on it"). No
   existing test runs a picture twice at a fixed working memory under the
   device's limits; the scratch runs did.
2. **The converted image does not depend on the working memory** (one CRC
   per combination over the eight memories, all 66 picture and profile
   pairs that convert an image), with one exception by the code that the
   built-in profiles do not exercise: stipple, whose number of points
   follows the memory and is reported
   (`memory_stippling_is_the_same_with_the_compact_grid_and_reports_a_reduction`).
3. **Pattern (Bayer, Raster style) and the other raster profiles
   (Photograph, High Contrast, Fine Detail) do not depend on the working
   memory at all**: strokes and path identical at every memory on every
   picture. By the code: a raster set is generated and ordered, drawn as
   written, and has no ink map and no route. The existing test
   `join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`
   prints the same points and length for Pattern at 24, 13 and 6 KB on four
   gallery pictures (it does not assert it). The board's two firmware
   images agree (`docs/audits/memory-pipeline-audit.md` 16.10).
4. **Crosshatch: the strokes are the same set, stroke for stroke**, at
   every memory (one CRC of the set and of its points per picture, the
   look and the Portrait profile; `crosshatch()` takes no limit). **The
   path is not**: 5 to 7 different paths in 8 memories on five of six
   pictures (2 on the sixth). Against unlimited memory: movements -1 % to
   +21 %, length -3 % to +4 %, estimated drawing time -2 % to +4 %; the **blank paper the
   joins cross: 2.2 to 6.7 times** from the least to the most on five of
   six pictures (for example 120 units at unlimited and 96,000 bytes, 241
   at 48,000, 343 at 24,576, 809 at 12,000, 491 at 6,144; bridges 15 to
   50). The existing little-memory test prints the same picture by its own
   measure (blank paper beside the strokes, not the route's count), 24 KB /
   13 KB / 6 KB: Pagoda 148 / 354 / 601 units, Cat 84 / 166 / 343, Celtic
   Knot 597 / 715 / 1,384, F-1 Jet 384 / 384 / 588
   (`join-little-memory.log`). More memory is not always less blank paper
   or a shorter path.
   The cause, with the same strokes given to the route alone
   (`lab-route.log`): smaller tiles and a tile routed in more parts each
   add crossings (a synthetic photo: 143 units in one tile, 244 in tiles of
   96 ends, 361 in tiles of 32; 244 in 4 parts at 24,576 bytes, 470 in 22
   parts at 12,000); a coarser ink map counts less of it (95 units on
   2-pixel cells, 11 on 4-pixel cells, for the same route in one tile).
   `docs/KNOWN_LIMITATIONS.md` ("every extra part is another bridge") and
   ADR-000221 say that parts cost bridges; neither gives the size by
   memory.
5. **Lines (the line drawing): the tier follows the memory, and inside a
   tier the line is the same** at any memory (tiers 1, 3, 4 and 5, two to
   six memories each, six pictures: one path per tier; `opt.memoryBytes =
   lineRouteMemory(*tier, …)`, "the tier's, on every platform"). Another
   tier is another drawing (other strokes); below Tier 1 the note says so,
   below Tier 5's need the conversion is refused. Existing tests fix the
   tier through the working memory
   (`join_rule_blank_paper_of_every_look_is_measured`,
   `looks_lines_draws_the_picture_exactly_where_framing_centres_it`); none
   compares two memories inside one tier. A picture with an SVG of its own
   is routed like any unordered set (point 4 applies to it); not measured
   here.
6. **A connected path (Halftone Portrait): the same marks, another tour**
   when the marks do not fit one band (seen only at 6,144 bytes, on four of
   six pictures: the same points, other lines between them, the tour 0.7 %
   shorter to 0.1 % longer).
   `memory_connected_path_in_bands_visits_every_mark_once` asserts every
   mark once.

## Where the code and the documents disagree

`docs/IMAGE_PROCESSING.md` section 11 promises: "What the working memory
changes without a note is only how the work is divided (bands of a
connected path, batches of strokes, outline chains in pieces): the same
marks and lines are drawn, with somewhat longer joins between the pieces."
`docs/KNOWN_LIMITATIONS.md`: "Batches and bands cost some extra travel
between the pieces". The request asks for "the strokes drawn do not depend
on memory, only their order and the joins may".

OBSERVED FACT:

* **A. An outline in pieces is not exactly the same line** (the Outline,
  Sketch and Outline + shading styles of the full interface; profiles Line
  Art, Logo, Landscape, Crosshatched Sketch). `traceOutlines()` applies the
  minimum length and the simplification to each piece, not to the chain:
  the last piece of a split chain is dropped when it is shorter than
  `contour_min_length`, and each piece is simplified between its own ends.
  Measured (`lab-outline.log`, Line Art on Mountains, 6,144 bytes): 4.9 of
  758.5 pixels of outline missing with the profile's values (simplify 0.8
  pixel, minimum length 6); 5.0 missing with simplification off; with the
  minimum length at 2 the length is within 0.3 pixel and the line moves by
  the simplification only; with simplification off and the minimum length
  at 2 the pieces are the whole line exactly, which is the one case
  `memory_long_outlines_are_split_and_lose_nothing` tests. By the code a
  split chain can lose less than `contour_min_length` pixels (2 to 60,
  default 6) at each of its two ends, and its points move within the
  simplification tolerance. The comment on `traceChains()` says "the drawn
  line is the same".
* **B. Sketch draws another wobble.** `roughenStrokes()` seeds the
  irregularity of a stroke with the stroke's number, so one chain more in
  pieces changes every stroke after it (Landscape on a line picture: 27 to
  82 half-pixel cells of line elsewhere at 32,000 bytes and below). The
  amplitude is the setting's (`sketch_irregularity`, at most 1.6 pixels).
* **C. The joins are not only somewhat longer.** For a routed set (point 4)
  they cross several times more blank paper with less memory: new lines on
  the picture, which is what the owner's join rule is about (SOT-DRAW-002:
  "Blank paper is crossed only between parts no ink connects, as little as
  possible … No shortage of memory relaxes the rule"). The strokes, and so
  the parts no ink connects, are the same at every memory; the paper
  crossed is not. Whether SOT-DRAW-002 means that is the owner's to say;
  the documents that describe the route (section 8, KNOWN_LIMITATIONS,
  ADR-000221) do say that tiles and parts follow the memory and that a part
  costs a bridge.
* **D. "batches of strokes"** exist only where a set is ordered greedily
  (Artistic joins, or routing off). With Shortest joins, the default and
  every look, what follows the memory is the route's tiles, parts, ink map
  and search (the table above). `docs/KNOWN_LIMITATIONS.md` ("ordered in
  batches") describes the planner before REQ-CHAT-20261206-001.

A and B are small and concern the full interface's styles; C concerns
Crosshatch, one of the three looks. None of them is a crash or a refusal.

## Escalation 2026-12-06

Reason: the code contradicts what the documents already promise (A, B, D),
and the exception the owner was offered ("the order of strokes and the
joins … differ slightly") is narrower than what the code does (C). The
owner answered "ok" to "either the requirement gets an exception or the
planner gets fixed batch sizes" without choosing; the coordinator read that
as the exception. This work does not widen that reading on its own.

Evidence: `evidence/VER-000142/` (the scratch runs and the existing test's
output), the code places named above.

Options:

* (A) **The exception, worded as the code is.** SOT-IMG-004 guarantees
  identical results for identical image, settings, limits and working
  memory; states what never depends on the working memory (the converted
  image but for stipple; Pattern and the raster styles entirely; the
  strokes of Crosshatch; the line of Lines inside a tier); and names what
  may differ with it, without a bound where the code gives none: the order
  and direction of the strokes of a routed set and its joins, including
  how much blank paper they cross; an outline's pieces (A); Sketch's wobble
  (B); a connected path's tour; and, with a note, the working width, the
  stipple points and the line drawing's tier. The documents are brought to
  that, D corrected. No code change. The owner should see C's figures
  before agreeing.
* (B) **The same result at any memory, for the looks.** The planner's
  route gets its sizes from the settings instead of the free memory (fixed
  tiles, ink cell and search, as the line drawing has per tier), so a
  Crosshatch drawing is the same on every start; costs to be measured: the
  least memory a conversion then needs, or more refusals with the access
  point on. A code change, a request of its own.
* (C) **(A) for the requirement, and A and B fixed as defects** (minimum
  length and simplification by the chain, not the piece; the wobble seeded
  by the chain): small code changes with tests, a request of their own.

A wording for (A), not applied anywhere, is in
`evidence/VER-000142/proposed-wording.txt`.

## Tests that fix the working memory (for the trace, whichever option)

`regression_identical_settings_give_identical_results`,
`regression_results_match_the_stored_references` and
`image_conversion_is_reproducible_for_every_algorithm` (unlimited);
`svg_pipeline_on_the_device_limits_spills_and_draws_the_same` (the device's
24 KiB on both sides);
`join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`
(24, 13 and 6 KB; Lines at Tier 1 and Tier 5);
`join_rule_blank_paper_of_every_look_is_measured` (the device's 24 KiB;
Lines at its tier's need);
`looks_lines_draws_the_picture_exactly_where_framing_centres_it` (each
tier's need);
`memory_stippling_is_the_same_with_the_compact_grid_and_reports_a_reduction`
(16 KiB); `memory_connected_path_in_bands_visits_every_mark_once`,
`memory_long_outlines_are_split_and_lose_nothing` and
`memory_stored_strokes_are_ordered_like_in_memory_and_in_batches` (the
band, the stroke cap and the batch given directly);
`memory_every_style_at_its_densest_converts_within_the_device_heap`. None
of them asserts that two different working memories give the same result,
for any look; none asserts that the same memory gives the same result under
the device's limits.

## Open

- The decision above.
- Not measured: an SVG picture's route by memory; stipple by memory beyond
  the existing test; anything on the board (the audit's figures are the
  coordinator's).
- No t2 run belongs to this work: nothing in the tree changed but its own
  records.

## Traceability

REQ-CHAT-20261206-015 -> SOT-IMG-004 (not changed) -> WORK-000134 -> VER-000142 (blocked: a decision is needed)

## Transitions

- 2026-12-07T04:47:58.826251+00:00 created in active by agent-dev-20261206221508-00d719
- 2026-12-07T04:51:00.233992+00:00 active -> needs-review by agent-dev-20261206221508-00d719: Owner's decision needed before SOT-IMG-004 is worded: the code does not do what the documents already promise (an outline in pieces can lose a last piece shorter than contour_min_length; Sketch's irregularity changes; with Shortest joins it is the route's tiles and parts, not batches, that follow the memory), and for the Crosshatch look the same strokes are joined across 2 to 7 times more blank paper with less working memory, which is more than the 'order and joins differ slightly' the owner was asked about. Options in WORK-000134 (Escalation): (A) the exception worded as the code is, (B) the same result at any memory for the looks (code), (C) the exception plus the two small defects fixed (code). Nothing but the request's records was changed.
