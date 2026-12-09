# WORK-000134: SOT-IMG-004 and the working memory: what the code and the tests show; stopped before the wording, a decision is needed

**Test-Run:** 20261208T225656-3790325
**Status:** needs-review
**Type:** documentation
**Request:** requests/processing/2026-12-06-requirement-sot-img-004-says-i-req-chat-20261206-015.md
**Requirements:** SOT-IMG-004
**Evidence:** VER-000142, VER-000157
**Test-Suites:** sot_unit

## Scope

SOT-IMG-004 says "Identical image and settings always give identical
results". The request wants it to state what is guaranteed and what is not
when the working memory differs, each claim checked against the code and an
existing test, and `docs/IMAGE_PROCESSING.md` and
`docs/KNOWN_LIMITATIONS.md` in agreement with it. Documents only.

**Stopped before any document was changed (2026-12-06; resumed on
2026-12-08 after the owner's decision, see "Resumed" below).** The check found places where
the code does not do what the documents already promise (below, "Where the
code and the documents disagree"). The coordinator's condition for this
request is to stop and report in that case and not to word around it. Until
the decision no requirement, no document, no code and no test was changed by
this work; it held the findings and the decision that was needed.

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

## Resumed 2026-12-08: the owner chose (C)

The owner's decision, verbatim: "SOT-IMG-004: C" (the request's follow-up of
2026-12-08). So: (A) for the requirement, the exception worded as the code
is, and the defects A and B fixed with tests under a request of their own.
That request is REQ-CHAT-20261206-018 (WORK-000141, VER-000155, commit
7cc54f9): an outline in pieces is now the line of unlimited memory point for
point, and Sketch's irregularity belongs to the line. This work words the
requirement on the code after it. (The title above is the record's of
2026-12-06; the record is no longer stopped.)

### Every claim checked again, on the code as it is now

The scratch test of VER-000142 (`tools/test_req015_lab.cpp`, unchanged) was
built against the current tree (HEAD 7cc54f9 and this request's changes,
which touch no code under `core/`) and run again: 612 conversions made twice
at a fixed working memory, 0 differ; every row of the looks (Lines, Pattern,
Crosshatch) and of the profiles Lines, Photograph, Portrait, High Contrast,
Fine Detail and Halftone Portrait is the row of 2026-12-06, digit for digit,
and so are the 60 rows of the route alone. Only the four outline profiles
(Landscape, Line Art, Logo, Crosshatched Sketch) differ from that record, as
REQ-CHAT-20261206-018 intended: their strokes are now the same points at
every working memory ("points-crc 1 distinct", no ink beside the reference)
where the record had 2 to 6 different sets. The run and its comparison are in
`evidence/VER-000157/` (`lab.log`, `lab-summary.txt`, `lab-comparison.txt`).

Read in the code for the wording (not taken from this record):

* `ResourceLimits::workBudget()` is asked in four places and nowhere else
  under `core/`: `convert.cpp` (stipple), `styles.cpp` `generateStrokes()`
  (`strokeCap`, `bandPoints`), `pipeline.cpp` `lineDrawingSet()` (the tier)
  and `planStage()` (`routeMemoryBytes`, `orderBatch`).
* The route sizes more from its memory than the table above lists: beside
  the tiles, the ink map's cell and the way's window also its counting grids,
  its regions and its gathering buffer (`line_route.cpp`). The requirement
  therefore says "among them".
* `crosshatch()` sets `ordered = false`: the set is routed.
  `docs/IMAGE_PROCESSING.md` section 7 said "the set is ordered. Every gap
  ... is crossed by a visible join", which was the planner before
  REQ-CHAT-20261206-001. Corrected.
* A raster set is generated (`rasterGenerated`): the planner skips generated
  sets when it decides on an ink map and draws them as they come.
* `PathStats::blankLength` is counted on the ink map, whose cell follows the
  memory: Line Art on one picture has the same path at every memory and is
  counted as 430.0 units, and as 422.0 at 6,144 bytes (2-pixel cells).
* The application's notes: the reduced working width, a picture read
  smaller, the stipple points, the line drawing's tier, a view left out. A
  narrower view behind an SVG's own lines is logged, not noted; the lines do
  not depend on it.
* `memory_stored_strokes_are_ordered_like_in_memory_and_in_batches` set
  `PlanOptions::orderBatch` but left `routeJoins` on, so since
  REQ-CHAT-20261206-001 its "batched" plan was a route and the batch was
  never used: the greedy order in batches had no test. The case now plans
  with routing on (memory against store) and with routing off (one batch,
  batches of 16, the batch shown to be in effect).

### What was changed

* `docs/requirements/sketch_o_tron.md`: **SOT-IMG-004** reworded (what is
  the same for the same working memory; what never follows it; what follows
  it with a note; what follows it without a note and without a bound, with
  the figures of point 4; how it stands to SOT-DRAW-002). SOT-DRAW-002 is
  not changed. SOT-DRAW-001: its interim sentence about this request now
  names SOT-IMG-004. SOT-STO-003: "ordered in batches" corrected (point D).
* `docs/IMAGE_PROCESSING.md`: section 7 (Crosshatch is unordered and routed;
  Outline's joins are the route's), section 11 ("Where the strokes go":
  point D; the reported reductions completed; "What follows the working
  memory", with a table by part of the result and the Crosshatch figures by
  memory, in place of "only how the work is divided ... somewhat longer
  joins").
* `docs/KNOWN_LIMITATIONS.md`: "ordered in batches" and "Batches and bands
  cost some extra travel" replaced by what follows the working memory and
  its figures; under the join rule, that it is applied tile by tile and part
  by part.
* `docs/PERFORMANCE.md`: two mentions of batches (text, no figure changed).
* `tests/unit/test_memory.cpp`: five new cases and the batch case corrected
  (below). No code under `core/` is changed.

### Tests added (all in `sot_unit_tests`, about 3 s together in a debug build)

* `memory_the_same_working_memory_gives_the_same_result_twice_on_the_device_limits`:
  the three looks and the ten built-in profiles at 24,576, 12,000 and 6,144
  bytes, each made twice: image, path, statistics, estimate, note, tier and
  refusal (the line drawing at 6,144 bytes) the same.
* `memory_the_converted_image_is_the_same_at_every_working_memory_except_for_stippling`.
* `memory_pattern_and_the_raster_profiles_are_the_same_drawing_at_every_working_memory`:
  Pattern, the three raster profiles and the raster style with each of its
  five algorithms, two pictures, 6,144 to 48,000 bytes against unlimited.
* `memory_crosshatch_hands_the_planner_the_same_strokes_at_every_working_memory`:
  the look and the Portrait profile, two pictures; the path is not compared
  (it is not promised).
* `memory_a_line_drawing_is_the_same_at_any_working_memory_inside_its_tier`:
  two memories inside Tier 5 and two inside Tier 3.
* `memory_stored_strokes_are_ordered_like_in_memory_and_in_batches`
  (corrected, above).

No test asserts what follows the working memory without a note: it is not
promised either way. Its figures are measurements (VER-000142 and the run
of this work).

### SOT-IMG-004 and SOT-DRAW-002: for the owner

SOT-DRAW-002 is not reworded (the coordinator's instruction; the owner was
shown the Crosshatch figures and told "Crosshatch's extra joins at low
memory remain" before choosing C). SOT-IMG-004 states how the two stand:
the rule is applied the same way at every memory, tile by tile and part by
part. OBSERVED FACT: the same strokes routed alone make 14 crossings in one
tile and 29 in the 22 parts that 12,000 bytes give. INFERENCE (arithmetic,
not traced bridge by bridge): the 15 crossings more lie between pieces that
the rest of the drawing connects, since 14 crossings join it. Read to the
letter, SOT-DRAW-002's "Blank paper is crossed only between parts no ink
connects, as little as possible ... No shortage of memory relaxes the rule"
is then true of each tile and part, and of the method (never a straight
join for want of memory), but not of the drawing as a whole at little
memory. ADR-000220 (decision 6) and ADR-000221 ("every extra part is
another bridge") decided exactly that; the requirement's sentence does not
say it. Whether SOT-DRAW-002 should say it is the owner's to decide; this
work does not decide it.

## Escalation 2026-12-08: the completion gate cannot pass on this record

Reason: the work is done and verified (VER-000157, PASS; test run
20261208T225656-3790325), but `scripts/completion_gate.py --work WORK-000134`
fails on two checks, both about the record of the stop of 2026-12-06:

```
x evidence VER-000142-work-000134-blocked.md status is 'BLOCKED', not one of pass, pre-existing
x evidence.txt row VER-000142 status is 'blocked', not one of pass, pre-existing
```

The other 13 checks pass (requirement, evidence VER-000157, the linked run
on the request's current code, drift, document integrity). VER-000142 is
what it says: on 2026-12-06 this work was blocked on the owner's decision.
The gate counts every evidence record linked to a work item and knows no
later record that supersedes a blocked one (it knows that for failed test
runs, ADR-000226). The record is not changed to make the gate pass, and the
gate is not waived by an agent.

Evidence: `evidence/gates/WORK-000134.json` (FAIL, 2026-12-09T04:01Z, 13
passes, the two fails above); the same case before: WORK-000106 (blocked
VER-000111 beside pass VER-000116, completed with the owner's recorded
waiver) and WORK-000037 (cancelled as superseded by WORK-000038).

Options:

* (A) **The owner waives the gate for this request**, as for
  REQ-CHAT-20261205-017: `scripts/work.py` cannot complete the record
  without a PASS gate, so
  `scripts/claim.py --complete-request <file> --waive-gate "<reason>"` after
  claiming it; the waiver is recorded. Nothing else is outstanding.
* (B) **A new work record that supersedes this one** (as WORK-000038 did
  WORK-000037), linked to VER-000157 only; this record is then moved to
  `cancelled`, which the state model defines as "intentionally abandoned"
  and which this work is not.
* (C) **The gate learns that a later PASS record of the same work item
  supersedes an earlier BLOCKED one** (a process change, a request of its
  own); this request then completes without a waiver.

Everything of the work itself is committed with this escalation: the
requirement, the documents, the tests, the evidence.

## Open

- The completion (above).
- For the owner: the sentence of SOT-DRAW-002 above.
- Option (B) of the escalation (a route whose sizes do not follow the free
  memory) stays possible as a request of its own.
- Not measured: an SVG picture's route by memory; stipple by memory beyond
  the existing test; anything on the board (the audit's figures are the
  coordinator's).
- Not compared: a computer's result with the device's at the same working
  memory.
- The t2 run of this work is linked as **Test-Run:** (t0 audits and the unit
  suite: the affected scope of a change to one test file and documents);
  host only. The browser test was also run by hand against the request's own
  simulator (40 PASS; it has no run id). The firmware was not built: nothing
  it is built from changed.

## Traceability

REQ-CHAT-20261206-015 -> SOT-IMG-004 (reworded 2026-12-08, the owner's option C) -> WORK-000134 -> VER-000142 (2026-12-06, blocked: a decision was needed), VER-000157 (PASS; test run 20261208T225656-3790325)

## Transitions

- 2026-12-07T04:47:58.826251+00:00 created in active by agent-dev-20261206221508-00d719
- 2026-12-07T04:51:00.233992+00:00 active -> needs-review by agent-dev-20261206221508-00d719: Owner's decision needed before SOT-IMG-004 is worded: the code does not do what the documents already promise (an outline in pieces can lose a last piece shorter than contour_min_length; Sketch's irregularity changes; with Shortest joins it is the route's tiles and parts, not batches, that follow the memory), and for the Crosshatch look the same strokes are joined across 2 to 7 times more blank paper with less working memory, which is more than the 'order and joins differ slightly' the owner was asked about. Options in WORK-000134 (Escalation): (A) the exception worded as the code is, (B) the same result at any memory for the looks (code), (C) the exception plus the two small defects fixed (code). Nothing but the request's records was changed.
- 2026-12-09T03:42:41.235942+00:00 needs-review -> active by agent-dev-20261208220228-f79888
- 2026-12-09T04:02:38.619525+00:00 active -> needs-review by agent-dev-20261208220228-f79888: The work is done, verified and committed (SOT-IMG-004 reworded as the code is, documents, tests; VER-000157 PASS, test run 20261208T225656-3790325), but the completion gate cannot pass on WORK-000134: it fails on the BLOCKED evidence record of the stop of 2026-12-06 (VER-000142), which is linked to the same work item and is not changed. An agent does not waive the gate. Needed: the owner's waiver (as for REQ-CHAT-20261205-017), or a superseding work record, or a gate that lets a later PASS record supersede an earlier BLOCKED one. Options in WORK-000134, Escalation 2026-12-08. Also for the owner: whether SOT-DRAW-002's sentence about blank paper should say that it holds tile by tile and part by part.
