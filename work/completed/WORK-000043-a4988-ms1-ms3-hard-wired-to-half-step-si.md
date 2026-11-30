# WORK-000043: A4988 MS1-MS3 hard-wired to half step; six expander pins freed

**Test-Run:** 20261129T231239-2481431
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-29-ms1-ms2-ms3-on-both-a4988-boar-req-chat-20261129-005.md
**Requirements:** SOT-ELEC-014, SOT-ELEC-015, SOT-ELEC-016, SOT-MOT-003
**Evidence:** VER-000045
**Test-Suites:** sot_electrical_v3, sot_unit, sot_integration

## Scope

The owner asked whether MS1/MS2/MS3 on both A4988 boards need their connections, and for the precision at full and half step. Recommendation given: half step. Owner: "yes" — hard-wire MS1 to 3.3 V and MS2/MS3 to GND on both drivers, freeing six expander pins.

## Implementation

- **Firmware and core:**
  - `core/hal/mcp23017.h/.cpp`: the v3pins entries MS1_X..MS3_Y are now SPARE_A6, SPARE_A7, SPARE_B0..B3; kSpareA/B and kMotionB = 0 are added; `kStepDivision = 2`; `Microstep`, `microstepFromInt`, `msBits` and `setMicrostepping` are removed; `initialize()` takes no arguments and writes the spare outputs low.
  - `core/motion/mcp_stepper.*`: the microstep config is removed.
  - `firmware/src/esp_mcp.cpp`: the call sites are updated.
  - Comments updated in `mcp23017_model.h`, `settings.h` and `board.h`.
- **Tests:**
  - `test_mcp.cpp`: the constants test checks the spare masks, kMotionB and kStepDivision; init now expects only the ENABLE bits; `mcp_microstepping_follows_the_a4988_table` is replaced by `mcp_spare_pins_stay_low_outputs_through_motion`.
  - `test_mcp_motion.cpp`: port B is checked for no motion bit.
- **Schematic** (`hardware/electrical/v3/wiring.py`):
  - GPA6, GPA7 and GPB0-GPB3 are spare outputs (reserved, unconnected).
  - On each driver, MS1 is jumpered to VDD (+3V3 net) and MS2/MS3 to GND (logic); the MS signal class is removed.
  - New rule: each MS pin sits on a rail, jumpered to the driver's own VDD/GND, and the A4988 table gives the firmware's kStepDivision (parsed from mcp23017.h).
  - The CYD rule is narrowed to STEP/DIR/ENABLE (MS now sits on the rails).
  - Drawing, legend, tables, layout and comparison updated. New self-test case: MS1 left low.
  - Outputs regenerated.
- **Documentation:**
  - ADR-000210 (amends ADR-000209), with its decisions.txt row.
  - SOT-ELEC-014/015/016 amended.
  - v3 README, HARDWARE_ABSTRACTION.md and PERFORMANCE.md updated.

## Tests

- `python3 hardware/electrical/v3/wiring.py check`: 0 errors; 6 of 6 generated files current; 10 of 10 broken designs rejected.
- t2 run 20261129T231239-2481431: PASS. Unit 135, integration 55, simulator 24, image regression 4 and browser 17 cases; the firmware build; the V1/V2/V3 wiring checks; structure, drift, doc-integrity and invariant audits.

## Regression impact and documentation

- The machine profile's steps_per_unit now counts half steps (still uncalibrated).
- The provisional rate limit is unchanged per event, so it is half the physical speed.
- Nothing is built. The motor's step angle and the travel per knob turn are to be measured.

## Traceability

REQ-CHAT-20261129-005 -> SOT-ELEC-014, SOT-ELEC-015, SOT-ELEC-016, SOT-MOT-003 -> WORK-000043 -> evidence (pending)

## Transitions

- 2026-11-30T04:08:41.462013+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-30T04:14:15.352383+00:00 active -> completed by agent-dev-20261123212513-b99e01
