# Sketch-O-Tron V2 — electrical architecture (proposed, superseded)

> **Superseded by V3 (`../v3/`, ADR-000209) on 2026-11-29.** The owner chose to
> route every STEP and DIR through the MCP23017 instead of the motion
> controller proposed here. V2 was never built. It is kept as history,
> including its audit of every CYD GPIO (`pin_allocation.md` section 1), which
> V3 reuses. Statements below about the firmware describe it as it was when
> V2 was written. Do not build from V2.

V2 answers the owner's prompt `docs/ELECTRICAL_V2_SPEC.md`
(REQ-CHAT-20261129-001). The principle is that the CYD is the computer, the
MCP23017 is the peripheral I/O hub, and the motion signals keep
deterministic timing. The requirements are SOT-ELEC-008..012 in
`docs/requirements/sketch_o_tron_electrical.md`. The decision is ADR-000208.

**Status: proposed, revision 2, 2026-11-29. Not built and never powered.**

* V2 needs one part that V1 did not have: a small **motion controller (A6)**
  on the I2C bus. It generates STEP and DIR. Section 3 explains why it is
  needed and compares the alternatives.
* **Nothing of A6 is bought, wired or programmed until the owner approves
  it.** The firmware is not changed by this revision.
* V1 (`hardware/electrical/`, ADR-000206) is kept unchanged for comparison.
  The owner rejected V1's soldered LED and speaker taps on 2026-11-29.

| File | What it is |
|---|---|
| `wiring_diagram.svg` / `.png` | the schematic: every part, pin and wire, colour-coded |
| `connections.md` | A–H: the CYD, MCP23017, motion-controller and A4988 tables, the power table, the **wire list** and every component |
| `pin_allocation.md` | the audit of every CYD GPIO, the V1/V2 comparison pin by pin and signal by signal, the MCP23017 assignment and the firmware agreement |
| `layout.svg` / `.png` | a suggested arrangement inside the body (plan view) |
| this README | the architecture, the motion-controller proposal, power verification, physical wiring, the power-up checklist and open questions |
| `wiring.py` | the single source: everything above except this README is generated from it (`python3 hardware/electrical/v2/wiring.py build`) |

`python3 hardware/electrical/v2/wiring.py check` is a test (suite
`sot_electrical_v2`). It checks that:

* every pin of every part is connected or listed as free on purpose;
* the wire list joins every net;
* the CYD is wired only at its connectors, and no V2 pin is an LED, speaker,
  strapping, flash, serial-console or input-only pin;
* the audit agrees with the firmware's `board.h`, and no output-capable CYD
  pin is left over (if one ever were, direct STEP/DIR would have to be
  reconsidered);
* STEP and DIR come from the motion controller, never from the expander or
  the CYD;
* the per-driver ENABLE pull-ups, the RESET–SLEEP ties, the bulk and
  decoupling capacitors are present and placed;
* GPA7/GPB7 are not used as inputs;
* the I2C addresses are distinct, there is one 3.3 V source, and 12 V or 5 V
  reaches no logic input;
* V1 still passes its own check;
* the committed outputs are exactly what `wiring.py` generates.

A self-test then breaks the design in ten ways (STEP through the expander, a
soldered LED tap, GPB7 as an input, the Pico's 3V3 on the rail, a missing
ENABLE pull-up, and others). It requires `check` to reject every one.

V1 and V2 share their drawing and wire-list engine (`../wirelib.py`). V1's
outputs are byte-for-byte what they were before the engine was shared.

## 1. What changes from V1

| | V1 | V2 |
|---|---|---|
| CYD connections | 11 wires; 7 signal lines, 4 of them soldered to the RGB LED (IO4, IO16, IO17) and the speaker input (IO26) | **6 wires, all on connectors** (P1 VIN/GND, P3 SDA/SCL/GND, CN1 3.3 V); 2 signal lines, the I2C bus; nothing soldered |
| STEP / DIR | CYD GPIOs on the soldered taps | the motion controller A6 (Raspberry Pi Pico) GP10–GP13 |
| ENABLE | one line for both drivers | one per driver (GPA0 X, GPA4 Y), each with its own 4.7 kΩ pull-up |
| MS1–MS3 | shared by both drivers | per driver (X GPA1–3, Y GPA5–7) |
| Expander interrupt | INTA to IO35 | not wired: no input is fitted, inputs are polled |
| Expander decoupling | not drawn | C3 100 nF at the module |
| Reserved inputs | GPB0–GPB3, spare GPB4–GPB7 | GPB0–GPB3, spare GPB4–GPB6; GPB7 is a spare *output* (datasheet revision D) |
| Power | 12 V → VMOT and LM2596 → D1 → CYD | unchanged, plus D2 from the CYD's 5 V input to A6's VSYS |

