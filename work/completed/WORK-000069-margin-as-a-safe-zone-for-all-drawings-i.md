# WORK-000069: Margin as a safe zone for all drawings, in the settings UI

**Test-Run:** 20261205T005551-1780331
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-we-need-to-make-sure-to-use-th-req-chat-20261205-002.md
**Requirements:** SOT-DRAW-002, SOT-MOT-009
**Evidence:** VER-000071

## Scope

Margin as a safe zone for all drawings, in the settings UI

## Implementation

- `core/jobs/job.cpp` / `job.h`: `validateJobStream` with a valid machine profile whose `margin` m > 0 refuses any point but the first and a last return to (0,0) outside [m, min(drawWidth, travelMaxX) - m] x [m, min(drawHeight, travelMaxY) - m] (`OutOfRange`, "Job movement i enters the safe zone at the edges"). Runs at save and before the first movement.
- `core/drawing/test_patterns.*`: `makeTestPattern(..., margin)` lays the pattern and its corner mark out in the area inside the margin, entered and left by one diagonal from the origin; margin 0 is unchanged. `core/application/app.cpp` passes the machine's margin.
- `ui/cyd/ui_settings.cpp`: Settings, Machine, page 1: "Edge safe zone (units)", -/+ 4 units. `ui/web/app.js`: the browser settings label the field "edge safe zone (margin, units)".
- `core/configuration/settings.h`: the field's comment.

## Tests

- New: `job_validation_keeps_out_of_the_machine_safe_zone` (unit), `patterns_with_a_margin_stay_in_the_safe_zone` (unit), `app_safe_zone_keeps_test_patterns_inside_and_refuses_drawings_that_enter_it` (integration), `sim_machine_settings_edit_the_edge_safe_zone` (simulator, by touch). The t2 run linked as **Test-Run:** includes the firmware build.

## Regression impact and documentation

- With margin 0 (the default) nothing changes. With a margin, saved jobs that come closer to the edges (made for a bigger area or a smaller margin, or imported) are refused at start with the message above.
- Updated: `docs/API.md` (margin, start, `/jobs/pattern`), `docs/DRAWING_JOB_FORMAT.md` (rule 14, when validated), `docs/requirements/sketch_o_tron.md` (SOT-DRAW-002, SOT-MOT-009), `docs/manual/index.html` (section 10.3, settings table, machine tests, troubleshooting) and its Machine/browser settings screenshots, `docs/PERFORMANCE.md`.
- Not flashed yet: the board runs 95c4d37 until the owner makes it available.

## Traceability

REQ-CHAT-20261205-002 -> SOT-DRAW-002, SOT-MOT-009 -> WORK-000069 -> evidence (pending)

## Transitions

- 2026-12-05T05:50:09.455200+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T05:59:14.425389+00:00 active -> completed by agent-dev-20261205003406-502352
