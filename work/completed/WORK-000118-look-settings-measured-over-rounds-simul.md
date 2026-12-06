# WORK-000118: Look settings measured over rounds: simulated drawing against the picture, better Crosshatch and Pattern presets, default picture ideas

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-we-need-some-better-basic-art--req-chat-20261205-003.md
**Requirements:** SOT-GAL-006, SOT-UI-012
**Evidence:** VER-000124

## Scope

The owner: "We need some better basic art for the default pictures. Generate some ideas. Add an F-1 jet. Run some
simulations for visual simulation vs actual picture, quantify, rate, improve over several rounds to determine best
settings and conversion for each supported picture conversion type."

- Already delivered, recorded and not redone: the F-1 Jet (ed9de0f, REQ-CHAT-20261205-008), the gallery's 39 pictures
  with 25 starters as the default pictures (SOT-GAL-005), the art lab's scoring of every look (SOT-GAL-006), the Lines
  look's line drawing searched at its design stage (docs/audits/line-drawing-on-device.md).
- Added: the rounds for the three looks (Lines, Pattern, Crosshatch) on 50 pictures under the device's limits, the
  winners applied where they clearly win, the ideas for default pictures (for the owner to choose; no art added), the
  before/after sheets under tmp/art-eval/after/.
- Record: docs/audits/look-settings-evaluation.md.

## Implementation

- `core/image/looks.cpp`: Pattern starts at `bayer_spread` 70 and `raster_amplitude` 100 (were the defaults 100 and
  80); Crosshatch at `hatch_angle` 0 and `hatch_tone` 60 on top of the Portrait preset (were 45 and 50). Controls,
  joins (Shortest), simplification, margin and the full mode's Portrait preset unchanged. Lines unchanged.
- `core/application/pipeline.h/.cpp`: `PipelineInput::lineParams` (optional, tools only; null on the device): the line
  drawing's values in place of `LineDrawingParams()`, so the search runs the device's pipeline and not a copy.
- `tools/art_lab/art_lab.cpp`: the measures gradation and balanced, accuracy for every look, host conversion time and
  counted blank paper in every row; `tune` (start values, `--cap-factor`, `--ms-factor`, `--penalty`, `--skip`,
  `--objective`; the picture's brightness, the joins and the simplification are never searched), `tune-lines` (the line
  drawing's values at a tier), `compare` (given values side by side: one sheet a picture and `scores.tsv`), `--threads`.
- `tools/gallery/build_gallery.py`: the difficulty's tone steps follow Pattern's longer drawings (`DENSITY_STEPS`
  10.5/24 -> 11.9/27 min): 37 of the 39 pictures keep their difficulty (Cat and Ancient Tree: Advanced -> Medium).
- Rounds (docs/audits/look-settings-evaluation.md section 4): free search, drawing values only, split halves, one
  change at a time, grids within +15 % drawing time, tone curves on top, the line drawing's values, each category.
- Result, mean of 50 pictures, balanced = 100 x (structure + tone + gradation) / 3:
  Pattern 69.2 -> 74.7 (15.7 -> 17.7 min); Crosshatch 64.2 -> 70.0 (8.5 -> 9.7 min, blank paper 16.0 -> 12.7 cm);
  Lines 88.7, unchanged (the searched values gave +1.4 accuracy but -0.6 balanced, -8.5 on photo-like pictures, and
  15.6 -> 23.9 cm of blank paper: not a win).
- Not taken although they scored higher: a near black-and-white tone curve (loses gradients), Artistic joins (cross
  blank paper), a larger simplification (cuts the retraces across paper), more ink (25-60 % more drawing time).

## Tests

- `tests/unit/test_looks.cpp`: `looks_pattern_and_crosshatch_start_at_their_measured_values` (the four values; the
  Portrait preset still 45/50; Crosshatch's other values the preset's; every look starts with Shortest joins and the
  default simplification) and `looks_lines_values_from_the_tools_change_only_their_own_drawing` (no values and
  `LineDrawingParams()` give the same path; other values change only the drawing, at the same tier).
- Existing tests that cover the new values at the device's limits: `looks_every_look_and_extreme_plans_a_path_at_the_device_limits`,
  `join_rule_*` (blank paper counted, margin, bounded stack at 24/13/6 KB), `memory_looks_in_any_order_on_a_model_of_the_device_heap`.
- **Test-Run:** 20261206T125009-1791942 (t2 PASS in build/willow-art-debug: 256 unit, 96 integration, 37 simulator,
  4 regression, 28 browser, firmware build, audits); `python3 firmware/build_check.py cyd-i2c100`: PASS
  (2,189,584 of 2,621,440 bytes).
- `tests/image_regression/reference.tsv` unchanged: the regression's profiles are the full mode's presets.

## Regression impact and documentation

- A picture saved in Pattern or Crosshatch keeps its stored settings; a look chosen again starts at the new values.
- Cost, host figures under the device's limits: conversion time unchanged (1.83 -> 1.82 ms and 6.03 -> 5.88 ms, one
  thread); the device heap model unchanged (arena peak 34,560 B, heap beside 17,408 B); the conversion's stack +16 to
  +48 B on the host (bound 13 KB); movements -3 % and +6 %; drawing time +13 % and +14 % in the mean, Crosshatch more
  than +25 % on 18 of 50 pictures (light pictures); Crosshatch's counted blank paper less on 35 pictures, more on 14.
- The gallery: recommendations as before (Lines first for 35 of 39, Pattern 3, Crosshatch 1); `build/gallery` rebuilt.
- Documentation: SOT-UI-012, SOT-GAL-006; docs/IMAGE_PROCESSING.md (Looks); docs/ART_GALLERY.md (difficulty steps);
  docs/KNOWN_LIMITATIONS.md (not verified on the board or on real photographs); docs/ux/KIOSK_UX_AUDIT_SPEC.md;
  docs/README.md; docs/audits/look-settings-evaluation.md (method, rounds, tables, ideas, board checklist).
- Not measured on the board: conversion time, heap and stack with the new values; no drawing made on the toy with them.

## Traceability

REQ-CHAT-20261205-003 -> SOT-GAL-006, SOT-UI-012 -> WORK-000118 -> VER-000124

## Transitions

- 2026-12-06T17:18:05.941145+00:00 created in active by agent-dev-20261206000835-7a5092
- 2026-12-06T18:05:33.045818+00:00 active -> completed by agent-dev-20261206000835-7a5092
