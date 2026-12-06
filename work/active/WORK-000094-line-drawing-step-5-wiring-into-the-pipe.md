# WORK-000094: Line drawing step 5: wiring into the pipeline, the Lines look and profile as the default, versioned settings and jobs

**Test-Run:** 20261205T172356-1223248 20261205T173805-1317101
**Test-Run:** 20261205T182920-1550865
**Test-Run:** 20261205T184503-1743315
**Status:** active
**Type:** feature
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-IMG-007, SOT-IMG-005, SOT-UI-012, SOT-GAL-003, SOT-JOB-001, SOT-CFG-001, SOT-STO-003
**Evidence:** VER-000096, VER-000099

## Scope

Step 5 of ADR-000215's plan (report section 9): the line drawing (stages A-D, steps 1-4) wired into the one pipeline as the algorithm `line_drawing`, the Lines look and the new built-in profile Lines as the default for every new picture, on the touchscreen (simple and full mode), in the browser and in the tools; the settings and job formats versioned (SOT-CFG-001, SOT-JOB-001). The coordinator's answers: tone for all with profile / full moon / saturn recorded as a limitation (Q2); no Detail mapping, the tier from memory only, no Detail control for Lines (Q7); the limits stay (Q8).

## Implementation

- `core/image/settings.h/.cpp`: `Algorithm::LineDrawing` (key `line_drawing`, label "Line drawing", value 8; Outline only; applies: framing except Detail, adjustments except Threshold, planning); built-in profile **Lines** first (10 presets); `kLineDrawingDetail` = 5.
- `core/image/convert.cpp`: `line_drawing` is tone only.
- `core/image/looks.h/.cpp`: the Lines look first, for every picture (`ownSvg`: `vector` when the artwork has an SVG, else `line_drawing`); `applyLook(..., hasSvg)`; `findLook` knows both; `vectorOnly` / `availableFor` removed.
- `core/application/pipeline.h/.cpp`: `lineDrawingSet` (tier from `chooseLineTier(workBudget())`, OutOfMemory with the figures when none fits, `lineWorkingSize`, stages A-C into `lines.scratch` with progress 0-50, the route into the ordered set `0.scratch` with progress 50-90, raw IR and ink map freed, "no lines" refused, tier note); framing at detail 5, trace stages `lines` / `route`, `simplify` scaled by K; `PipelineOutput` reports tier, stage statistics and times.
- `core/application/app.h/.cpp`: `linesConversion(hasSvg)`; every import is saved with Lines; a gallery copy takes the first recommended look this firmware has, else Lines; the low-memory width cut and the detail note do not apply to the line drawing.
- `core/configuration/settings.h/.cpp`: settings version 2, default profile Lines; a version 1 file whose profile is version 1's default (Photograph) loads with Lines, any other profile is kept.
- `core/jobs/job.h/.cpp`: job format version 2 written, 1 and 2 read.
- `ui/cyd/ui_kiosk.cpp`: every look offered (Lines first), the Lines text for a raster picture, the tier note shown as "Less detail: memory is low."; `ui/cyd/ui.cpp/.h`: no screen rebuild while a pointer is pressed (`touchPressed()`), which fixes a tap lost when a preview finished between press and release (the kiosk rapid-tap test failed in about half the runs with nine looks, 2 of 10 before).
- `ui/web/app.js`: `line_drawing` shows framing, adjustments and planning without Detail and Threshold.
- `tools/art_lab/art_lab.cpp`, `simulator/src/tools.cpp`: the new `applyLook`; screenshots start on Lines and keep the documents' file names; `firmware/devtool.py`: the dense sweep knows `vector` / `line_drawing`.

## Tests

