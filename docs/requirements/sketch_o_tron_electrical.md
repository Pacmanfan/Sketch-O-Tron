# Sketch-O-Tron — Electrical Wiring Requirements

**Specifications:** the owner's texts, kept verbatim:
`docs/ELECTRICAL_WIRING_SPEC.md` (V1), `docs/ELECTRICAL_V2_SPEC.md` (V2) and
`docs/ELECTRICAL_V3_SPEC.md` (V3, current) ·
**Implementation:** `hardware/electrical/v3/` (V3: `wiring.py`). V1
(`hardware/electrical/`) and V2 (`hardware/electrical/v2/`) are kept
unchanged for comparison. All three share the engine
`hardware/electrical/wirelib.py`. Each revision's schematic, connection
tables and layout are generated from its own `wiring.py`; the procedures
are in each revision's `README.md` ·
**Decisions:** ADR-000206 (V1), ADR-000208 (V2, superseded), ADR-000209 (V3) ·
**Requests:** REQ-CHAT-20261128-002 (V1), REQ-CHAT-20261129-001 (V2,
rejected as superseded), REQ-CHAT-20261129-002 (V3)

These requirements cover the electrical wiring reference for the selected
motor electronics: a 12 V supply, two A4988 driver carriers with bipolar
steppers, an MCP23017 I2C expander, an LM2596 buck converter, a fuse, a
switch and a barrel jack around the ESP32-2432S028R. Software behaviour is
owned by `sketch_o_tron.md` (the V3 motion output: SOT-MOT-003..008), the
printed attachment by `sketch_o_tron_mechanical.md`. The references are
**drafts**: none has been built or powered, and the items each README lists
must be checked on the actual parts first.

Scope of each requirement:

* SOT-ELEC-001, 002, 003 and 006 apply to every revision.
* SOT-ELEC-004 and 005 describe V1's GPIO plan and expander allocation.
* SOT-ELEC-008..012 describe V2, which the owner superseded.
* **V3 is current: SOT-ELEC-013..017.** In V3 the owner decided that STEP and
  DIR come from the MCP23017. The earlier rules "STEP and DIR never come
  from the expander" (SOT-ELEC-004, SOT-ELEC-011) therefore apply to V1 and
  V2 only.
* SOT-ELEC-007 is amended: V3 implements the firmware driver.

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

Documenting a wiring assigns no pin in the firmware. The firmware drives a
plan's pins only once a request implements and tests a driver for it
behind `core/hal/hal.h`. V1's and V2's pins were never driven. V3
(REQ-CHAT-20261129-002) implements the MCP23017 backend
(SOT-MOT-003..008):

* step generation stays in `MotionEngine::advance()`;
* the drivers are off until a motion starts;
* the CYD drives no STEP or DIR pin.

The backend is verified in the tests and the simulator. Its verification
on the device needs the built hardware (`hardware/electrical/v3/README.md`
section 10).

*Verification:* invariant `no-motor-gpio` (`devsys.json`); `sot_unit`
(`mcp_*`, `executor_*`), `sot_integration` (`mcp_motion_*`, `app_*mcp*`);
`firmware/mcp_check.py` on the board.

## SOT-ELEC-008 — V2 is its own source set; V1 is preserved

V2 lives in `hardware/electrical/v2/`, with its own data and drawing in
`v2/wiring.py`. It generates the V2 schematic, the connection tables, the
pin allocation with the audit and the V1/V2 comparison, and the layout.
V1 and V2 share one engine (`wirelib.py`: drawing primitives, wire list,
connectivity proof, tables), not two copies. V1's generated outputs stay
byte-for-byte unchanged, and V1's own check keeps passing. V2's check fails
when a committed output differs from what the source generates. A
self-test breaks the design in known ways and requires the check to reject
each one.

*Verification:* `python3 hardware/electrical/v2/wiring.py check` (suite
`sot_electrical_v2`: rules, generated files current, V1 check, self-test);
`python3 hardware/electrical/wiring.py check` (suite `sot_electrical`).

## SOT-ELEC-009 — The CYD is wired only at its connectors

