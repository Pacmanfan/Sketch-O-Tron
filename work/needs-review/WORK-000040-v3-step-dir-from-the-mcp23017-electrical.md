# WORK-000040: V3: STEP/DIR from the MCP23017 - electrical source set, MCP23017 motion-output backend, executor, timing and faults

**Test-Run:** 20261129T120548-598815
**Test-Run:** 20261129T121315-693185
**Status:** needs-review
**Type:** feature
**Request:** requests/processing/2026-11-29-owner-2026-11-29-sketch-o-tron-req-chat-20261129-002.md
**Requirements:** SOT-ELEC-007, SOT-ELEC-013, SOT-ELEC-014, SOT-ELEC-015, SOT-ELEC-016, SOT-ELEC-017, SOT-MOT-003, SOT-MOT-004, SOT-MOT-005, SOT-MOT-006, SOT-MOT-007, SOT-MOT-008, SOT-PROD-003, SOT-HAL-002
**Decision:** ADR-000209
**Evidence:** VER-000042
**Test-Suites:** sot_unit, sot_integration, sot_simulator, sot_electrical, sot_electrical_v2, sot_electrical_v3, sot_firmware

## Scope

The owner's V3 prompt (`docs/ELECTRICAL_V3_SPEC.md`) supersedes V2: both
A4988 drivers take every STEP and DIR from the MCP23017, and the firmware
makes that work. It covers:

* the V3 electrical source set;
* the MCP23017 motion-output backend behind the existing stepper contract
  (no second engine);
* step execution on absolute deadlines;
* faults, safety, timing evidence, the simulator, tests and documentation.

## Implementation

- **Motion flow and narrowest point:** `IStepperDriver`. Documented in
  `hardware/electrical/v3/README.md` section 2 and ADR-000209.
- **`core/hal/mcp23017.*`** (new): register map, IOCON = SEQOP, the
  `v3pins` allocation (the firmware's single definition, read by the V3
  wiring check), `II2cBus`, and `McpMotionOutput`:
  - shadow latches;
  - one-transaction pulses [OLATA, rise, fall];
  - DIR only on change;
  - safe init order with a byte-mode check on the chip;
  - verify / checkAlive;
  - peripheral calls masked from the motion bits.
- **`core/hal/mcp23017_model.*`** (new): the register model with board
  resistors, modeled bus time, pin timeline and fault injection.
- **`core/motion/step_executor.*`** (new):
  - a fixed ring of timed events, executed in order;
  - edge merging;
  - an elastic timeline with lag repaid at most 10 % per interval (a bug
    found and fixed during this work: lag was repaid only when the next
    event was already queued);
  - full and alive checks between edges;
  - a fault discards and counts the pending steps.
- **`core/motion/mcp_stepper.*`** (new): `McpStepperDriver`:
  - each deadline is due + 4 ms;
  - DIR writes 200 µs ahead of their pulse;
  - enable and disable are queued in order;
  - the provisional limit is 1,000 events/s;
  - an exclusive mode for the instrumentation.
- **`core/hal/hal.h`:** defaulted `stepTimed`, `maxStepRate`, `faultReason`;
  `IMicroClock`. **`core/motion/motion_engine.cpp`:** passes the due time,
  caps the speed at the driver's rate, and notices a driver fault when idle.
- **`core/application/*`, `core/configuration/*`:**
  `Platform::hardwareStepper`, the driver `mcp23017`, and the profile "V3
  hardware (A4988 via MCP23017)". **`ui/cyd/ui_settings.cpp`:** the wording
  of the machine page.
- **`firmware/src/esp_mcp.*`** (new):
  - `Wire` at 400 kHz with bus recovery;
  - the task `sot-step` (core 1, priority 5) with a hardware-timer alarm;
  - console `i2cscan`, `mcp`, `mcptest` (chip or model).
- **`firmware/include/board.h`** `SOT_MOTOR_*`;
  **`firmware/src/cyd_display.*`**: IO21 freed (backlight IO27 only);
  **`firmware/src/main.cpp`**: the hookup. **`firmware/mcp_check.py`**
  (new): the device timing matrix.
