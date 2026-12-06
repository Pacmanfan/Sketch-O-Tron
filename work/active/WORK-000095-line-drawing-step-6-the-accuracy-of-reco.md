# WORK-000095: Line drawing step 6: the accuracy of record from the C++ port, per tier, with paper crossed, host time and heap

**Test-Run:** 20261205T181226-1440788
**Test-Run:** 20261205T182920-1550865
**Test-Run:** 20261205T184503-1743315
**Test-Run:** 20261205T181730-1482349
**Status:** active
**Type:** feature
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-GAL-007, SOT-IMG-007, SOT-GAL-006
**Evidence:** VER-000097, VER-000100

## Scope

Step 6 of ADR-000215's plan (report section 9): `sot-art-lab` draws the 24 pictures with the Lines look at each tier through the C++ core; the result replaces the report's estimate, SOT-GAL-007 records the device's mean and minima, with host time per stage and heap per tier. The coordinator's answers: report the paper crossed from the C++ port (Q3); record the device's own precision/recall minima and mean accuracy, never PC figures (Q4); also measure the generated and showcase gallery pictures and the image-regression pictures (Q5/Q6). A difference over 0.5 from the prototype is explained before step 7.

## Implementation

- `tools/art_lab/art_lab.cpp`: `score-lines --jobs FILE [--tiers] [--paths DIR] [--threads N] [--exact-reference]` (each stored picture through the pipeline with exactly each tier's work memory; accuracy, precision, recall, tone, structure, minutes, stage times from the trace, route statistics; paths written for the paper measure; a stored file over the upload limit read as the browser reduces it); `export-samples`; `analyze` measures every look, Lines included; the Lines look scored for both tones and edges.
- The measurement found two placement errors, corrected in the core (no stroke changes):
  - `core/image/convert.h/.cpp`: `fitFrame` (the framing geometry, unrounded, in any box) and `framePlacement` (the canvas and the picture's pixels in it); `frameImage` uses them, unchanged in result.
  - `core/application/pipeline.cpp`: stages A-C read only the picture's pixels of the canvas; the working frame is the area inside the margin at K; the picture's size in it from `fitFrame`; the route writes its line at the picture's exact centred offset plus half a pixel (pixel centre convention of every other style). Before: up to 1.6 units to one side from the canvas's whole-pixel placement, and half a working pixel up and left (1.6 units at Tier 5). No join routing for the one line (its records continue one another): the planner's ink grid (up to 6 KB) is not built.
  - `core/drawing/line_route.h/.cpp`: `LineRouteOptions::offsetX/offsetY`, added to every written point (the route works in the picture's frame).
- `tools/gallery/build_gallery.py`: a picture with a drawing recommends Lines then its two best other looks (no duplicate "lines" now that the analysis measures Lines); the report labels the device's line drawing.

## Tests

- Unit: `image_framing_placement_is_where_the_canvas_holds_the_picture` (new: the placement equals the pixels frameImage fills at four aspects; `fitFrame` unrounded, zoom, rotation), `looks_lines_draws_the_picture_exactly_where_framing_centres_it` (new: a disc's middle within 0.75 units of the area's middle at every tier; before the half-pixel correction it was 1-1.5 units off at Tiers 3-5), `memory_line_drawing_at_each_tier_converts_within_the_device_heap` (new: each tier with exactly its need, the four samples, within 90 KiB and the need + 40 KiB; peaks 64.1 / 54.6 / 42.4 / 42.4 / 42.4 KB).
- Image regression: the 9 Lines references updated for the intended placement change; reference.tsv diff reviewed: only the 9 Lines rows, the converted-image hash unchanged in each (the canvas is the same), only the path changed.
- Measurements (evidence): `score-lines` on the 24, the other 15 gallery pictures, the 9 regression pictures and the 4 samples at every tier, `paper.py` on every path, `--threads 1` times, `--exact-reference`, the bench, the Photograph/Lines host split.
- t2 linked below as **Test-Run:**; `pio run -e cyd-i2c100` (firmware.bin 2,151,792 of 2,621,440 bytes, 469,648 left).

## Results

- The 24 pictures, accuracy of record (mean / lowest / lowest precision / lowest recall / paper mean and max): Tier 1 92.36 / 84.8 / 0.945 / 0.842 / 25.5, 75.7 cm; Tier 2 92.27; Tier 3 92.09; Tier 4 91.85; Tier 5 90.57 / 82.0 / 0.911 / 0.840 / 44.4, 109.6 cm. Against the PC (94.55) -2.2 to -4.0; against the best raster look (74.30) +16 to +18, better on 24 of 24 at every tier.
- Against the prototype: -0.49, -0.20, -0.09, +0.17, +1.46. Explained (report section 12.3): with only the placement fix the port matched within 0.22 at every tier; the half-pixel correction gains at Tiers 4-5 and costs 0.42 at Tiers 1-2 under the measure of record, whose tone/structure reference sits at the canvas's whole pixel; with an exactly placed reference the corrected drawing scores 93.14 / 93.04 / 92.77 / 92.50 / 91.23 and any one-unit shift lowers it.
- Other pictures: generated and charts 90.4 (Tier 1; clouds 70), regression set 84.3 (low_contrast 54), samples 86.5.
- Host time per conversion, 24 pictures, mean: 44 ms (Tier 1) to 18 ms (Tier 5); scaled by the board/host ratio of Photograph's path (790-930x) an estimate of 20-50 s on the board, to be measured in step 7.

## Regression impact and documentation

- Every Lines drawing moves by up to 1.6 units (0.4 mm) to where the picture belongs; nothing else changes (the other looks are unchanged, regression references of the other 81 rows identical).
- The gallery now recommends Lines first for 9 generated pictures and charts as well (measured best).
- Documentation: `docs/audits/line-drawing-on-device.md` section 12 (the figures of record, per picture, the differences explained, the other pictures), `docs/PERFORMANCE.md` (the Lines bench re-run, time per stage and tier, the board estimate, heap per tier), `docs/KNOWN_LIMITATIONS.md` (accuracy, low-contrast pictures, paper, time estimate, firmware size), `docs/IMAGE_PROCESSING.md` (placement), `docs/ART_GALLERY.md` (Lines in the analysis), the manual (Lines takes longer); requirements SOT-GAL-007 (the device's figures of record), SOT-IMG-007 (placement, heap per tier, tests), SOT-GAL-006 (Lines measured, recommendation, counts).

## Traceability

REQ-CHAT-20261205-017 -> SOT-GAL-007, SOT-IMG-007, SOT-GAL-006 -> WORK-000095 -> VER-000097

## Resolution

Not completed through `scripts/work.py`: it requires a PASS gate record and has no waiver. REQ-CHAT-20261205-017 was completed with the owner's recorded gate waiver (2026-12-06):

> Owner waived the completion gate for this request; both decisions are recorded as follow-ups in the request. 2026-12-05 ("Waive all three"): WORK-000094 and WORK-000095, whose gates fail only on old linked t2 runs (20261205T172356-1223248, 20261205T173805-1317101, 20261205T181226-1440788, 20261205T181730-1482349) that failed on the README length and a racy panel test, both since fixed (a04ca89, f6e6d89). 2026-12-06 ("yes, waive should cover the WORK-000106"): WORK-000106, whose own code passes (VER-000116), while its gate fails on the old BLOCKED VER-000111 (run 20261206T010642-3355219, another request's work in progress in the shared tree). The request's other 12 work records completed with PASS gates. work.py has no waiver, so WORK-000094/095/106 stay active with this resolution noted in each.

## Transitions

- 2026-12-05T22:46:05.114271+00:00 created in active by agent-dev-20261205143522-fd5e1a
