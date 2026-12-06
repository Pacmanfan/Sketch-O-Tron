# WORK-000119: Shapes drawn around the stylus from the Manual screen

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-03-add-to-the-to-do-a-shape-drawi-req-chat-20261203-002.md
**Requirements:** SOT-UI-005, SOT-NET-001, SOT-CFG-001, SOT-DRAW-002
**Decision:** ADR-000223
**Evidence:** VER-000123

## Scope

The owner's request (REQ-CHAT-20261203-002): a shape drawing mode. The user
moves the stylus by hand, chooses a shape, and the shape is drawn centred on
the stylus as one continuous movement through the motion planner, not as
separate jogs. Shapes: circle, square, triangle, star and heart, with the
size in millimetres. The path stays inside the safe zone, or the shape is
refused with the largest size that fits. The stylus never lifts: it goes
out along the radius line, around the shape, and back over the same line,
ending at the centre (ADR-000223).

## Implementation

- `core/drawing/shapes.h`, `shapes.cpp` (new): `ShapePath`, a 40-byte
  parametric description (kind, size, number of chords, two lengths). Each
  point is computed on request.
  - Point 0 and the last point are the centre; points 1..n+1 are the closed
    outline, starting at the outline's point nearest the centre.
  - Chords stay within the tolerance; `circleSegments` gives a multiple of 4
    from 24 to 720, and the heart gets twice the circle's count.
  - Also: `shapeExtent`, `shapeRadiusLine`, `largestShapeSize`, and the
    names.
- `core/application/app.h`, `app.cpp`: the new public calls are
  `drawShape`, `shapeFits`, `largestShapeMm`, `shapeActive` and
  `shapeStatus` (`ShapeStatus`).
  - Checks, in order: control, idle motion and no drawing, then
    `prepareShape`. `prepareShape` needs 1..1000 mm, a valid machine and a
    valid position; then `shapeInside` converts every point to steps and
    back and checks it against the margin box and the travel limits.
  - Before the first step: `markMoving`, then the drawing kinematics of the
    current Quality.
  - `feedShape` runs from `tick()` and keeps the queue full, as
    `feedMotion` does for a job.
  - The shape ends as `completed`, `stopped` or `fault`: on Stop
    (`stopDrawing`), `stopManual`, a motion stop, a fault or an invalid
    position. Nothing is queued after it ends.
  - While a shape is active the following are refused: jogs, Home, setting
    or clearing the origin, machine and motion settings, factory reset,
    `startBlocker` and sleep.
- `core/configuration/settings.h`, `settings.cpp`: `machine.mm_per_unit`
  (0.01..10, default 0.25). It is not part of the frame or the
  fingerprint, and files without it load as 0.25.
- `core/network/api.h`, `api.cpp`: `GET /manual/shape` (the shape document
  with `largest_mm` per shape) and `POST /manual/shape {"shape",
  "size_mm"}`.
- `ui/cyd/ui.h`, `ui.cpp`, `ui_work.cpp`:
  - a Shape button in the corner of the Manual screen's arrow pad;
  - a new Shapes screen with five shape buttons, a preview (area, margin,
    shape, stylus), −/+ 5..200 mm, the fit line with the largest size, the
    centre line's length, the scale, a progress or result line, and
    Move / Stop / Draw;
  - the status line shows "Shape" while one is drawn.
- `ui/cyd/ui_settings.cpp`: a "Millimetres per unit" row on the Machine
  page (±0.005). Machine settings now have 4 pages.
- `simulator/src/tools.cpp`: new screenshots `manual-shapes`,
  `manual-shapes-drawing`, `manual-shapes-done` and `workbench-shapes`
  (five concentric shapes).

## Tests

- `tests/unit/test_shapes.cpp` (new):
  - `shape_names_round_trip`;
  - `shape_path_goes_out_around_and_back_to_the_centre`: closure, the
    centre first and last, the retrace, length = outline + 2 × radius line;
  - `shape_radius_line_is_the_shortest_way_to_the_outline`: the blank paper
    is one radius line, with the documented figures;
  - `shape_is_as_wide_as_its_size_and_centred_on_the_stylus`;
  - `shape_curves_are_round_at_the_machine_resolution`: circle and heart
    chords within one step, measured against the true curve;
  - `shape_largest_size_fills_the_room_around_the_centre`: the largest
    fits, 2 % more does not, and a centre at the edge gives 0;
  - `shape_refuses_sizes_it_cannot_draw`.