- **`simulator`:** the `motionbus` tool (every look through the backend on
  the modeled bus).
- **`hardware/electrical/v3/`** (new): `wiring.py` (rules, firmware
  agreement, generated-file currency, 9-case self-test), schematic, layout,
  `connections.md`, `pin_allocation.md` (V1/V2/V3), `README.md`.
  `hardware/electrical/v2/wiring.py`: its firmware rule narrowed to STEP/DIR
  pins, since V3 superseded it (V2 outputs unchanged).
- **Requirements, decisions and records:**
  - SOT-ELEC-013..017; SOT-ELEC-007 amended; SOT-MOT-003..008;
    SOT-PROD-003 and SOT-HAL-002 amended;
  - ADR-000209; ADR-000208 marked superseded;
  - manifests; suite `sot_electrical_v3`;
  - follow-up notes on REQ-AUTO-20261128-001 and REQ-AUTO-20261128-002.

## Tests

- `sot_unit`: 21 new cases (`mcp_*`, `executor_*`): registers, safe start-up
  pins, byte mode, one-write pulses, shadow, ownership, faults, spacing, lag,
  merging, DIR setup and hold, overflow.
- `sot_integration`: 12 new cases (`mcp_motion_*`, `app_*mcp*`):
  - exact edges and directions for X-only, Y-only, reversal, diagonal and
    shallow moves;
  - enable sequencing;
  - the rate cap;
  - pause and resume, stop, slow emergency stop;
  - output failure, failure while draining, chip reset;
  - peripheral calls during a move;
  - a missing chip;
  - a whole drawing through `Application`;
  - the profile without hardware.
- t2 run 20261129T121315-693185 (with 20261129T120548-598815 for the cached
  groups): everything passes except pre-existing items:
  - scripts/unit's two failures from the git-ignored `auto_ci_cd/`;
  - the flaky kiosk rapid-tap test, which fails 4 of 10 times on the parent
    commit too.

  VER-000042.
- Simulated timing: `motionbus` at five speeds (docs/PERFORMANCE.md).

## Regression impact and documentation

- The planner, jobs, UI, API and simulator are unchanged in behaviour.
  The device keeps its machine profile until the owner chooses V3.
- Documentation:
  - `docs/PERFORMANCE.md` (V3 section, firmware size);
  - `docs/HARDWARE_ABSTRACTION.md`, `ARCHITECTURE.md`,
    `CYD_CONFIGURATION.md`, `KNOWN_LIMITATIONS.md`, `BUILD_AND_TEST.md`,
    `API.md`;
  - `docs/README.md`, `README.md`; the V1 and V2 banners.
- No CAD change: no printed part invalidated.
- **Outstanding:**
  - everything on the device: the board was not connected and the V3
    hardware is not built (README section 10);
  - the provisional rate limit;
  - the owner's pending A/B decision on `auto_ci_cd/`.

## Traceability

REQ-CHAT-20261129-002 -> SOT-ELEC-007, SOT-ELEC-013, SOT-ELEC-014, SOT-ELEC-015, SOT-ELEC-016, SOT-ELEC-017, SOT-MOT-003, SOT-MOT-004, SOT-MOT-005, SOT-MOT-006, SOT-MOT-007, SOT-MOT-008, SOT-PROD-003, SOT-HAL-002 -> ADR-000209 -> WORK-000040 -> VER-000042

## Transitions

- 2026-11-29T17:00:32.773702+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-29T17:18:42.599830+00:00 active -> needs-review by agent-dev-20261123212513-b99e01: V3 is implemented and tested on the host (firmware MCP23017 backend, executor, electrical source set, docs); the gate fails only on pre-existing items (scripts/unit's two auto_ci_cd/ failures, the kiosk rapid-tap flake that fails 4/10 on the parent commit). Definition of done still needs the hardware: the board was not connected and the V3 hardware is not built, so the device timing, logic-analyzer waveforms, safe start-up checks and motor tests (hardware/electrical/v3/README.md section 10) and a measured step-rate limit are outstanding; plus the owner's A/B decision on auto_ci_cd/.