The full pin-by-pin comparison is `pin_allocation.md` sections 2 and 3.

## 2. Audit findings

### 2.1 The board

The full table of every GPIO is in `pin_allocation.md` section 1. Its
sources are the manufacturer's schematic, `docs/CYD_CONFIGURATION.md` and
`board.h`.

* **Exposed on connectors:**
  * P1: VIN, TX (IO1), RX (IO3), GND;
  * P3: IO21, IO22, IO35, GND;
  * CN1: 3.3 V, IO27, (IO22), GND.
* **Occupied by the board:**
  * display: IO2, IO12, IO13, IO14, IO15;
  * touch: IO25, IO32, IO33, IO36, IO39;
  * microSD: IO5, IO18, IO19, IO23;
  * RGB LED: IO4, IO16, IO17;
  * speaker: IO26;
  * light sensor: IO34;
  * BOOT button: IO0;
  * flash: IO6–IO11;
  * serial console: IO1, IO3;
  * backlight: IO27 on the owner's board (verified).
* **Input only:** IO34, IO35, IO36, IO39.
* **Strapping (unsafe at reset):** IO0, IO2, IO5, IO12, IO15.
* **Usable for external outputs:** only **IO21** (provisional: the firmware
  drives it as a second backlight today, and it is not checked on the board)
  and **IO22**.
* **Usable for deterministic STEP pulses:** none once the I2C bus takes
  IO21 and IO22.
* **What can move to the MCP23017:** everything that does not need
  microsecond timing: ENABLE, MS1–MS3, the future limit switches and buttons.

### 2.2 The firmware

* `firmware/include/board.h` assigns the display, touch, microSD and
  backlight pins and **no motor, expander or I2C pin**. There is no A4988 or
  MCP23017 code. `core/hal/hal.h` `IStepperDriver` is the interface a driver
  implements; today only the simulated driver and `NullStepperDriver` exist.
* **Steps are made in one place.** `MotionEngine::advance()` is called every
  1 ms from the `sot-motion` task (core 1, priority 3, `firmware/src/main.cpp`).
  Each call emits all the steps that fell due during that millisecond, one
  after the other. Even with direct GPIOs (V1), step edges would therefore
  leave in bursts on a 1 ms grid, subject to the task's scheduling jitter.
* **Step rates are modest.** The defaults ask for at most about 480 steps/s
  per axis (`maxSpeed` 120 units/s × 4 steps/unit, `core/configuration/settings.h`).
* **IO21** must stop being driven as a backlight on the IO27 board before it
  carries SDA. This applied to V1 too and is unchanged
  (REQ-AUTO-20261128-001).

### 2.3 V1 defects found by the audit

* V1 lists **GPB7 as a spare input**. Revision D of the MCP23017 datasheet
  allows GPA7 and GPB7 only as outputs (Microchip change notice
  SYST-30BCIH037; a documentation change, the silicon is unchanged).
* V1 draws **no decoupling capacitor at the MCP23017**. The datasheet asks
  for one.
* **V1's ENABLE pull-up is 10 kΩ, and the carrier's pull-down on ENABLE is of
  unknown value.** If that pull-down were near 10 kΩ, ENABLE would sit
  around half-supply at power-up, which is neither "on" nor "off".
* **V1 wires the expander interrupt with no input fitted**, which costs a
  CYD connection for nothing.

V1 is kept unchanged as the historical reference. These points are corrected
in V2.

## 3. STEP and DIR: why a motion controller

