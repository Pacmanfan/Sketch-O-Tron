# ADR-000210: V3 A4988 step size hard-wired to half step; the six expander lines for MS1–MS3 become spare

**Status:** ACCEPTED
**Date:** 2026-11-29
**Type:** architecture (hardware, firmware)
**Requirements:** `docs/requirements/sketch_o_tron_electrical.md` SOT-ELEC-014, SOT-ELEC-015, SOT-ELEC-016 (amended)
**Request:** REQ-CHAT-20261129-005
**Amends:** ADR-000209 decisions 1 and 2 (MS1–MS3 from the MCP23017)

## Context

In V3 (ADR-000209) each A4988's MS1–MS3 came from the MCP23017, on GPA6,
GPA7 and GPB0–GPB3. The firmware only ever wrote one fixed step size (full
step) at start-up, so six expander lines and six wires did nothing useful.
The owner asked whether they are needed. The owner also asked for the
precision at full and half step.

These figures were given in chat; they are estimates, not measurements:

* they assume a 1.8° motor (not confirmed), the 49/39 gears of the CAD, and
  about 30–34 mm of stylus travel per knob turn (unverified);

| | Full step | Half step |
|---|---|---|
| stylus travel per step | 0.12–0.14 mm | 0.06–0.07 mm |

* the printed gears' backlash is about one half step;
* the toy's own reversal backlash, about 1.5–2 mm, dominates.

The owner chose half step.

## Decision

1. **Wiring.** On each driver, MS1 is jumpered to VDD (+3.3 V), and MS2 and
   MS3 to GND (logic). This is half step (A4988 table 1).
   * The step size no longer depends on software: it is half step from
     power-up.
   * Each driver's signal cable from the expander carries STEP, DIR and
     ENABLE: 3 wires instead of 6.
2. **Firmware.**
   * `McpMotionOutput` no longer writes a step size. `initialize()` takes no
     arguments, and `setMicrostepping` and the `Microstep` type are removed.
   * GPA6, GPA7 and GPB0–GPB3 are `SPARE_*` outputs, written low, in the
     `v3pins` table. GPA7 stays an output, as the datasheet requires.
   * Port B has no motion-owned bit (`kMotionB = 0`).
   * `kStepDivision = 2` records the step size the firmware and the machine
     profile assume.
3. **Check.** `hardware/electrical/v3/wiring.py`:
   * requires MS1–MS3 to sit on a rail, jumpered to the driver's own VDD or
     GND (logic);
   * reads `kStepDivision` and fails if the wired pattern is a different
     step size;
   * has a new self-test case: MS1 left low, which is full step.
4. **Calibration.** The machine profile's `steps_per_unit` counts half
   steps. The V3 rate limit (1,000 events/s, provisional) is unchanged, so
   at that limit the stylus moves half as fast as it would at full step:
   about 60–68 mm/s, estimated.

## Alternatives rejected

* **Full step (MS1–MS3 open or to GND).**
  * It needs half the I2C traffic and gives twice the speed at the same
    limit.
  * But at the low speeds the toy needs it is rougher and noisier, and more
    prone to resonance and missed steps.
  * The precision gain of half step is small; its smoothness is the reason.
* **Keeping MS1–MS3 on the expander.** It allows changing the step size in
  software, which no current function needs. It costs six lines and six
  wires.
* **Finer microstepping (1/4 or more).** It is far finer than the toy's
  backlash, and it multiplies the I2C writes per unit of travel.

## Consequences

* The freed lines (GPA6, GPA7, GPB0–GPB3) can take limit switches or
  buttons later; GPA7 only as an output.
* The V3 schematic, connection tables, README and requirements are
  updated. Two wires fewer per driver; six jumpers on the drivers.
* Nothing is built yet. The step size and the travel per step are to be
  confirmed on the hardware:
  * the motor's step angle;
  * one knob turn measured on the toy.