V2 connects to the CYD only through P1 (VIN, GND), P3 (IO21 SDA, IO22 SCL,
GND) and CN1 (3.3 V). Nothing is soldered to the board. No pin of the RGB
LED (IO4, IO16, IO17) or the speaker (IO26) is used, nor any strapping,
flash, serial-console, display, touch, microSD or backlight pin, nor an
input-only pin as an output. An audit lists every GPIO of the module: its
board function, where it can be reached, whether it is input-only or a
strapping pin, what `board.h` assigns to it, its V1 and V2 use and whether
it can take external wiring. The audit must agree with `board.h`. Any
remaining CYD connection is justified in the tables. If the audit ever
shows an output-capable connector pin left over, direct STEP/DIR from the
CYD must be reconsidered.

*Verification:* `v2/wiring.py check`; `v2/pin_allocation.md` sections 1–2;
`v2/connections.md` section A.

## SOT-ELEC-010 — The MCP23017 is the I/O hub

The expander (0x20, 3.3 V from the CYD) carries every low-speed control and
input:

* each driver's ENABLE, with its own pull-up holding that driver off until
  the firmware enables it;
* each driver's MS1–MS3;
* the reserved inputs (X and Y limits, STOP, auxiliary button, spares),
  which are not fitted and are left unconnected.

For every one of its 16 GPIOs the table states the direction, the active
level, the pull-up or pull-down, the state at reset, the connected part, the
firmware function and whether the hardware is fitted. GPA7 and GPB7 are used
only as outputs (datasheet revision D). A0–A2 and RESET are biased, and a
100 nF capacitor decouples VCC at the module. SDA and SCL have pull-ups to
3.3 V. The interrupt outputs are wired only when a fitted input needs them.
The firmware start sequence latches ENABLE off before it makes the pins
outputs.

*Verification:* `v2/wiring.py check`; `v2/connections.md` section B;
`v2/pin_allocation.md` section 4.

## SOT-ELEC-011 — STEP and DIR keep deterministic timing

STEP and DIR never come from the expander. In V2 the CYD has no output pin
left for them, so they come from a motion controller (A6) on the same I2C
bus. A6 is a Raspberry Pi Pico, proposed, with an ESP32-C3 board as the
alternative. It plays out the step events that the CYD's
`MotionEngine::advance()` computes, with hardware timing. The CYD keeps the
motion planning and every step decision (SOT-HAL-002).

The alternatives are compared by complexity, cost, firmware, timing and
wiring:

* CYD taps;
* the expander;
* the microSD pins;
* the serial pins;
* two motion-controller boards;
* a controller replacing the expander;
* smart drivers.

A6 is a proposal. Nothing of it is bought, wired or programmed, and no
firmware for it is written, until the owner approves it.

*Verification:* `v2/wiring.py check` (STEP/DIR nets driven by one A6 pin
each, no expander or CYD member); `v2/README.md` sections 3 and 6.

## SOT-ELEC-012 — V2 power is verified and documented

The V2 power architecture keeps V1's chain:

* 12 V jack, T2A fuse and switch, to the two VMOT pins (100 µF at each
  module) and the LM2596 only;
* the LM2596 set to 5.0 V, into P1 VIN through a 1N5819;
* the CYD's 3.3 V for the expander and the drivers' logic;
* a ground star.

V2 adds a second 1N5819 from the CYD's 5 V input to A6's VSYS (1.8–5.5 V).
A6's own 3.3 V output stays unconnected, so +3V3 has exactly one source.
No 12 V or 5 V reaches a logic input. The README verifies each rail
against its datasheet limit:

* why the LM2596 + 1N5819 arrangement is intentional;
* the AMS1117 dropout;
* the 3.3 V logic compatibility of the A4988 (VIH 2.31 V);
* the RESET–SLEEP tie;
* decoupling;
* grounding and return paths;
* I2C length and pull-ups;
* connectors, separation, strain relief;
* the warning never to connect or disconnect a motor while powered.

*Verification:* `v2/wiring.py check` (rails, single 3.3 V source, A6 supply,
capacitor placement); `v2/README.md` sections 7, 8 and 10.

## SOT-ELEC-013 — V3 is its own source set; the CYD is wired only at its connectors

V3 lives in `hardware/electrical/v3/` and has its own data and drawing in
`v3/wiring.py`, which generates:

* the schematic;
* the connection tables;
* the pin allocation, with the V1/V2/V3 comparison;
* the layout.