With I2C on IO21/IO22, the CYD has no pin left that can drive STEP or DIR
without one of four compromises: borrowing the RGB LED or the speaker
(rejected by the owner), the microSD slot, or the serial console. Routing
STEP through the MCP23017 is forbidden by the specification, and it would
not work well either:

* each pulse needs two register writes;
* at 100 kHz one write takes about 0.3 ms;
* the bus is shared with every other expander access;
* the I2C driver runs under FreeRTOS beside Wi-Fi.

So the pulses would be neither fast nor regular.

| Option | Complexity | Cost | Firmware | Timing | Wiring at the CYD | Verdict |
|---|---|---|---|---|---|---|
| A. CYD GPIOs on the LED and speaker taps (V1) | low | none | one driver on the CYD | 1 ms bursts from the motion task | 4 soldered flying wires | rejected by the owner |
| B. STEP/DIR through the MCP23017 | low | none | simple | ≥ 0.3 ms per edge, shared bus, scheduler jitter | none extra | forbidden; not deterministic |
| C. Borrow the microSD pins (IO18, IO19, IO23, IO5) | soldering at the slot | none | lose the card | direct | 4 soldered wires | rejected: the SD slot is a product feature, IO5 is a strapping pin |
| D. Borrow the serial pins (IO1, IO3) | low | none | lose the console and USB programming that every device check uses | direct | on P1 | rejected: IO3 is driven by the CH340 |
| **E. Motion controller on the I2C bus: Raspberry Pi Pico (RP2040)** | one module, one diode, a second firmware image | about US$4–5 | the CYD streams the step events it computes; A6 plays them out | PIO state machines: edges exact to the system clock (8 ns at 125 MHz), independent of the CYD's load; adds a fixed queue latency | **none extra**: shares SDA/SCL | **recommended** |
| F. Motion controller: ESP32-C3 board | as E | about US$3–5 | as E, with the same PlatformIO toolchain as the CYD | hardware timer interrupts: microsecond jitter | none extra | good alternative |
| G. A6 also replaces the MCP23017 | fewer parts | saves the expander | A6 firmware owns all I/O | as E | none extra | not chosen: the owner's architecture keeps the expander as the hub; possible later simplification |
| H. Drivers with their own motion controller (e.g. TMC5160, SPI) | high | replaces the owner's A4988s | new driver | very good | needs SPI pins, which the CYD does not have free | rejected |

**Why the Pico.**

* PIO generates cycle-exact pulse trains in hardware.
* It is a 3.3 V part, so it matches the A4988's 3.3 V logic directly.
* It has an I2C target mode.
* VSYS accepts 1.8–5.5 V.
* It is programmed by copying a file over USB.
* Its datasheet and pin-out are official and stable, so every pin in
  V2 can be sourced.

The ESP32-C3 is a sound alternative if one toolchain matters more. Its
boards are clones without one authoritative schematic.

**What A6 does, and what stays on the CYD.**

* The CYD keeps the whole motion logic: the job, the planner, the
  trapezoidal profiles, pause and stop, and `MotionEngine::advance()`.
  Advance still decides every step (SOT-HAL-002).
* A6 is a timed output stage: a queue of step events, played out at exact
  times. That removes the CYD's scheduling jitter instead of exposing it.

## 4. Architecture

```text
            ┌──────────── CYD (A1): the computer ────────────┐
 5 V in ──▶ │ P1 VIN, GND      P3 IO21 SDA, IO22 SCL, GND    │ CN1 3.3 V ──▶ TB3 (logic rail)
            └────────────────────────┬───────────────────────┘
                                     │ I2C (SDA, SCL, GND)
                     ┌───────────────┴───────────────┐
            A4 MCP23017 0x20 (I/O hub)        A6 Pico 0x30 (motion controller, proposed)
            GPA0-3 → A2 ENABLE, MS1-3          GP10/11 → A2 STEP/DIR
            GPA4-7 → A3 ENABLE, MS1-3          GP12/13 → A3 STEP/DIR
            GPB0-3 reserved inputs, GPB4-7 spare
```

* **The CYD (A1)** runs the application, the user interface, the motion
  planning and step generation. Its external interface is power, ground,
  3.3 V out and the I2C bus, all on connectors. The RGB LED, speaker,
  microSD, display and touch keep their functions.
