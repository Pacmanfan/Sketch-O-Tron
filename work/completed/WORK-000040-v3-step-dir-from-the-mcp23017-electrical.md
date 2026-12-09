# WORK-000040: V3: STEP/DIR from the MCP23017 - electrical source set, MCP23017 motion-output backend, executor, timing and faults

**Test-Run:** 20261129T120548-598815
**Test-Run:** 20261129T121315-693185
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-29-owner-2026-11-29-sketch-o-tron-req-chat-20261129-002.md
**Requirements:** SOT-ELEC-007, SOT-ELEC-013, SOT-ELEC-014, SOT-ELEC-015, SOT-ELEC-016, SOT-ELEC-017, SOT-MOT-003, SOT-MOT-004, SOT-MOT-005, SOT-MOT-006, SOT-MOT-007, SOT-MOT-008, SOT-PROD-003, SOT-HAL-002
**Decision:** ADR-000209
**Evidence:** VER-000042, VER-000159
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

## Escalation 2026-12-06

Reason: the ticket needs the owner with the built hardware and instruments. After that it needs a
new test run. The gate rule of ADR-000226 does not complete it by itself.

What changed since 2026-11-29:

* The owner's A/B decision about `auto_ci_cd/` is no longer needed. The two `scripts/unit` cases
  pass since 2026-12-03 (ADR-000211).
* The owner built the V3 wiring and draws with it. Other tickets ran and recorded part of the
  hardware checklist (`hardware/electrical/v3/README.md` section 10, status of 2026-12-02 and
  later; `docs/PERFORMANCE.md`): the bus at 100 kHz (step 7), the timing seen from the CYD with
  `firmware/mcp_check.py` (step 10, CYD side), driver enable, independent and simultaneous
  motion with exact counts (steps 11 and 12), first drawings (step 14).

1. **Still open on the hardware**, against the specification's definition of done
   (`docs/ELECTRICAL_V3_SPEC.md` section 28), as the README's section 10 and 12 state it:
   - "Startup and shutdown states are safe": step 8 **fails**. With the CYD powered and nothing
     written to the expander, the owner measured ENABLE low (driver on) on one driver. It has
     not been measured again. Step 8a (the expander's reset) is not recorded.
   - "Timing and jitter have been measured and documented": the logic-analyzer part of step 10
     (STEP and DIR at the A4988 inputs) is still to do.
   - "Acceleration and deceleration work within the validated rate envelope": step 13
     (sustained motion at each validated rate, Wi-Fi on and off) has not been run, and the
     limit of 1,000 events/s is provisional. Above about 720 events/s the executor lagged; that
     is not diagnosed.
   - "I²C failures produce a controlled motion fault": step 15 (SDA or SCL pulled during a slow
     move) has not been run on the hardware; the host tests cover it.
   - Step 9: whether VREF was set is not recorded.
2. **The two linked failed runs.** Runs 20261129T120548-598815 and 20261129T121315-693185
   failed in `scripts/unit` only. One later run can supersede both (ADR-000226,
   REQ-DEVOPS-019). Needed:
   - the request claimed and its 33 code files registered again (both run records list them
     under `request_code_paths`; all 33 still exist). Read on 2026-12-06, six of them hold
     another request's uncommitted work (`core/application/app.cpp`, `app.h`,
     `core/hal/hal.h`, `firmware/src/esp_platform.cpp`, `esp_platform.h`,
     `firmware/src/main.cpp`): wait for its commit, or the run tests that work too;
   - `scripts/run_tests.py --tier t2 --request <file> --no-cache --build` in a build tree of
     its own, PASS, with the 14 groups of the failed runs in it, among them
     `sot_firmware/build` (PlatformIO on the PATH) and `sot_web/browser`. `scripts/unit` has
     to be run and pass there. `sot_simulator/gui` was FLAKY in both old runs (the kiosk
     rapid-tap case); FLAKY there again does not stop the supersession, a plain failure does;
   - that run linked in a new evidence record.

Evidence: VER-000042; `hardware/electrical/v3/README.md` sections 10 and 12;
`docs/KNOWN_LIMITATIONS.md` ("Information needed next", item 5); `docs/PERFORMANCE.md`.

## The owner's decisions of 2026-12-07 and 2026-12-08

**2026-12-07**, on this ticket, parked for the owner's hardware checks:
"V3 motor wiring is fine. We hav a working system ." The coordinator's
reading, told to the owner in the same exchange: the owner accepts the V3
wiring as verified by the working machine, and the bench checks still open
are not going to be run; they are recorded as not run, with the owner's
statement in their place. That statement did not mention step 8, which was
not "not run" but had failed, so the owner was asked about it by itself.

**2026-12-08**, on step 8 ("Startup and shutdown states are safe"): **"V3
ENABLE: accept"**. The measured failure is a known limitation the owner
accepted; it is not measured again. It is not a gate waiver.

What the owner was told with the question, and a correction to it. The
coordinator said: "If the board hangs or is unplugged while 12 V stays on,
one motor may stay powered and get warm until you switch 12 V off", and
recommended keeping the point open until a resistance check (ENABLE to
3.3 V, about 4.7 kOhm). Read against the power design afterwards
(`hardware/electrical/v3/README.md` sections 4 and 8), that description was
too wide: the expander keeps its outputs through a restart or a hang of the
CYD, so the driver is on only from switching on until the firmware has
initialized the expander, and stays on when the firmware does not get that
far (it does not start, or a machine profile other than V3 is chosen) or
when the expander is reset later. The documents say it that way; the owner
is told of the correction in the session's report. It makes the limitation
narrower than what was accepted, not wider.

