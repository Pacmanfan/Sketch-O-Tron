# ADR-000208: Sketch-O-Tron V2 electrical architecture: the MCP23017 as the I/O hub, the CYD wired only at its connectors, STEP/DIR from a proposed motion controller on the I2C bus

**Status:** SUPERSEDED by ADR-000209 (V3), 2026-11-29. The owner replaced V2's proposed motion controller with STEP/DIR from the MCP23017 (REQ-CHAT-20261129-002); V2 was never built. Kept as history.
**Date:** 2026-11-29
**Type:** architecture (hardware, documentation)
**Requirements:** `docs/requirements/sketch_o_tron_electrical.md` SOT-ELEC-008..012 (new), SOT-ELEC-001 (scope: both revisions)
**Request:** REQ-CHAT-20261129-001 (owner's prompt: `docs/ELECTRICAL_V2_SPEC.md`)
**Supersedes when accepted:** ADR-000206 decisions 1–3 (V1's GPIO plan and expander allocation); ADR-000206 stays the record of V1

## Context

V1 (ADR-000206) took STEP and DIR from four wires soldered to the CYD's RGB
LED (IO4, IO16, IO17) and speaker input (IO26). The owner rejected that. The
owner asked for a V2 in which:

* the MCP23017 is the central low-speed I/O device;
* the CYD has a minimal, connector-based interface (SDA, SCL, 3.3 V, GND);
* STEP stays deterministic and never goes through the expander;
* a dedicated motion controller is evaluated separately if direct pins are
  not practical.

The audit (`hardware/electrical/v2/pin_allocation.md`) found the following:

* The board's connectors reach IO21, IO22, IO35 (P3), IO27, IO22 (CN1) and
  the serial pins (P1).
* IO35 is input only.
* IO27 is the backlight on the owner's board (verified).
* IO1/IO3 are the serial console that every device check uses.
* The only output-capable free pins are IO21 (provisional: the firmware
  drives it as a second backlight) and IO22. The I2C bus needs both.

So no CYD pin is left for STEP or DIR without the LED, the speaker, the
microSD slot or the serial console.

The firmware assigns no motor or expander pin, and has no A4988 or
MCP23017 code. `MotionEngine::advance()` runs every 1 ms in the motion task
and emits each millisecond's steps back to back.

## Decision

1. **V2 is a separate source set; V1 is preserved.**
   * `hardware/electrical/v2/wiring.py` holds V2's data and drawing and
     generates the schematic, connection tables, pin allocation and V1/V2
     comparison, and the layout.
   * V1 and V2 share one engine, `hardware/electrical/wirelib.py`, which was
     moved out of V1's `wiring.py`. V1's outputs are byte-for-byte
     unchanged.
   * V2's check covers four things: the rules, that the generated files are
     current, that V1 still passes its own check, and a mutation self-test
     (suite `sot_electrical_v2`).
2. **The CYD is wired only at its connectors: 6 wires, 2 signal lines.**
   * P1 VIN/GND for power;
   * P3 IO21 SDA, IO22 SCL and GND for the I2C bus;
   * CN1 3.3 V for the logic rail.

   Nothing is soldered to the board, and the LED, speaker, microSD, display
   and touch keep their functions. IO35 is not wired: no input is fitted,
   and inputs are polled.
3. **The MCP23017 (0x20) is the I/O hub.**
   * Port A carries each driver's ENABLE and MS1–MS3 on separate lines:
     X on GPA0–3, Y on GPA4–7. Each ENABLE has its own 4.7 kΩ pull-up, so
     the drivers are off from power-on until the firmware enables them.
   * GPB0–3 are reserved for limits, STOP and an auxiliary button (none
     fitted). GPB4–6 are spare inputs. GPB7 is a spare output, because the
     datasheet's revision D allows GPA7/GPB7 only as outputs.
   * C3 100 nF decouples the expander at the module.
   * The firmware latches ENABLE off before it makes the pins outputs, on
     every start: the expander's RESET is only pulled up, so it keeps its
     state across a CYD restart.
4. **STEP and DIR come from a motion controller on the I2C bus: proposed.**
   * The recommended part is a Raspberry Pi Pico (RP2040) at 0x30. Its PIO
     state machines produce exact pulse timing. Its pins are GP4/GP5 for
     I2C and GP10–GP13 for STEP/DIR.
   * It is powered from the CYD's 5 V input through a second 1N5819 (D2) into
     VSYS. Its own 3.3 V output stays unconnected.
   * The CYD keeps the motion planning and every step decision. A6 is a
     timed output stage that plays out the steps `advance()` emits.
   * An ESP32-C3 board is the alternative.
   * **Nothing of A6 is bought, wired or programmed until the owner approves
     it.**
5. **Power is otherwise unchanged and verified** (`v2/README.md` section 7):
   * the 12 V jack, T2A fuse and switch;
   * VMOT on both drivers with 100 µF at each;
   * the LM2596 at 5.0 V through a 1N5819 into P1 VIN (intentional: it
     blocks USB back-feed and gives the CYD the same 4.7 V as USB);
   * 3.3 V logic from the CYD's regulator as the single source;
   * RESET tied to SLEEP;
   * a star ground, with the logic grounds carried in the I2C cable.

## Alternatives rejected

* **Direct CYD GPIOs on the LED and speaker taps (V1).** The owner rejected
  them.
* **STEP or DIR through the MCP23017.** The specification forbids it. Each
  pulse would need two I2C writes of about 0.3 ms at 100 kHz, on a shared bus
  with scheduler jitter.
* **The microSD pins.** The slot is a product feature, IO5 is a strapping
  pin, and the wires would be soldered at the slot.
* **The serial pins.** The console and USB programming would be lost, and
  IO3 is driven by the CH340.
* **The motion controller replacing the expander.** It would need fewer
  parts, but the owner's architecture keeps the expander as the hub. It
  stays a possible later simplification.
* **Smart drivers with their own motion controller (TMC5160 over SPI).**
  They would replace the owner's A4988s and need SPI pins the CYD lacks.
* **Shared MS1–MS3 and a shared ENABLE.** They would work electrically.
  Separate lines cost no extra wire, keep the drivers independent, and let
  one axis be released alone.
* **Driving SLEEP from the expander.** The carrier's SLEEP pull-up value is
  undocumented, so an "asleep at reset" pull-down scheme could sit at an
  undefined level. The ENABLE pull-ups already give the safe state.
* **Wiring INTA to IO35.** No input is fitted, so it would be a CYD
  connection without a reason.

## Consequences

* V2 is complete as documentation, and its checks pass. The machine has no
  approved motor wiring until the owner decides on A6: V1's taps are
  rejected and V2 needs the part.
* The motor-firmware follow-up (REQ-AUTO-20261128-001) gets a revised target
  if A6 is approved: an MCP23017 driver plus a step link to A6 behind
  `IStepperDriver`, with steps still only from `MotionEngine::advance()`;
  freeing IO21 stays the first step. A follow-up note on that request
  records this.
* The CYD still defines no motor GPIO, so the `no-motor-gpio` invariant and
  SOT-ELEC-007 hold unchanged.
* V1 findings corrected in V2:
  * GPB7 listed as an input;
  * no expander decoupling;
  * a 10 kΩ ENABLE pull-up against an unknown carrier pull-down;
  * an interrupt wire with no input.

  V1's files are not edited; they remain the historical reference.
* No printed part changes. The Pico's place in the body is to be checked
  against the CAD before building.