* **The MCP23017 (A4)** is the I/O hub. It holds each driver's ENABLE and
  step size, and the reserved inputs for limits and buttons. It has one
  address (0x20) and a defined reset state (section 5).
* **The motion controller (A6)** produces only STEP and DIR, with exact
  timing.
* **The A4988s (A2, A3)** take STEP/DIR from A6 and ENABLE/MS from A4. Their
  logic supply and levels are 3.3 V from the CYD. RESET is tied to SLEEP
  (high). VMOT is 12 V with 100 µF at each module.

**Per-driver lines.** ENABLE and MS1–MS3 are per driver. The expander has
the pins. Point-to-point wires replace V1's shared lines with jumpers, so
the wire count is the same. Separate lines also mean:

* one axis can be released alone, for example to turn its knob by hand;
* a faulty driver can be switched off alone;
* the step size can follow the firmware's separate X and Y steps-per-unit.

Sharing MS would also have worked electrically: one expander output easily
drives two A4988 inputs with their internal pull-downs.

## 5. MCP23017 implementation

| Item | V2 |
|---|---|
| VDD / VSS | VCC from TB3 (the CYD's 3.3 V); GND in the I2C cable to the CYD's P3-4 |
| SDA / SCL | P3-1 IO21 / P3-2 IO22, on to A6 GP4 / GP5 |
| I2C pull-ups | one per line to 3.3 V: the module's own, or R1/R2 4.7 kΩ. At 100 kHz with this short bus the rise time stays well inside the 1 µs of standard mode. For 400 kHz, use 2.2 kΩ (R1/R2 in parallel with the module's must still sink no more than 3 mA) |
| Address | A0, A1, A2 to GND: **0x20** (unchanged); A6 at 0x30, outside 0x20–0x27 |
| RESET | R4 10 kΩ to 3.3 V (datasheet: must be biased). Not driven, so a CYD restart does not reset the expander (start sequence below) |
| INTA / INTB | not wired. With no input fitted there is nothing to signal; fitted buttons and limits are polled (every 10–20 ms is ample). If a fitted input ever needs an interrupt, INTA goes to P3-3 IO35 (input only, no pull-up: keep INTA push-pull, IOCON.ODR = 0, and mirror the ports, IOCON.MIRROR = 1) |
| Inputs | switch to GND, active low; internal 100 kΩ pull-up (GPPU) *plus* 10 kΩ to 3.3 V and 100 nF to GND at the switch. The internal pull-up alone is weak against noise from the motor wiring |
| Decoupling | C3 100 nF ceramic across VCC and GND at the module, unless the module has one next to the chip |
| Output-only pins | GPA7 (Y MS3) and GPB7 (spare) are outputs only |
| Limits | 25 mA per pin, 125 mA into VDD, 150 mA out of VSS (datasheet); V2 draws microamps |

**Reset state.**

* At power-on every pin is an input (IODIR = 0xFF, GPPU = 0, OLAT = 0).
* R3 and R5 hold both ENABLE lines high, so both drivers' outputs are off.
* The A4988's internal pull-downs (MS1, MS3 100 kΩ; MS2 50 kΩ) select full
  step.

**Start sequence (firmware).** On every start, power-on or software
restart:

1. Write OLATA with both ENABLE bits high and the step size.
2. Then set IODIRA = 0x00.
3. Then set IODIRB = 0x7F (GPB7 an output; GPPUB only for fitted inputs).

Setting IODIRA first would drive the reset value OLAT = 0 onto the pins and
switch both drivers on. Because RESET is only pulled up, the expander keeps
its registers across a CYD restart. The firmware's first expander access
must therefore be step 1.

## 6. Firmware implications (proposal; nothing is implemented)

If the owner approves A6, a separate request implements and verifies this
on the device (REQ-AUTO-20261128-001, revised by a follow-up note):

* **CYD, expander:** an MCP23017 driver on I2C (IO21/IO22, 100 kHz), with the
  start sequence of section 5. `enable()`/`disable()` drive GPA0/GPA4;
  `initialize()` sets the step size and leaves both drivers off.
