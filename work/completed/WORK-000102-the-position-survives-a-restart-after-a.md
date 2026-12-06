# WORK-000102: The position survives a restart after a clean stop: power on, Home, draw

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-i-also-want-to-implement-bette-req-chat-20261205-022.md
**Requirements:** SOT-POS-003, SOT-POS-001, SOT-POS-002, SOT-PROD-004
**Decision:** ADR-000217
**Evidence:** VER-000107

## Scope

The position survives a restart after a clean stop: power on, Home, draw.
After a clean stop the board keeps the stylus's place relative to the origin
and the machine profile's fingerprint in `/cfg/position`; the next start
restores it as the logical frame when it is safe (clean idle record, same
profile, inside the travel limits, no interrupted drawing), otherwise the
position stays invalid with the reason. Manual Set origin and jogging are
unchanged. Rules and write policy: ADR-000217.

## Implementation

- `core/position/position_record.{h,cpp}` (new, portable): the record
  (`position 1`, `state idle|moving`, `offset dx dy` in steps, `machine`
  fingerprint), `machineFingerprint` (CRC-32 of driver, steps per unit at
  %.6g, directions, swap, area, margin, travel limits), parse/serialize and
  `decideRestore` (the restore rules with their reasons).
- `core/position/position_manager.{h,cpp}`: `OriginSource` (none/set/restored),
  `restoreOrigin()` (places the logical origin only; counters untouched,
  SOT-POS-001).
- `core/hal/hal.h`, `core/motion/mcp_stepper.h`: `IStepperDriver::outputPending()`
  (default 0; the V3 driver returns its executor's backlog) so the record is
  never written while the last steps are on their way.
- `core/application/app.{h,cpp}`: `restorePosition()` at start after the
  profile is applied (not after an interrupted drawing); `markMoving()` before
  `jog`, `goToOrigin` and `startDrawing` enqueue (only when an idle record is
  stored; removal as fallback; motion refused if neither works);
  `trackPosition()` in `tick()` writes the idle record after 1 s at rest or
  removes it when the position is invalid; factory reset removes it; Home at
  the origin queues nothing; `savedPosition()`, `positionWrites()`.
- `core/network/api.cpp`: position doc `source`; diagnostics
  `position_source`, `position_saved`, `position_writes`.
- `ui/cyd/ui_kiosk.cpp` (Draw tile and start-point button say **Home**, note
  "Kept from the last stop. Tap Home."), `ui_work.cpp` (Manual: "Restored from
  last stop"), `ui.cpp` (main card "Position: restored"), `ui_settings.cpp`
  (diagnostics); `ui/web/app.js` ("valid (restored from the last stop)").

## Tests

- Unit (`tests/unit/test_position.cpp`): `position_record_round_trips_with_its_version`,
  `position_record_damaged_or_of_another_version_is_refused`,
  `position_restore_needs_a_clean_idle_record_of_the_same_machine`,
  `position_restored_origin_changes_only_the_logical_frame`.
- Integration (`tests/integration/test_app.cpp`):
  `app_position_is_restored_after_a_clean_stop_and_home_makes_it_ready_to_draw`,
  `app_power_lost_while_moving_leaves_the_position_invalid`,
  `app_interrupted_drawing_is_not_resumed_and_its_position_not_restored`,
  `app_manual_origin_still_works_and_is_saved`,
  `app_changed_profile_or_damaged_record_leaves_the_position_invalid`,
  `app_position_is_saved_only_on_start_and_stop` (write counts);
  `tests/integration/test_status_text.cpp` reference carries `source`.
- Simulator (`tests/simulator/test_simulator.cpp`):
  `sim_kiosk_home_after_a_restart_makes_the_machine_ready_to_draw`.
- Browser (`tests/web/e2e.mjs`): origin set by hand reports `set`; after a
  restart of the simulator `/position` is valid with `source` `restored` and
  the dashboard shows it.
- Firmware: `pio run -e cyd-i2c100` SUCCESS.

**Test-Run:** 20261205T222939-2436261 (t2, PASS, after the rebase onto 5f30ed6: firmware build and browser re-run; unit, integration, simulator and image regression cached from 20261205T222323-2407539, PASS, on unchanged binaries; 20261205T222645-2421916 PASS on 3689524)

## Regression impact and documentation

- Affects every start-up (restore), every movement start (one possible
  write) and `tick()` (rest detection); the interrupted-drawing path is
  unchanged (no restore). Flash writes: drawing 2, Home 2, a jog burst 2 (0
  without an origin), setting the origin 1.
- Documentation: `docs/requirements/sketch_o_tron.md` (SOT-POS-003, SOT-PROD-004),
  ADR-000217, `docs/ARCHITECTURE.md` (state and safety model), `docs/API.md`,
  `docs/HARDWARE_ABSTRACTION.md` (`outputPending`), `docs/DRAWING_JOB_FORMAT.md`
  (restart), `docs/KIOSK.md`, `docs/KNOWN_LIMITATIONS.md` (knobs turned by
  hand, A4988 microstep reset, 1 s rest window; board check not yet done),
  `docs/manual/index.html` (+ `img/kiosk-3c-go-to-start.png`).
- Not verified on the board (the main session holds it): set origin, jog,
  power-cycle, Home, draw; unplug during a move.

## Traceability

REQ-CHAT-20261205-022 -> SOT-POS-003, SOT-POS-001, SOT-POS-002, SOT-PROD-004 -> WORK-000102 -> VER-000107

## Transitions

- 2026-12-06T03:02:59.451486+00:00 created in active by agent-dev-20261205214934-adf35e
- 2026-12-06T03:31:28.367203+00:00 active -> completed by agent-dev-20261205214934-adf35e