- Unit: `looks_are_lines_then_the_eight_owner_approved_looks_in_order` (rewritten), the other `looks_*` (Lines on raster and SVG; the pipeline at the device's limits gives Tier 3, a 160 px canvas and the note), `image_profiles_builtin_presets_are_valid_and_compatible` (10), `job_format_version_2_names_the_line_drawing_and_version_1_files_still_load`, `config_version_1_files_load_and_the_old_default_profile_becomes_lines`, memory and drawing helpers adapted.
- Integration: `app_new_pictures_start_on_lines_and_the_line_drawing_reports_its_tier` (desktop Tier 1 without a note, device limits Tier 3 with it; upload, gallery copy with unknown looks, a saved job of version 2, the default profile), API profile counts and job format version.
- Simulator: `sim_kiosk_tapping_the_picture_cycles_the_looks` (Lines first, nine looks; the rapid taps now stable: 10 of 10 alone, full suite green), `sim_kiosk_lines_says_when_the_memory_allowed_less_detail` (new), the SVG kiosk test.
- Browser: `tests/web/e2e.mjs` checks that an upload starts on Line drawing / profile Lines without Detail and Threshold, and is planned.
- Image regression: 9 new references (each picture with Lines), `total` 90; reference.tsv diff reviewed: only the 9 added rows, no existing row changed (evidence).
- t2 linked below as **Test-Run:**; `pio run -e cyd-i2c100`.

## Regression impact and documentation

- Every new picture now converts with the line drawing (slower: 14-154 ms on the host against 1-4 ms for Photograph; device time not yet measured). Saved conversions and user profiles are not rewritten; a settings file whose default profile was the old default becomes Lines.
- Older firmware refuses version 2 jobs and settings (documented in KNOWN_LIMITATIONS).
- The UI no longer rebuilds a screen while a pointer is pressed: a held press defers the rebuild until release (all screens).
- Documentation: `docs/IMAGE_PROCESSING.md` (pipeline stages, algorithm table, "Line drawing in the pipeline" with the tiers, parameters, profiles, limitations), `docs/API.md` (algorithm 8, Lines profile, uploads saved with Lines, settings version 1 or 2, the tier note), `docs/DRAWING_JOB_FORMAT.md` (version 2), `docs/KNOWN_LIMITATIONS.md`, `docs/PERFORMANCE.md` (host bench of Lines), `docs/ART_GALLERY.md`, `docs/KIOSK.md`, `docs/GALLERY.md`, `docs/BUILD_AND_TEST.md`, the manual (`docs/manual/index.html`) and the screenshots of the Style screen; requirements SOT-IMG-005/007, SOT-UI-012, SOT-GAL-003, SOT-JOB-001, SOT-CFG-001, SOT-STO-003.

## Traceability

REQ-CHAT-20261205-017 -> SOT-IMG-007, SOT-IMG-005, SOT-UI-012, SOT-GAL-003, SOT-JOB-001, SOT-CFG-001, SOT-STO-003 -> WORK-000094 -> evidence (pending)

## Resolution

Not completed through `scripts/work.py`: it requires a PASS gate record and has no waiver. REQ-CHAT-20261205-017 was completed with the owner's recorded gate waiver (2026-12-06):

> Owner waived the completion gate for this request; both decisions are recorded as follow-ups in the request. 2026-12-05 ("Waive all three"): WORK-000094 and WORK-000095, whose gates fail only on old linked t2 runs (20261205T172356-1223248, 20261205T173805-1317101, 20261205T181226-1440788, 20261205T181730-1482349) that failed on the README length and a racy panel test, both since fixed (a04ca89, f6e6d89). 2026-12-06 ("yes, waive should cover the WORK-000106"): WORK-000106, whose own code passes (VER-000116), while its gate fails on the old BLOCKED VER-000111 (run 20261206T010642-3355219, another request's work in progress in the shared tree). The request's other 12 work records completed with PASS gates. work.py has no waiver, so WORK-000094/095/106 stay active with this resolution noted in each.

## Transitions

- 2026-12-05T22:24:00.505594+00:00 created in active by agent-dev-20261205143522-fd5e1a
