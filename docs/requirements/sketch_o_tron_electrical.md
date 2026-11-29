# Sketch-O-Tron — Electrical Wiring Requirements

**Specification:** `docs/ELECTRICAL_WIRING_SPEC.md` (the owner's text, kept
verbatim) ·
**Implementation:** `hardware/electrical/` (`wiring.py` is the single source;
`wiring_diagram.svg`, `connections.md` and `layout.svg` are generated from it;
procedures and the power-up checklist are in its `README.md`) ·
**Decision:** ADR-000206 ·
**Request:** REQ-CHAT-20261128-002

These requirements cover the electrical wiring reference for the selected
motor electronics: a 12 V supply, two A4988 driver carriers with bipolar
steppers, an MCP23017 I2C expander, an LM2596 buck converter, a fuse, a
switch and a barrel jack around the ESP32-2432S028R. Software behaviour is
owned by `sketch_o_tron.md`, the printed attachment by
`sketch_o_tron_mechanical.md`. The reference is a **draft**: it has not been
built or powered, and the items in section 9 of the README must be checked
on the actual parts first.

## SOT-ELEC-001 — One source, complete and consistent

The schematic, the connection tables (CYD GPIOs, each A4988, the MCP23017,
power distribution, the wire list, every component) and the layout are
generated from one data file. Every pin of every component is either in a
net or listed as deliberately free with its reason. The wire list joins every
net, so the schematic and the tables cannot disagree. The schematic uses
reference designators, actual pin names, colour-coded rails (red positive,
black ground, blue I2C, distinct colours for STEP, DIR, ENABLE, MS and the
coils), junction dots, crossings drawn as hops, signal labels and a legend.

*Verification:* `python3 hardware/electrical/wiring.py check` (suite
`sot_electrical`); the generated `wiring_diagram.png` reviewed.

## SOT-ELEC-002 — Power architecture and safety

12 V enters through the barrel jack, an input fuse and the master switch onto
one rail. That rail feeds only the two A4988 VMOT pins and the LM2596's
input; no CYD or MCP23017 pin is on it. The LM2596 is set to 5.0 V with
nothing connected and feeds the CYD's 5 V input (P1 VIN) through a Schottky
diode that blocks back-feed from USB. The A4988 logic and the MCP23017 run
from the CYD's 3.3 V. All grounds are common and meet at one star point. The
reference states the following, and the parts that cannot be confirmed from
documents are flagged:

* the fuse rating;
* the jack polarity and how to check it;
* the switch's position and required rating;
* wire gauges;
* the separation of motor power from logic wiring;
* the estimated currents;
* the supply rating.

*Verification:* `wiring.py check`: 12 V reaches no logic part, and the
supply limits of the A4988 and MCP23017 hold. README sections 1, 4 and 5.

## SOT-ELEC-003 — A4988 drivers

Each driver has a pin-by-pin table. RESET and SLEEP are tied together to the
logic supply (normal operation). A bulk capacitor of at least 47 µF (fitted:
100 µF 35 V) sits across VMOT and GND at the module itself. ENABLE is pulled
to "outputs off" so the drivers stay off while the CYD boots. The current
limit procedure follows the A4988 datasheet (`VREF = 8 × I × RCS`, with RCS
read on the module) and the carrier's documentation (heat, full-step 70 %).
How to identify a motor's coil pairs with a multimeter is described.
Connecting or disconnecting a motor while powered is forbidden.

*Verification:* `wiring.py check`: RESET–SLEEP tie, capacitor value and
placement, ENABLE pull-up, VMOT range, and the logic threshold against
3.3 V. README section 2.

## SOT-ELEC-004 — CYD GPIO plan

STEP and DIR for both motors come from ESP32 GPIOs, never from the expander.
Each assigned GPIO is checked against the board:

* not a flash pin;
* not a strapping pin;
* not the serial console;
* not input-only when used as an output;
* not IO27, the owner's board's backlight;
* not a display, touch or SD pin of `firmware/include/board.h`.

A pin that is reached by soldering to the board, or that the firmware uses
today, is marked provisional together with what must be checked or changed
first. The GPIO table lists each pin's location, signal, destination,
direction, purpose and status.

*Verification:* `wiring.py check` (reads `board.h`); `connections.md`
section B.

## SOT-ELEC-005 — MCP23017 expander

The expander is an I2C peripheral of the CYD, at 3.3 V. Its address is
fixed by A0–A2 (0x20 with all three at ground), and RESET is biased. SDA and
SCL have pull-ups, fitted only where the module lacks them. INTA goes to an
input pin and stays push-pull, with the ports mirrored. Its outputs carry
the drivers' shared ENABLE and MS1–MS3. Inputs are reserved for end-stops
and buttons and the remaining pins are spare. All 26 pins are in the table.

*Verification:* `wiring.py check`: supply range, 3.3 V bus, address pins and
RESET biased, ENABLE driven by the expander. `connections.md` section D.

## SOT-ELEC-006 — Nothing invented

No pin assignment, module specification, current rating or electrical
characteristic is presented as confirmed unless it comes from a datasheet,
the board's schematic or a measurement on the owner's board. Unknowns are
flagged as provisional and listed for verification before power. Sources are
named. Current figures are labelled estimates.

*Verification:* `wiring.py check` lists the provisional GPIOs; README
sections 9 and Sources; the components table marks each part confirmed or
provisional.

## SOT-ELEC-007 — The firmware follows, it does not lead

Documenting the wiring assigns no pin in the firmware. The firmware drives
no pin of this plan until a separate request implements an A4988 + MCP23017
driver behind `core/hal/hal.h` and verifies it on the device. That request
keeps step generation in `MotionEngine::advance()`, and the drivers are off
until a motion starts. IO21 is used as SDA only after the firmware stops
driving it as a second backlight on the owner's board.

*Verification:* invariant `no-motor-gpio` (`devsys.json`); the follow-up
requests REQ-AUTO-20261128-001 (motor firmware, IO21) and
REQ-AUTO-20261128-002 (process change for the `AGENTS.md` wording); README
section 8.