* **CYD, motion link:** an `IStepperDriver` that collects what
  `MotionEngine::advance()` emits in each 1 ms tick (steps and directions per
  axis) and writes the ticks to A6 in batches. One byte per tick is enough:
  about 1 kB/s, roughly 10–15 % of a 100 kHz bus. It also reads A6's status
  (queue level, underrun, fault). Steps still come only from `advance()`.
* **A6 firmware:** a small separate program (Pico SDK).
  * It runs an I2C target at 0x30 with a versioned register map, and a
    queue of a few hundred milliseconds.
  * A PIO program plays one tick per millisecond. It spreads that tick's
    steps evenly inside the millisecond, with STEP high and low for at
    least 2 µs, and DIR set at least 1 µs before an edge. The A4988 needs
    1 µs and 200 ns.
  * On underrun it stops making steps and reports it, so a late CYD
    pauses the drawing rather than distorting it.
  * A link watchdog flushes the queue when the CYD stops sending.
* **Pause and stop** keep their decelerating profiles on the CYD; the queue
  adds a fixed delay of its depth. An emergency stop flushes the queue,
  which loses steps, so the position becomes invalid, as SOT-PROD-004
  already requires for an interruption.
* **Safe states:**
  * At boot the drivers are off (R3/R5) and A6's pins are inputs.
  * On a CYD restart, the CYD firmware switches ENABLE off first, and A6's
    watchdog stops the pulses.
  * At shutdown, ENABLE goes high before the last I2C access.
* **Tests:** encode and decode the link format in `core/` (portable,
  unit-tested). The simulator keeps its simulated driver. A6 is verified on
  the bench with a logic analyser, then on the machine.
* **Invariant `no-motor-gpio`:** the CYD still defines no motor GPIO. STEP/DIR
  pins live in A6's firmware. The pending PROCESS-CHANGE request
  REQ-AUTO-20261128-002 about the wording stays as it is.
* **IO21:** stop driving it as a second backlight on the IO27 board; verify
  on the device.

Without A6 approved, the motor firmware has no V2 target. V1's target
(LED and speaker taps) is rejected.

## 7. Power architecture verification

```text
J1 12 V ─ F1 T2A ─ S1 ─ TB1 +12 V ─┬─ A2 VMOT (C1 100 µF at the module) ── M1
 (centre +, verify)                ├─ A3 VMOT (C2 100 µF at the module) ── M2
                                   └─ A5 LM2596 IN → OUT 5.0 V ─ D1 1N5819 ─ CYD P1 VIN (≈ 4.7 V) ─ D2 1N5819 ─ A6 VSYS (≈ 4.3 V)
CYD CN1-1 3.3 V (its AMS1117) ─ TB3 ─ A4 VCC (R1–R5, C3), A2/A3 VDD, A2/A3 SLEEP (+ RESET)
power returns ─ TB2 star; logic grounds in the I2C cable (A4 → P3-4, A6 → A4)
```

| Rail | Requirement | V2 | Verdict |
|---|---|---|---|
| 12 V in, fuse, switch | load up to about 1.5 A (estimate) | T2A slow-blow (inrush of C1, C2 and the LM2596 input), S1 at least 2 A DC ⚠ | unchanged from V1, sound |
| Switched 12 V | A4988 VMOT 8–35 V; LM2596 input up to 40 V | 12 V to both VMOT and the LM2596 only | OK |
| 5 V regulator | LM2596 3 A; load CYD ≤ about 0.5 A + A6 tens of mA | set to 5.0 V before connecting | OK, large margin |
| CYD supply | VIN feeds the board's 5 V net through its AO3401; the board's AMS1117 makes 3.3 V | P1 VIN ≈ 4.6–4.7 V after D1, the same as on USB through the board's own Schottky | OK (see below) |
| 3.3 V logic | one source; A4988 VDD 3.0–5.5 V; MCP23017 1.8–5.5 V | the CYD's regulator only; about 20 mA extra | OK |
| A6 supply | VSYS 1.8–5.5 V; Schottky in series with an external supply (Pico datasheet) | ≈ 4.3 V through D2 from the CYD's 5 V input | OK |
| Grounds | common, low-impedance power returns | star at TB2; logic grounds with their signals | OK |

