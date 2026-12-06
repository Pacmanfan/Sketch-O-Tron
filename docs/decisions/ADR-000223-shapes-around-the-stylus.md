# ADR-000223: Shapes drawn around the stylus are a manual movement fed to the motion queue from a parametric path, out along one radius line and back over it; sizes in millimetres through a new machine setting

**Status:** ACCEPTED
**Date:** 2026-12-06
**Type:** architecture (application: a new motion operation; settings: a new machine key)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-UI-005, SOT-NET-001, SOT-CFG-001 (extended); SOT-DRAW-002 (the margin), SOT-PROD-004, SOT-POS-001, SOT-POS-003 (kept)
**Request:** REQ-CHAT-20261203-002

## Context

The owner asked for a shape drawing mode during calibration, after a 40 mm
test circle: move the stylus with the arrows, choose a shape and draw it
centred on the stylus. The shape has to be one continuous movement through
the motion planner, not a string of separate jogs.

The machine's rules constrain how this can work:

* **The stylus never lifts.** The stylus starts at the centre, and the
  centre is not on any outline, so some line over blank paper cannot be
  avoided.
* **Keep off the edges.** The whole path, including that line, has to stay
  inside the edge safe zone (the machine margin, SOT-DRAW-002) and the travel limits. If it
  would not, it is refused with a message. It is never clipped.
* **The rules of every movement.** Only `MotionEngine::advance()` steps.
  Everything goes through `Application`. The position has to be valid.
  An interrupted movement is never resumed (SOT-PROD-004), and the step
  counters are never rewritten (SOT-POS-001).
* **Memory.** About 100 KB of heap is free on the board, about 70 KB with
  Wi-Fi.

A job does not fit this use. A job is placed at the drawing origin, its
path is validated in the origin's frame and stored on the card, and
starting it replaces the loaded job and writes history and run markers.
A shape is placed wherever the stylus stands, often several times around
the same point.

## Decision

1. **A manual operation, not a job.** `Application::drawShape(kind,
   sizeMm, controller)` checks the control authority, that no drawing or
   other movement is running, and that the position is valid. It checks
   every point of the path against the safe zone and the limits, then
   writes the saved position as "moving" (`markMoving`, SOT-POS-003).
   From `tick()`, `feedShape` keeps the motion queue topped up with the
   next points, in the way `feedMotion` feeds a job: one queue, one
   planner, one continuous movement, at the speed and acceleration a
   drawing has at the current Quality. No job, history or run record is
   written, and the loaded job is not touched.
2. **The path is a description, not an array.** `core/drawing/shapes.*`
   (`ShapePath`) keeps the kind, the size, the number of chords and two
   lengths (40 bytes). `at(i)` computes each point when the queue asks for
   it. Each point is a step offset from the centre's step position, so
   rounding does not accumulate, and the last point is the centre itself.
3. **Out, around, back over the same line.** The path starts at the
   centre and goes straight to the point of the outline nearest the centre:
   * circle and square: the top;
   * heart: its dip;
   * triangle and star: straight down.

   This line, the radius line, is the only line over blank paper. The path
   then goes once around the closed outline back to that point, and back
   along the radius line to the centre. The second pass is over ink. The
   stylus ends exactly where it started, so another shape can be drawn
   around the same centre. Blank paper per shape = one radius line:
   circle and square 0.5 × size, triangle 0.289 × size, star 0.201 × size,
   heart 0.236 × size.
4. **The fit is checked as drawn.** Every point is converted to steps from
   the current step position, converted back to the drawing's frame, and
   checked in two ways. It has to be inside the safe zone
   `[margin, min(draw size, travel max) − margin]`, and the travel limits
   have to accept it. A shape that does not fit is refused with
   `OutOfRange` before any step. The message names the largest whole
   millimetre size that fits around this point (`largestShapeMm`, an
   analytic bound from the shape's extents, then checked point by point
   downwards). Near an edge where nothing fits, the message says so.
