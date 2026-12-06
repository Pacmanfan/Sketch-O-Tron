# ADR-000217: The position is kept across a restart after a clean stop: a saved offset from the origin, restored as the logical frame only when it is known

**Status:** ACCEPTED
**Date:** 2026-12-05
**Type:** architecture (position safety model, persistence)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-POS-003 (new); SOT-POS-001, SOT-POS-002, SOT-PROD-004 (kept, wording clarified)
**Request:** REQ-CHAT-20261205-022

## Context

* The owner: "I also want to implement better retainment of where the cursor
  is at all times and have it survive a reboot. The user should be able to
  power on the machine, click the 'home' button and have the machine be ready
  to draw. I still want the manual set origin option and manual controls."
* Until now the position was invalid after every start ("No drawing origin
  has been set since start-up"): the machine has no end stops, the physical
  step counters start at 0, and the owner jogged to the corner and set the
  origin before every session. `Application::goToOrigin` (Home) exists but
  needs a valid position.
* What stays (constraints of this decision): the physical counters are never
  reset or rewritten and an origin changes only the logical frame
  (SOT-POS-001); travel limits are enforced and an uncertain position is
  invalidated (SOT-POS-002, spec 10.2 "never pretend to know the physical
  position after an untracked interruption"); an interrupted drawing is never
  resumed and leaves the position invalid (SOT-PROD-004); steps come only
  from `MotionEngine::advance()` (SOT-HAL-002); the interfaces act only
  through `Application` (SOT-NET-003); `core/` stays portable; the board has
  very little heap; formats carry a version (SOT-CFG-001).
* The motors are not held when idle (`hold_motors_when_idle` false) and the
  A4988 translators reset to their home microstep at power-up. A clean stop
  followed by a power cycle therefore keeps the stylus where it was to within
  about one unit, unless the knobs are turned by hand meanwhile, which the
  machine cannot see.

## Decision

1. **What is saved.** A record of the stylus's place relative to the origin,
   in motor steps (`offset = counters - origin`), with a fingerprint of the
   machine profile it was taken with (CRC-32 of driver, steps per unit,
   directions, axis swap, drawing area, margin and travel limits, numbers at
   the six digits the settings file keeps), and a state: `idle` or `moving`.
   Without an origin there is no record (the file is removed).
2. **Where.** `/cfg/position` on the internal store (`Platform::fs`: LittleFS
   on the device, beside the settings; a host directory in the simulator), a
   sealed text file (`writeSealed`: atomic replace, CRC-32 and length) of four
   lines beginning with the format version (`position 1`). No HAL change was
   needed for the store; `core/position/position_record.*` is portable.
3. **When (flash wear).** Only on the transitions, never per step or segment:
   * **before a movement starts** (`jog`, `goToOrigin`, `startDrawing`, after
     their own checks, before `MotionEngine::enqueue`) the record is
     rewritten as `moving` **if it is an `idle` record**; a record that would
     not restore anything is left alone, so jogs without an origin write
     nothing. If that write fails the record is removed, and if even that
     fails the movement is refused;
   * **when the machine has come to rest** (`Application::tick`: no drawing
     active, motion idle, queue empty, every event sent to the motors
     (`IStepperDriver::outputPending() == 0`, new; the V3 executor still
     plays the last few after the engine has finished) and still for 1 s) the
     current record is written if it differs from the one stored. The second
     of quiet coalesces bursts of jogs;
   * **when the position becomes invalid** (cleared origin, emergency stop,
     driver fault, profile change, factory reset) the file is removed as soon
     as nothing is moving;
   * a running or paused drawing keeps its `moving` record until it ends.
   A drawing costs two writes (start, rest after the end); Home two; a jog
   session two (one burst) or none without an origin; setting the origin one.
   Failed writes are retried at most every 5 s.
4. **Restore rules (start-up, after the machine profile is applied).** The
   position is restored only when the record is a clean `idle` record of
   format version 1, its fingerprint equals the current profile's, the profile
   is valid with motors, the saved place lies inside the travel limits, and no
   drawing was interrupted (a run marker makes the position invalid, as
   before). Then `PositionManager::restoreOrigin(counters - offset)` places
   the logical origin: the counters are not touched. Every other case leaves
   the position invalid with its reason: no record ("No drawing origin has
   been set since start-up"), `moving` ("switched off or restarted while it
   was moving"), another profile ("the machine settings changed"), outside
   the limits, a damaged record ("could not be read"), another version.
5. **Shown honestly.** `PositionManager::originSource()` is `set`, `restored`
   or `none`; the position document of the API carries it as `source`, the
   touchscreen shows "restored from the last stop" (full mode: main card,
   Manual, diagnostics; simple mode: the Draw screen's start-point tile offers
   **Home**, and the note says the start point was kept), and the browser
   shows it beside "valid". Setting the origin by hand makes it `set` again.
6. **Manual control unchanged.** Set origin, clear origin, jogging with and
   without an origin and Home behave as before; Home never continues a job
   (it is a plain move to the origin; an interrupted job stays interrupted).

## Alternatives rejected

* **Writing the counters back** (restoring `physX/physY`): breaks SOT-POS-001.
* **Saving on every step or segment / periodically while moving**: flash wear
  and heap traffic for a position that is uncertain anyway when power is lost
  while moving.
* **Trusting the last record whatever happened** (no `moving` mark): power lost
  during a move would restore a position the stylus never reached.
* **Restoring after an interrupted drawing**: contradicts SOT-PROD-004.
* **A JSON record or NVS**: a JSON tree costs heap; NVS would be a second
  store outside the `IFileSystem` abstraction.
* **A homing routine against the toy's edges**: there are no end stops, and
  driving into the edge scrapes the stylus and loses steps (the owner's edge
  rule).

## Consequences

* A fresh board, a factory reset, a profile change or any uncertain stop gives
  the same invalid start as before; the manual workflow is unchanged.
* Knobs turned by hand while the machine is off (or idle with the motors not
  held), and the A4988 microstep reset at power-up (up to about one unit), are
  not seen: listed in `docs/KNOWN_LIMITATIONS.md`; the user sets the origin
  again when in doubt.
* Footprint: a 16-byte record and a few flags in `Application`, one enum in
  `PositionManager`, and a string of about 100 bytes for the time of a write.