V1 and V2 stay unchanged and keep passing their own checks. The CYD connects
only through P1 (VIN, GND), P3 (IO21 SDA, IO22 SCL, GND) and CN1 (3.3 V). No
CYD pin is on a net with an A4988 input, and no on-board LED, speaker,
strapping, flash, serial, display, touch, microSD or backlight pin is used.
The V3 check fails when a committed output differs from what the source
generates. Its self-test breaks the design in known ways and requires each
one to be rejected.

*Verification:* `python3 hardware/electrical/v3/wiring.py check` (suite
`sot_electrical_v3`); `v3/pin_allocation.md` section 1; `v3/connections.md`
section A.

## SOT-ELEC-014 — Every STEP and DIR comes from the MCP23017, on one port

STEP_X, STEP_Y, DIR_X and DIR_Y are MCP23017 outputs (GPA0-GPA3), all on
port A, so one OLATA byte changes both STEP outputs. Each driver's ENABLE
also comes from the expander. Its MS1-MS3 are wired on the driver for half
step: MS1 to VDD, MS2 and MS3 to GND (logic) (REQ-CHAT-20261129-005,
ADR-000210). The firmware's assumed step size (`kStepDivision`) matches the
wiring. Neither driver takes any input from the CYD.

*Verification:* `v3/wiring.py check`; the schematic (all STEP/DIR lines
start at A4).

## SOT-ELEC-015 — The allocation is complete and agrees with the firmware

The table of the 16 expander pins states for each one:

* the signal;
* the direction;
* the destination;
* the active state;
* the default state after reset;
* the pull-up or pull-down;
* the firmware function and the firmware constant;
* whether the hardware is fitted.

The allocation is the owner's, kept. GPB4-GPB6 (limits, aux input) and GPB7
(aux output) are reserved and unconnected. GPA6, GPA7 and GPB0-GPB3, which
drove MS1-MS3 until REQ-CHAT-20261129-005, are spare outputs, held low and
unconnected. GPA7/GPB7 are used only as outputs. The check reads the following and fails when they differ from the
schematic:

* the firmware's `v3pins`, `mcp::kAddress` and `kIoconValue`
  (`core/hal/mcp23017.h`);
* `SOT_MOTOR_SDA/SCL/I2C_HZ` (`firmware/include/board.h`).

*Verification:* `v3/wiring.py check`; `v3/connections.md` section B;
`v3/pin_allocation.md` section 4.

## SOT-ELEC-016 — Safe states do not depend on software

Whenever the expander's pins are inputs (power-up, its reset, an I2C
failure that resets it, a loose cable), the drivers' inputs sit at safe
levels set by resistors:

* ENABLE_X/Y have 4.7 kOhm pull-ups to +3.3 V (driver off);
* STEP_X/Y and DIR_X/Y have 10 kOhm pull-downs at the driver (no stray
  step, defined direction);
* MS1-MS3 are wired, not driven: half step from power-up;
* the expander's RESET is biased.

The firmware writes the safe latches before it makes any pin an output. If
the CYD restarts or the bus fails, the expander holds its last outputs, and
no new edge is possible without an I2C write.

The master switch S1 removes motor power without the CYD or the bus. No
software-polled input is presented as an emergency stop.

*Verification:* `v3/wiring.py check` (pull-up and pull-down presence and
placement); `mcp_init_writes_safe_latches_before_any_pin_becomes_an_output`,
`mcp_verify_detects_a_chip_reset_and_the_drivers_fall_off`; the V3 power-up
checklist (README section 10).

## SOT-ELEC-017 — The 400 kHz bus and the rest of the electrical design

The I2C bus runs at 400 kHz at 3.3 V; the 1.7 MHz mode is not used. R1/R2
are 2.2 kOhm pull-ups, and with the module's own the total stays at or above
1.1 kOhm (3 mA sink). C3 (100 nF) decouples VCC at the module, and the bus
is kept under about 30 cm. The power architecture is V1's, unchanged.
A4988 logic runs at 3.3 V (VIH 2.31 V), and RESET is tied to SLEEP. The
README gives the physical wiring guidance:

* connectors;
* routing;
* separating motor wiring from logic;
* grounding;
* decoupling;
* strain relief.

*Verification:* `v3/wiring.py check` (pull-up value against bus speed and
sink current, decoupling placement, rails); `v3/README.md` sections 4, 8
and 9.