**Changed for it:** `hardware/electrical/v3/README.md` (step 8's status,
section 8's power-interruption row, section 12 item 8: the limitation, what
it means in use, the cause not established, the specification's point not
met by the owner's decision); `docs/KNOWN_LIMITATIONS.md` ("Deferred",
"Information needed next" item 5). No code, no source-set file.

**Where the escalation's two points stand.**

1. On the hardware: step 8 is accepted as a limitation. Not run, and by the
   owner's statement of 2026-12-07 not planned: the logic-analyzer part of
   step 10, step 13 (sustained motion at each validated rate; the limit of
   1,000 events/s stays provisional and the lag above about 720 events/s
   undiagnosed), step 15 (a bus fault during a move, on the hardware), step
   8a, and whether VREF was set (step 9). The coordinator also told the
   owner on 2026-12-08 that these keep the ticket open; that is put to the
   owner again in the session's report, with the intention to complete on
   the statement of 2026-12-07 once point 2 is done.
2. The two failed linked runs still need the one superseding run (the 33
   code files registered again, t2 with `--no-cache --build` in a build
   tree of its own). Not done on 2026-12-08: another request
   (REQ-CHAT-20261206-018) holds uncommitted code in the shared tree, and
   the run would test that work too. It is to be run when that is
   committed.

## Completion 2026-12-08: the superseding test run

Point 2 of the escalation is done. REQ-CHAT-20261206-018, whose uncommitted code
held it back, was committed (`7cc54f9`), and nothing of another request was
uncommitted in the tree. The request was claimed again and its 33 code files
were registered again, as the two failed runs list them (none had changed
owner, all still exist).

Run `20261208T230857-3870894`: `scripts/run_tests.py --tier t2 --request <file>
--no-cache --build`, PASS, 15 groups, nothing from the cache. Every group of
the two failed runs ran and passed: `scripts/unit` (the group that failed in
both), `sot_unit` (299 cases), `sot_integration` (99), `sot_simulator/gui`
(45, PASS and not FLAKY this time), `sot_image_regression`, `sot_web/browser`
(40), the three wiring groups, `sot_firmware/build` (PlatformIO), and the t0
checks; `sot_cad_v2` came in as a group of its own since November.

Deviation from what the escalation asked: the run used the shared build tree
`build/debug`, not one of its own. The reason for a tree of its own was
another request's uncommitted code in the shared tree; there was none. The
browser group runs `build/debug/sketch-o-tron-sim` whatever tree a run is given
(REQ-AUTO-20261208-004), so the shared tree is also the one in which that
group tests this run's build.

Point 1 is closed by the owner's statements, not by measurements: step 8 is
the accepted limitation of 2026-12-08; the logic-analyzer part of step 10,
step 13, step 15, step 8a and step 9's VREF record were not run and are not
planned (2026-12-07). They stay listed as not done in
`hardware/electrical/v3/README.md` sections 10 and 12 and in
`docs/KNOWN_LIMITATIONS.md`. The owner was told twice that this ticket would
be completed this way unless they wanted it kept open, and did not object;
completing it is not a gate waiver, and the gate decides.

## Traceability

REQ-CHAT-20261129-002 -> SOT-ELEC-007, SOT-ELEC-013, SOT-ELEC-014, SOT-ELEC-015, SOT-ELEC-016, SOT-ELEC-017, SOT-MOT-003, SOT-MOT-004, SOT-MOT-005, SOT-MOT-006, SOT-MOT-007, SOT-MOT-008, SOT-PROD-003, SOT-HAL-002 -> ADR-000209 -> WORK-000040 -> VER-000042

## Transitions

- 2026-11-29T17:00:32.773702+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-29T17:18:42.599830+00:00 active -> needs-review by agent-dev-20261123212513-b99e01: V3 is implemented and tested on the host (firmware MCP23017 backend, executor, electrical source set, docs); the gate fails only on pre-existing items (scripts/unit's two auto_ci_cd/ failures, the kiosk rapid-tap flake that fails 4/10 on the parent commit). Definition of done still needs the hardware: the board was not connected and the V3 hardware is not built, so the device timing, logic-analyzer waveforms, safe start-up checks and motor tests (hardware/electrical/v3/README.md section 10) and a measured step-rate limit are outstanding; plus the owner's A/B decision on auto_ci_cd/.
- 2026-12-09T03:10:57.303625+00:00 needs-review -> active by agent-dev-20261208201500-fe188f: The owner's decision of 2026-12-08 on checklist step 8: 'V3 ENABLE: accept'. Recording it in the V3 documents.
- 2026-12-09T03:12:43.196179+00:00 active -> needs-review by agent-dev-20261208201500-fe188f: The owner accepted checklist step 8 (ENABLE low on one driver before the firmware has initialized the expander) as a known limitation on 2026-12-08; it is in hardware/electrical/v3/README.md section 12 item 8 and docs/KNOWN_LIMITATIONS.md. Still needed before completion: the one test run that supersedes the two failed linked runs of 2026-11-29 (t2, --no-cache --build, the 33 code files registered again), which waits until REQ-CHAT-20261206-018's uncommitted code is out of the shared tree. The other bench checks (logic analyzer, steps 13, 15, 8a, VREF) are not run; the owner's statement of 2026-12-07 stands in their place.
- 2026-12-09T04:14:36.851914+00:00 needs-review -> active by agent-dev-20261208201500-fe188f
- 2026-12-09T04:14:45.634957+00:00 active -> completed by agent-dev-20261208201500-fe188f