5. **Size in millimetres.** The size is the shape's width. A new machine
   setting, `mm_per_unit` (default 0.25), converts millimetres into
   drawing units. The setting is not part of the coordinate frame or the
   fingerprint. Files without it load as 0.25 without a settings version
   change, which is how `margin` was added. It is also a calibration loop:
   draw a 40 mm circle, measure it, and scale `mm_per_unit` by the measured
   size over 40. Sizes are 1..1000 mm in `Application` and 5..200 mm in
   steps of 5 on the touchscreen.
6. **Smooth at the machine's resolution.** Curves are cut into chords no
   farther than one motor step from the true curve.
   * A circle has `circleSegments` chords: a multiple of 4, from 24 to 720.
     That is 40 chords for 40 mm and 64 for 100 mm at 4 steps per unit.
   * The heart has twice as many, because equal steps of its parameter
     bunch at the tip and the dip.
   * The square, triangle and star are exact polygons.
7. **Stop ends it for good.** Several things end a shape:
   * Stop (`stopDrawing`, the touchscreen's Stop, `POST /job/stop`);
   * releasing an arrow (`stopManual`);
   * a stop by the motion engine itself;
   * a fault;
   * a lost position.

   Each one ends the shape with the result `stopped` or `fault`, and
   nothing more is queued. There is no pause. Nothing of a shape is kept
   across a restart, and the "moving" mark leaves the position invalid
   after a power loss.
8. **Interfaces.**
   * Touchscreen, full mode: a Shape button in the free corner of the
     Manual screen's arrow pad opens the Shapes screen. It has five shape
     buttons, a preview of the area with the margin and the shape around
     the stylus, −/+ for the size, the fit line, the radius line's length,
     and Move / Stop / Draw.
   * The simple mode is unchanged.
   * Browser API: `GET /manual/shape` returns the last shape's state, the
     largest size of each shape here and the scale. `POST /manual/shape
     {"shape", "size_mm"}` needs control. Both are documented in
     `docs/API.md` §5.7.
   * Settings: "Millimetres per unit" on the Machine page.

## Consequences

* Figures (at 4 steps per unit and 0.25 mm per unit):

  | Shape, 40 mm | Chords | Movements | Outline | Radius line (out and back) |
  |---|---|---|---|---|
  | circle | 40 | 42 | 125.5 mm | 20.0 mm (16 % of the outline) |
  | square | 5 | 7 | 160.0 mm | 20.0 mm (12.5 %) |
  | triangle | 4 | 6 | 120.0 mm | 11.5 mm (9.6 %) |
  | star | 10 | 12 | 152.8 mm | 8.0 mm (5.3 %) |
  | heart | 80 | 82 | 127.6 mm | 9.4 mm (7.4 %) |

* Concentric shapes share radius lines when their directions agree. The
  circle, square and heart go up, so their radius lines lie over each
  other. The triangle and star go down, so theirs also lie over each other.
* The centre is a dot of ink where the lines meet.
* Memory: one `ShapePath` (40 bytes) plus a few fields in `Application`.
  No allocation while a shape draws.
* The firmware builds (`pio run -e cyd-i2c100`). The heap and stack
  figures are in the work record.
* `mm_per_unit` 0.25 is a placeholder like the axis calibration
  (`docs/KNOWN_LIMITATIONS.md`). Sizes are only as true as it is.

## Rejected

* **A shape as a generated job.** A job is placed at the origin, would
  replace the loaded job, writes history and is stored on the card. Its
  validation is in the origin's frame, not around the stylus.
* **A jog per segment.** These would be separate movements that stop at
  each corner and chord, which is the stutter the owner asked to avoid.
  They would also bypass the job-style feed.
* **Clipping a shape at the edge.** This is not allowed (keep off the
  edges). The shape is refused with the largest size that fits instead.
* **Returning to the centre by a different line.** That line would be a
  second line over blank paper. Stopping on the outline would leave the
  stylus off its centre, so the next shape around the same point would
  need another line.
* **The radius line in the same direction for every shape** (for example,
  all straight up). Concentric shapes would then always share it. But the
  triangle's and the star's lines up are 0.577 × and 0.526 × size, against
  0.289 × and 0.201 × down, so a single shape would cross more blank
  paper. This is kept as a proposal for the owner.
* **A point array per shape.** A 100 mm heart has 128 chords, about 2 KB as
  doubles. The parametric description is 40 bytes at any size.
