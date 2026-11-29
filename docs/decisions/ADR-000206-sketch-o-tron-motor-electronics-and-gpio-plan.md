# ADR-000206: Sketch-O-Tron motor electronics and GPIO plan: A4988 STEP/DIR on soldered ESP32 taps, ENABLE and step size on an MCP23017, 3.3 V logic

**Status:** ACCEPTED
**Date:** 2026-11-28
**Type:** architecture (hardware)
**Requirements:** `docs/requirements/sketch_o_tron_electrical.md` SOT-ELEC-001..007 (new); `docs/requirements/sketch_o_tron.md` SOT-PROD-003 (amended); `docs/requirements/sketch_o_tron_mechanical.md` SOT-MECH-004 (amended)
**Request:** REQ-CHAT-20261128-002
**Amends:** ADR-000204 decision 4 ("No motor GPIO is assigned"), for documentation only

## Context

The owner has selected the motor electronics and asked for a build-ready
wiring reference (`docs/ELECTRICAL_WIRING_SPEC.md`). The parts are:

* the ESP32-2432S028R (CYD);
* two A4988 carriers with bipolar steppers;
* an MCP23017;
* an LM2596;
* a 12 V jack, switch and supply.

The specification asks for dedicated ESP32 outputs for STEP and DIR. ENABLE
may be shared. The MCP23017 may not generate STEP pulses.

The CYD leaves almost nothing free. Display, touch, SD, backlight, the light
sensor, flash, the serial console and the strapping pins take nearly every
pin. On connectors, only P3 (IO21, IO22, IO35) and CN1 (IO27, IO22) are
reachable:

* IO35 is input only;
* IO27 is the backlight on the owner's board (verified);
* IO21 is the backlight on the manufacturer's schematic revision, and the
  firmware drives it as a second backlight pin today.

Four STEP/DIR outputs therefore cannot all come from connectors.

## Decision

1. **STEP and DIR from four soldered taps** of on-board peripherals the
   firmware does not use:
   * IO4, IO16 and IO17 at the RGB LED's cathodes (STEP_X, DIR_X, STEP_Y);
   * IO26 at the speaker amplifier's input resistor (DIR_Y).

   None is a strapping, flash or console pin. Each is marked provisional
   until continuity is checked on the board.
2. **I2C on P3:** IO21 SDA, IO22 SCL and the expander interrupt on IO35 (an
   input). IO21 is provisional: the firmware must stop driving it on the
   IO27-backlight board first (follow-up request).
3. **The MCP23017 (0x20, 3.3 V) drives the shared ENABLE (GPA0) and MS1–MS3
   (GPA1–GPA3) of both drivers.**
   * A 10 kΩ pull-up holds ENABLE in "outputs off" until the firmware
     enables the drivers.
   * The A4988's own pull-downs give full step while the expander pins are
     still inputs.
   * GPB0–GPB3 are reserved for end-stops and buttons; the rest are spare.
4. **3.3 V logic.** The A4988's VDD and the MCP23017's VCC come from the
   CYD's 3.3 V (CN1-1), so all logic levels match the ESP32 and the I2C
   pull-ups go to 3.3 V.
5. **Power.** The chain is 12 V jack, fuse T2A, switch, then a rail to the
   two VMOT pins and the LM2596. The LM2596 is set to 5.0 V and feeds the
   CYD's P1 VIN through a 1N5819 that blocks back-feed from USB. A bulk
   capacitor of 100 µF sits at each driver. Grounds form a star.
6. **One source.** `hardware/electrical/wiring.py` holds every component,
   pin, net and wire and generates the schematic, tables, wire list and
   layout. Its `check` command is a test (suite `sot_electrical`). It proves:
   * every pin is accounted for;
   * every net is joined by the wire list;
   * the board and datasheet rules hold;
   * no 12 V reaches a logic part.
7. **Documentation only.** The firmware drives no pin of this plan. A
   separate request implements the A4988 + MCP23017 driver behind
   `core/hal/hal.h` and verifies it on the device (REQ-AUTO-20261128-001).

## Alternatives rejected

* **STEP/DIR on IO22, IO27 and the serial pins.** IO27 is this board's
  backlight. IO1/IO3 are the serial console and programming port, which
  the project uses for every device check (`firmware/devtool.py`).
* **STEP through the MCP23017.** The specification forbids it. I2C latency
  and jitter are also far too large for step timing.
* **Borrowing the SD card's pins.** The firmware stores jobs and settings on
  LittleFS and the SD slot remains a product feature (SOT-STO). The SD pins
  include strapping pin IO5.
* **5 V logic (A4988 VDD and MCP23017 at 5 V).** The A4988 high threshold
  would be 3.5 V, above a 3.3 V GPIO. The I2C pull-ups would put 5 V on the
  ESP32's pins.
* **Separate ENABLE per driver.** Not needed: both axes draw together and
  are enabled together. One line saves an expander pin and a pull-up. The
  specification allows "shared".

## Conflict recorded

`AGENTS.md` (Repository Constraints, "Hardware only through
`core/hal/hal.h`") says: "No motor GPIO, driver chip or battery hardware is
assigned or assumed anywhere". It cites SOT-PROD-003, which was written
before the hardware was selected. This request is the owner's instruction to
select and document that hardware. Following the conflict rule:

* SOT-PROD-003 is amended: the software and firmware still assume and
  assign nothing, and the wiring reference documents the plan;
* SOT-ELEC-007 keeps the firmware free of these pins until a driver request.

`AGENTS.md` is a protected file. Its wording, and the message of the
`devsys.json` invariant `no-motor-gpio` ("until the hardware is selected"),
are left to a PROCESS-CHANGE request for human review, filed with this
change (REQ-AUTO-20261128-002). Until that request is decided, the firmware side of the constraint
holds unchanged.

## Consequences

* The motor firmware has a defined target. It needs:
  * pins IO4, IO16, IO17, IO26 (STEP/DIR);
  * an I2C bus on IO21/IO22 with the expander at 0x20 and its interrupt on
    IO35;
  * ENABLE active low on GPA0, step size on GPA1–GPA3.
* The RGB LED and the speaker cannot be used for anything else. The LED
  glows while STEP or DIR is low.
* On the IO27-backlight board, IO21 must no longer be driven as a backlight.
  A board whose backlight is on IO21 cannot use this plan unchanged.
* The CAD's electronics space must take the modules. Their sizes are to be
  checked on the parts (SOT-MECH-004); no printed part changes with this
  decision.