- `tests/unit/test_storage.cpp`:
  `config_mm_per_unit_defaults_round_trips_and_is_validated`.
- `tests/integration/test_app.cpp`:
  - `app_shape_is_drawn_around_the_stylus_in_one_movement_and_ends_at_its_centre`:
    one motion run and no near-underrun, back to the step, inside the zone,
    a circle of radius 80 units, concentric shapes, no job or history, the
    saved position moving then idle, refusals while drawing;
  - `app_shape_that_would_leave_the_safe_zone_is_refused_with_the_largest_that_fits`:
    the message names 40 mm, 40 mm is drawn, 41 mm is refused, and so for
    each shape; the travel limits bound the zone; nothing fits at the edge;
  - `app_shape_needs_control_a_valid_position_and_a_machine_at_rest`;
  - `app_stopped_or_interrupted_shape_is_never_continued`: Stop,
    stopManual, a motion stop, and a power loss leaving the position
    invalid with no steps after the restart;
  - `app_shape_keeps_its_orientation_on_a_machine_with_swapped_and_inverted_axes`.
- `tests/integration/test_api.cpp`:
  `api_manual_shape_draws_around_the_stylus_and_names_the_largest_that_fits`
  (200/400/403/409/422, the shape document, stop).
- `tests/simulator/test_simulator.cpp`:
  `sim_shape_is_drawn_around_the_stylus_from_the_manual_screen`. By touch:
  Manual, Shape, Star, +, Draw. Checks that the stylus is back at the
  centre and that the star's top point is on the virtual surface.

**Test-Run:** 20261206T123441-1734564 (t2, `--build --build-dir build/shapes-debug`: PASS with one FLAKY case, `sim_kiosk_picture_is_kept_and_read_only_while_the_heap_is_quiet`, which passed when re-run alone; it is a simple-mode heap and timing case this change does not touch)

Firmware: `pio run -e cyd-i2c100` SUCCESS, built from HEAD fce036d plus only this request's files in a separate worktree and build directory. Static RAM 81,884 bytes (unchanged). Flash 2,099,342 -> 2,116,002 bytes (+16,660). firmware.bin 2,189,536 of 2,621,440 bytes.

## Regression impact and documentation

- Jobs, jogs and Home are unchanged when no shape is active. The new
  checks only refuse things while a shape draws.
- The settings file gains one machine key, with no version change, and
  older files load as before.
- The Screen enum gains `Shapes` at the end.
- The Machine settings list has one more row, so 4 pages.
- Documentation: `docs/API.md` (§5.6 stop, §5.7 shapes, §5.8
  `mm_per_unit`), `docs/ARCHITECTURE.md` (subsystem table, saved position),
  `docs/KNOWN_LIMITATIONS.md` (not verified on the board; millimetre scale
  estimated; the centre line), and `docs/manual/index.html` (Manual control:
  Shape; a new section "Shapes around the stylus"; Settings; section 10
  Scale: calibrating mm per unit with a 40 mm circle).
- Images: `docs/manual/build_manual.py` gains `manual-shapes`,
  `settings-machine-4` and `workbench-shapes`, and the manual images are
  regenerated: manual-no-origin, manual-origin-set, manual-shapes,
  settings-machine 1-4, workbench-shapes, plus
  `docs/images/cyd/manual-origin-set.png`.
- Requirements: SOT-UI-005, SOT-CFG-001 and SOT-NET-001 are extended.
  ADR-000223.

## Traceability

REQ-CHAT-20261203-002 -> SOT-UI-005, SOT-NET-001, SOT-CFG-001, SOT-DRAW-002 -> WORK-000119 -> evidence (pending)

## Transitions

- 2026-12-06T17:27:45.173990+00:00 created in active by agent-dev-20261206115848-234580
- 2026-12-06T17:42:23.871176+00:00 active -> completed by agent-dev-20261206115848-234580