**Is LM2596 + 1N5819 intentional and appropriate? Yes.**

* The LM2596 drops 12 V to 5 V efficiently. A linear regulator would burn
  about 3.5 W at 0.5 A.
* The Schottky is there because the CYD's USB and the LM2596 can both be
  present. USB feeds the board's 5 V net through its own Schottky, and VIN
  through a P-MOSFET whose blocking direction is not verified. D1 keeps USB
  out of the LM2596's output.
* The cost is about 0.3–0.4 V. The CYD then gets the same ≈ 4.7 V as on USB.
* The AMS1117's dropout is specified at 1.3 V maximum at full load, and is
  lower at the CYD's few hundred mA (datasheet). 4.6 V leaves that margin, so
  3.3 V is maintained.
* **Measure P1 VIN under load (≥ 4.5 V).** If it is lower, setting the
  LM2596 to 5.2 V is a documented option: D1 still drops it below 5 V. This
  is not the default.

**D2 (new).**

* The Pico's USB connects to VSYS through the Pico's own Schottky.
* D2 in series with the external feed (as the Pico datasheet recommends)
  means the Pico's USB can never feed the CYD or the LM2596.
* D2 sits on the CYD's 5 V input, so A6 is powered whenever the CYD runs from
  the 12 V supply.
* Whether A6 also gets power when the CYD runs from USB alone depends on the
  CYD's VIN MOSFET (not verified). If it does not, R1/R2 limit the current
  into the unpowered Pico's I2C pins to under 1 mA, and the firmware sees A6
  as absent.

**A4988 logic compatibility.**

* VDD = 3.3 V gives VIH = 0.7 × VDD = 2.31 V and VIL = 0.3 × VDD = 0.99 V.
* The RP2040's and the MCP23017's 3.3 V outputs drive only the A4988's
  input pull-downs (tens of µA), so they swing practically rail to rail.
  The MCP23017's datasheet VOH (VDD − 0.7 V at a few mA of load) is far above
  2.31 V.
* All logic levels are compatible. No level shifter is needed.

**RESET / SLEEP.**

* RESET floats on the Pololu carrier. It is jumpered to the adjacent SLEEP
  pin, and SLEEP is wired to +3.3 V: normal operation, awake.
* Driving SLEEP from the expander was considered and not adopted, because:
  * the carrier's own SLEEP pull-up value is not documented, so a pull-down
    "asleep at reset" scheme could sit at an undefined level;
  * the ENABLE pull-ups already give the safe power-up state.
* With ENABLE high the translator still counts STEP pulses (datasheet), so
  the position is unknown at power-up, as SOT-PROD-004 assumes.

**Decoupling.**

* C1, C2: 100 µF 35 V across each driver's VMOT and GND (motor), at the
  module. Pololu asks for at least 47 µF against destructive voltage spikes;
  the carrier has its own low-ESR ceramics.
* C3: 100 nF at the MCP23017.
* The CYD, the Pico and the A4988 carriers carry their own logic decoupling.

**Warnings.**

* **Never connect or disconnect a motor while its driver is powered.**
* Nothing survives reversed supply polarity, so check J1 first (V1 README
  section 5).

## 8. Physical wiring instructions

* **I2C length.** Keep the whole bus short: CYD P3 → A4 → A6 under about
  30 cm in total. This is a rule of thumb for 100 pF of wire at 100 kHz.
  Run SDA, SCL and GND together as one cable, twisted or in a ribbon with
  GND between SDA and SCL. Keep the bus away from motor leads and the
  LM2596's inductor.
* **Grounding and return paths.**
  * Power returns each have their own wire to the TB2 star: the supply
    (J1 −), the LM2596 IN− and OUT−, each driver's GND (motor), and the
    CYD's P1-4.
  * Each driver's GND (logic) also goes to TB2, on a thin wire.
  * The logic grounds ride with their signals. A4's GND goes to the CYD's
    P3-4 in the I2C cable, and A6's GND (pin 8) goes to A4's GND in the same
    cable.
  * Leave CN1-4 free; a third CYD ground only makes a loop.
  * Motor current never flows in a logic wire.
* **Decoupling placement.**
  * C1/C2: solder or clamp them directly across each driver's VMOT and GND
    pins. Leads as short as possible, polarity checked.
  * C3: across the expander module's VCC and GND pins.
* **Connectors.** Nothing is soldered to the CYD.
  * CYD: its own 4-pin 1.25 mm cables (the board's P1, P3 and CN1 sockets).
    Crimp or solder their far ends to 2.54 mm Dupont housings or to a small
    terminal block.
  * Drivers: socket each A4988 carrier on female headers on a perfboard, with
    screw terminals for VMOT/GND and a 4-pin JST-XH (or similar) per motor.
  * Expander and Pico: on female headers, so either can be replaced.
  * Signals to each driver (ENABLE, MS1–MS3 from A4; STEP, DIR and GND from
    A6): one 2.54 mm housing per driver and source.
* **Separation.**
  * 12 V and the motor leads run low on the base plate; logic runs high, just
    under the CYD.
  * Cross at right angles; never run I2C or STEP/DIR alongside a motor lead.
  * Twist each motor coil pair, and each 12 V wire with its return.
* **Strain relief and enclosure.**
  * Tie the motor leads down where they enter the body through the motor
    pockets' cable ports, so a pulled lead cannot unplug a powered motor.
  * Fix the modules to the base plate (standoffs or printed clips).
  * Leave the CYD's cables a little slack so the board can be lifted for
    service.
  * Keep the LM2596 and the drivers' heat sinks clear of wiring.
  * `layout.png` shows a suggested placement. The size of the expander
    module and the Pico's place must be checked against the CAD before
    building. No printed part changes with V2.

## 9. Procedures unchanged from V1

These are in the V1 README (`../README.md`) and apply to V2 as written:

* setting the current limit (section 2.1);
* identifying a motor's coils (section 2.2);
* setting the LM2596 to 5.0 V (section 4);
* protection and safety (section 5), with the I2C rule above in place of
  V1's.

## 10. Power-up checklist (V2)

Do these in order and stop at the first step that does not give the
expected result. Leave the motors unplugged until step 10. Steps 1–6 are
V1's steps 1–6.

| # | Step | How | Expected |
|---|---|---|---|
| 1–4 | Polarity, switch, 12 V distribution, LM2596 at 5.0 V | V1 README section 7, steps 1–4 | as there |
| 5 | Common ground | Power off. Continuity from TB2 to J1 −, A5 IN−/OUT−, A2/A3 both GND pins, C1/C2 −, the CYD's P1-4 and P3-4, A4's GND and A0–A2, A6 pin 8 | below 1 Ω everywhere |
| 6 | CYD power | V1 step 6 (D1 → P1-1 VIN) | P1-1 about 4.6–4.7 V; the CYD boots; CN1-1 3.3 V; USB alone does not raise the LM2596 output |
| 7 | A6 power (only once A6 is approved) | Power off, wire D2 → A6 VSYS and A6 pin 8 → A4 GND. Power on | VSYS about 4.2–4.4 V; the Pico's 3V3 pin 3.3 V and **not** joined to TB3. Then plug the Pico's USB with the 12 V off: P1 VIN stays at 0 V (D2 blocks) |
| 8 | I2C devices | Only after the firmware no longer drives IO21. Power off, wire P3 → A4 → A6, power on, run an I2C scan on IO21/IO22 (from the motor firmware's console) | 0x20 (the expander); 0x30 once A6 has its firmware |
| 9 | A4988 logic | Power off, wire VDD, both GNDs, RESET–SLEEP, ENABLE/MS from A4, STEP/DIR from A6 (motors still unplugged). Power on, before the firmware touches the expander | VDD, SLEEP, RESET 3.3 V; **each ENABLE ≥ 2.5 V** (R3/R5: drivers off); MS1–MS3 about 0 V; STEP/DIR about 0 V |
| 10 | Current limits | V1 README section 2.1 for each driver, motors unplugged; then power off and plug the motors in | VREF = 8 × I × RCS on both |
| 11 | Each motor alone | Needs the motor firmware: one axis at a time, slowly, at full step | smooth both ways; the right direction; driver warm, not hot |
| 12 | Both together | Needs the motor firmware: a small square and a diagonal, slowly, toy on, knobs in their gears | both axes together, nothing skips; drivers, LM2596 and A6 below hand-hot |

## 11. Open questions and assumptions

1. **Approve A6?** The owner decides whether V2 adds the Raspberry Pi Pico
   (recommended) or the ESP32-C3 alternative. Until then V2 is a proposal,
   and the machine has no approved motor wiring.
2. **IO21 on the owner's board** is assumed free (backlight on IO27,
   verified). It must be checked: with the board unpowered, P3-1 must show
   no low resistance to GND or 3.3 V. The firmware must stop driving it.
3. **P1 VIN under USB.** Does the CYD's VIN MOSFET put USB power on P1 VIN?
   That decides whether A6 runs when the CYD is on USB alone (section 7).
4. **The A4988 carriers' ENABLE pull-down** is of unknown value. Check in
   step 9 that ENABLE reads at least 2.5 V before the firmware runs.
5. **Module details:**
   * the MCP23017 breakout's pull-ups, decoupling capacitor, address
     jumpers and size;
   * the A4988 carriers' pin order and RCS;
   * the motors' ratings and coil pairs.
6. **Supply parts:** J1 polarity and S1's DC rating, as in V1.
7. **Space:** where the Pico fits in the body (layout). No printed part is
   changed by V2, so nothing needs reprinting.
8. **Bus speed:** V2 assumes 100 kHz with 4.7 kΩ pull-ups. The motion link
   needs about 1 kB/s. 400 kHz with 2.2 kΩ is the margin if a later feature
   needs more.

## Sources

* Microchip, *MCP23017/MCP23S17 16-Bit I/O Expander with Serial Interface*,
  datasheet DS20001952, revision D or later.
  * GPA7 and GPB7 output only;
  * VDD 1.8–5.5 V; address 0100 A2 A1 A0; A0–A2 and RESET externally
    biased;
  * register reset values (IODIR 0xFF, GPPU 0, OLAT 0); 100 kΩ internal
    pull-ups;
  * IOCON.ODR/MIRROR; VOH; current limits; bypass capacitor.
  * Change notice SYST-30BCIH037 (document change only).
* Raspberry Pi Ltd, *Raspberry Pi Pico datasheet*.
  * Pin-out; VSYS 1.8–5.5 V; the VBUS–VSYS Schottky;
  * a Schottky in series when powering VSYS externally;
  * 3V3(OUT) from the on-board regulator.
* Raspberry Pi Ltd, *RP2040 datasheet*: PIO, I2C target mode, 3.3 V I/O.
* Allegro MicroSystems, *A4988* datasheet.
  * VMOT 8–35 V, VDD 3.0–5.5 V, logic thresholds 0.7/0.3·VDD;
  * STEP 1 µs high/low, 200 ns DIR setup and hold;
  * MSx pull-downs; ENABLE, SLEEP, RESET behaviour; translator active while
    disabled.
* Pololu, *A4988 Stepper Motor Driver Carrier*: pin order; RESET floats (tie
  to SLEEP); at least 47 µF near the board; never connect or disconnect a
  motor while powered.
* NXP, *UM10204 I2C-bus specification*: rise time 1000 ns at 100 kHz,
  300 ns at 400 kHz; 3 mA sink.
* Texas Instruments, *LM2596* datasheet: input up to 40 V, 3 A.
* Advanced Monolithic Systems, *AMS1117* datasheet: dropout 1.3 V maximum
  at full load.
* The CYD manufacturer's specification and schematic package (ESP32-2432S028R,
  schematic V0.1).
  * P1, P3 and CN1; VIN through the AO3401; USB through the 1N5819W;
  * the RGB LED on IO4/IO16/IO17; IO26 to the speaker amplifier.
* `docs/CYD_CONFIGURATION.md`, `firmware/include/board.h`,
  `firmware/src/main.cpp` (the motion task), `core/motion/motion_engine.cpp`,
  `core/hal/hal.h`, `core/configuration/settings.h`.
* The V1 reference: `hardware/electrical/README.md`, `wiring.py`, ADR-000206.
