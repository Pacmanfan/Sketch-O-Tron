# Sketch-O-Tron V1 — electrical wiring

> **V1 is kept for comparison.** On 2026-11-29 the owner rejected V1's four
> wires soldered to the RGB LED (IO4, IO16, IO17) and the speaker input
> (IO26). **V2** in `v2/` (proposed, ADR-000208) wires the CYD only at its
> connectors. It makes the MCP23017 the I/O hub and takes STEP/DIR from a
> motion controller that needs the owner's approval. Do not build from V1.
> Its procedures for the current limit, the coils, the LM2596 and safety
> (sections 2.1, 2.2, 4 and 5) still apply to V2. `v2/pin_allocation.md`
> compares the two pin by pin. V1's drawing and wire-list engine now lives in
> `wirelib.py`, shared with V2; V1's generated files are unchanged.

The wiring reference for building the machine's electronics: the 12 V input,
switch and fuse, the LM2596 5 V supply for the CYD, two A4988 stepper drivers
with their motors, and an MCP23017 I2C expander. It answers the owner's
specification `docs/ELECTRICAL_WIRING_SPEC.md` (REQ-CHAT-20261128-002). The
requirements are `docs/requirements/sketch_o_tron_electrical.md` and the
decision is ADR-000206.

**Status: draft, revision 1, 2026-11-28. Not built and never powered.** The
parts marked ⚠ in the diagram and *provisional* in the tables must be
checked on your own parts first (section 9). The firmware does not drive the
motors yet: section 8 says what has to change before any of this is
connected to the CYD.

| File | What it is |
|---|---|
| `wiring_diagram.svg` / `.png` | A. the schematic: every part, pin and wire, colour-coded |
| `connections.md` | B–E. GPIO table, both A4988 tables, MCP23017 table, power table, the **wire list** (one row per wire) and every component |
| `layout.svg` / `.png` | F. a suggested arrangement inside the body (plan view) |
| this README | power architecture, procedures (current limit, coils, LM2596), safety, G. power-up checklist, what to verify, sources |
| `docs/Sketch-O-Tron V1 Wiring.pdf` | the printable bench reference: a 5-page print of the review page (schematic, layout, tables, checklist) as of revision 1, 2026-11-28. It is a snapshot: print it again after any change to `wiring.py` |
| `wiring.py` | the single source: all of the above is generated from it (`python3 hardware/electrical/wiring.py build`) |

`python3 hardware/electrical/wiring.py check` is a test (suite
`sot_electrical`). It checks that:

* every pin of every part is connected or listed as free on purpose, with
  the reason;
* the wire list joins every net;
* each bulk capacitor sits at its own driver;
* no GPIO is a flash, strapping, serial-console, input-only (when used as an
  output) or display, touch or SD pin. It reads the firmware's
  `firmware/include/board.h` for those;
* STEP and DIR come from ESP32 pins and not from the expander;
* the A4988 and MCP23017 supply and logic levels are within their
  datasheets;
* 12 V reaches no logic part.

The schematic and the tables cannot disagree because both are generated from
the same data.

## 1. Power architecture

```text
J1 12 V jack ─ F1 T2A ─ S1 switch ─ TB1 +12 V ─┬─ A2 VMOT (C1 100 µF at the module) ── M1
 (centre +, verify)                             ├─ A3 VMOT (C2 100 µF at the module) ── M2
                                                └─ A5 LM2596 IN → OUT 5.0 V ─ D1 1N5819 ─ CYD P1 VIN (≈ 4.7 V)
CYD CN1-1 3.3 V ─ TB3 ─ A4 VCC, A2/A3 VDD, A2/A3 SLEEP (+ RESET), pull-ups R1–R4
all grounds ─ TB2 star (the expander's through P3-4)
```

* **12 V is only on the motor side.** It goes to the two VMOT pins and the
  LM2596 input. It goes to no CYD or MCP23017 pin. The check enforces this.
* **The CYD's 5 V input.** The manufacturer's schematic (V0.1) shows P1 as
  VIN / TX / RX / GND. VIN feeds the board's 5 V net through a P-MOSFET
  (AO3401); USB feeds the same net through a Schottky (1N5819W). P1-1 VIN is
  therefore the 5 V input. The board's 3.3 V regulator makes 3.3 V from that
  net and it appears on CN1-1. Check on your board that P1 pin 1 is the one
  marked VIN on the silkscreen.
* **D1** (1N5819) between the LM2596 and VIN does two things:
  * when USB is plugged in and the 12 V is off, the USB supply cannot feed
    back into the LM2596's output (whether the board's own P-MOSFET would
    block that is not verified, so D1 does not rely on it);
  * the CYD gets about 4.7 V, the same as it gets from USB through its own
    Schottky.
* **3.3 V logic throughout.** The A4988s' VDD and the MCP23017's VCC are on
  the CYD's 3.3 V. That gives:
  * A4988 logic high ≥ 0.7·VDD = 2.31 V, which a 3.3 V GPIO meets;
  * the I2C pull-ups go to 3.3 V, which the ESP32 tolerates;
  * the MCP23017 runs at 400 kHz from 2.7 V.

  The logic load is about 20 mA (A4988 IDD at most 8 mA each, datasheet).
* **Current (estimates; the motors' ratings are not known yet).** With both
  motors set to 1 A per coil, the supply carries:
  * about 0.3–0.7 A average per driver, because the A4988 is a chopper and
    draws less from 12 V than the coil current;
  * about 0.25 A for the LM2596 (the CYD at up to about 0.5 A at 5 V, not
    measured).

  Use a **12 V supply rated at least 2 A**.

## 2. A4988 drivers (A2 = motor 1, X, left knob; A3 = motor 2, Y, right knob)

The pin-by-pin tables are in `connections.md` (section C). In short:

| Pin | Connection | Why |
|---|---|---|
| VMOT, GND (motor) | +12 V from TB1, return to TB2; C1/C2 across these two pins **at the module** | Pololu: at least 47 µF close to the board, against the voltage spikes that destroy the driver; the Allegro application circuit shows 100 µF. Fitted: 100 µF 35 V. |
| VDD, GND (logic) | +3.3 V from TB3, return to TB2 | sets the logic levels |
| RESET, SLEEP | RESET jumpered to SLEEP on the module, SLEEP wired to +3.3 V | normal operation: not in reset, awake (Pololu: RESET floats and must be tied, usually to SLEEP) |
| STEP, DIR | ESP32 GPIOs (A2: IO4, IO16; A3: IO17, IO26) | STEP pulses come only from ESP32 pins, never from the expander (spec 5); STEP high and low ≥ 1 µs each (datasheet) |
| ENABLE | both drivers on expander GPA0, R3 10 kΩ to +3.3 V | low = outputs on. R3 keeps both drivers off while the CYD boots and until the firmware enables them |
| MS1–MS3 | both drivers on expander GPA1–GPA3 | step size L/L/L full … H/H/H 1/16. At power-on the expander pins are inputs and the A4988's own pull-downs (MS1, MS3 100 kΩ; MS2 50 kΩ) select full step |
| 1A/1B, 2A/2B | motor coil A on 1A/1B, coil B on 2A/2B | see 2.2 |

ENABLE high only switches the outputs off. The translator still counts STEP
pulses (datasheet). The firmware therefore treats the pen position as
unknown after power-up, as it already does after any interruption
(SOT-PROD-004).

### 2.1 Setting the current limit

The A4988 limits the coil current to `I = VREF / (8 × RCS)` (Allegro
datasheet). RCS is the current-sense resistor on your module, so
`VREF = 8 × I × RCS`.

1. **Read RCS** on your module: the two small resistors next to the chip.
   The value printed depends on the module:

   | Marking | RCS | VREF for 1 A | VREF per amp |
   |---|---|---|---|
   | R050 | 0.050 Ω | 0.40 V | 0.40 V/A |
   | R068 | 0.068 Ω | 0.54 V | 0.544 V/A |
   | R100 | 0.100 Ω | 0.80 V | 0.80 V/A |

   Pololu's own carriers use 0.068 Ω since January 2017 (0.050 Ω before).
   Clones vary, so read your own module.
2. **Choose I** from the motor's rated current per phase (label or
   datasheet; not known yet, ⚠).
   * Start lower, at about 70 % of the rating. The knobs of the toy need
     little torque, and less current means less heat.
   * In full step the A4988 holds each coil at 70 % of the limit (Pololu);
     in the microstep modes the peak is the full limit.
   * Without a heat sink, keep I at about 1 A per phase or less (Pololu: about
     1 A per phase without a heat sink or forced air, 2 A at most with
     sufficient cooling).
3. **Measure VREF.**
   * **Motor unplugged, power off.** Never connect or disconnect a motor
     while its driver is powered: the voltage spike can destroy the driver.
   * Switch on: VDD must have its 3.3 V, because VREF is taken from VDD by
     the trimmer.
   * Measure from the trimmer's metal top (or the VREF via, if your module
     has one) to GND.
   * Turn the trimmer with an insulated screwdriver until VREF =
     8 × I × RCS. For example, 0.7 A on an R068 module is 0.38 V.
4. **Switch off**, wait a few seconds for the capacitors to discharge (the
   VMOT pins read near 0 V), then plug in the motor. Repeat for the second
   driver.

After the first runs, feel the A4988 chip. If it is too hot to keep a finger
on, lower VREF.

### 2.2 Identifying a motor's coils

Do not go by wire colours.

1. With the motor unplugged, measure the resistance between pairs of its four
   wires with a multimeter.
   * Two wires of the same coil read a low resistance, the coil's
     resistance: typically a few ohms; the motor's datasheet gives the
     value.
   * Wires of different coils read open (no reading).
   * You find two pairs: coil A and coil B.
2. Cross-check: short the two wires of one pair together. The shaft becomes
   noticeably harder to turn by hand.
3. Connect coil A to 1A/1B and coil B to 2A/2B, through the motor's own
   4-pin cable if it has one.
4. Two faults are possible on the first test:
   * **The motor turns the wrong way** (power off first): swap the two wires
     of **one** coil, or invert the axis direction in the firmware settings
     once the motor firmware exists.
   * **The motor only buzzes or jitters**: the pairs are mixed up. Measure
     again.

## 3. MCP23017 expander (A4, address 0x20)

The table is in `connections.md` (section D).

* Address bits are 0100 A2 A1 A0 (datasheet). With A0 = A1 = A2 = GND the
  address is **0x20**.
* A0–A2 and RESET must not float (datasheet): A0–A2 are jumpered to GND, and
  RESET has R4 10 kΩ to 3.3 V.
* **Pull-ups.** Breakout boards differ. With the module unpowered, measure
  from SDA to VCC and from SCL to VCC.
  * A few kΩ means it has pull-ups: leave R1/R2 out.
  * Open means it has none: fit R1/R2, 4.7 kΩ to 3.3 V.
  * Do the same for RESET (R4).
  * The ESP32's internal pull-ups are too weak to rely on.
* **INTA → IO35** (input only, no internal pull-up). INTA must stay
  push-pull (IOCON.ODR = 0, the power-on default). Mirror both ports onto
  INTA (IOCON.MIRROR = 1); INTB stays free.
* **Allocation:**
  * GPA0 ENABLE (both drivers), GPA1–GPA3 MS1–MS3 (both drivers);
  * GPA4–GPA7 spare outputs;
  * GPB0–GPB3 reserved inputs: X end-stop, Y end-stop, STOP button, aux
    button. None of these are fitted in V1. Wire a switch to GND and use the
    internal pull-up;
  * GPB4–GPB7 spare inputs.
* At power-on every pin is an input (IODIR = 0xFF, datasheet). The drivers
  stay off (R3) at full step until the firmware sets the expander up.
* **Limits** (datasheet): 25 mA per pin, 125 mA into VDD, 150 mA out of VSS.

## 4. LM2596: setting it to 5.0 V

Do this before anything is connected to its output (spec 2).

1. Connect only the module's IN+ and IN− (check the markings on your
   module) to TB1 and TB2. Leave OUT unconnected; D1 is not wired yet.
2. Switch on the 12 V and measure OUT+ to OUT−. Turn the module's multi-turn
   trimmer until the meter reads **5.00 V** (5.0 ± 0.05). The turning
   direction differs between modules: turn slowly and watch the meter.
3. Switch off and on again; the reading must come back to the same value.
4. Only then, with the power off, wire OUT+ through D1 to the CYD's P1-1 VIN
   and OUT− to TB2.
5. With the CYD running (step G6), P1-1 VIN to GND reads about 4.6–4.7 V
   (5.0 V less D1's drop). If it reads 5.0 V, D1 is shorted or bridged. If
   it reads 0, D1 is the wrong way round: the band (cathode) goes toward the
   CYD.

## 5. Protection and safety

* **Fuse F1: T2A slow-blow**, 5 × 20 mm in an inline holder, directly after
  J1. It protects the wiring and the supply against a short. Slow-blow is
  needed because C1, C2 and the LM2596's input capacitor charge at switch-on.
  The estimated load is up to about 1.5 A, so a 2 A fuse does not trip in
  normal running.
* **Switch S1** sits after the fuse, in the body's front face beside the jack
  (SOT-MECH-004). It switches everything. ⚠ Its DC rating is not known: it
  must be rated for at least 2 A at 12 V DC.
* **Polarity.** J1 is wired centre-positive, the common adapter
  convention. ⚠ Check the symbol on your power supply (⊖–◖–⊕ means centre
  positive) and **measure** the plug before connecting: the centre pin reads
  +12 V against the sleeve.
  * Nothing in this design survives reversed polarity. The A4988s have no
    reverse protection, so the polarity check (G1) is what protects them.
  * Optional: a 3 A Schottky diode in series after F1 protects against it,
    at the cost of about 0.4 V of VMOT.
* **Ground: a star at TB2.** Each heavy return has its own wire to TB2:
  * the supply (J1 −);
  * the LM2596 IN− and OUT−;
  * each driver's GND (motor);
  * the CYD's P1-4.

  The logic returns also go to TB2:
  * each driver's GND (logic), on thin wires;
  * the expander, whose ground runs with SDA, SCL and INT in the 4-wire P3
    cable to the CYD's P3-4.

  CN1-4 stays free: a third ground wire to the CYD would only form a loop.
  Every ground is common (spec 2).
* **Wire gauge.**
  * 20 AWG (0.5 mm²) from J1 through F1 and S1 to TB1;
  * 20–22 AWG for VMOT and its returns;
  * 22 AWG for the motor leads and for 5 V to the CYD;
  * 24–26 AWG for all logic (3.3 V, I2C, STEP/DIR, ENABLE, MS).
* **Separation.**
  * Power runs low on the base plate; logic runs high, just under the CYD.
  * Where they must cross, cross at right angles.
  * Twist each motor coil pair, and each 12 V wire with its return.
  * Keep the I2C wires short (under about 20 cm, a rule of thumb) and away
    from the motor leads.
  * The motor leads leave through the cable ports in the walls of the motor
    pockets, next to their driver.
* **Never connect or disconnect a motor while its driver is powered.**

## 6. Layout in the body (F)

`layout.png` is a plan view of the centre section (142 × 56 mm inside, about
34 mm high under the CYD; the values come from the CAD). In it:

* S1 and J1 sit in the front face as built.
* F1 and TB1/TB2 sit right behind them, low on the base plate, so the 12 V
  path is short and stays at the front.
* The two drivers sit at the left and right ends, next to the cable ports
  of their motor pockets, so the motor leads are short and never cross the
  middle.
* The LM2596 sits behind TB1, toward the CYD's USB end where P1 is.
* The expander and TB3 sit at the left rear, below the CYD's P3 and CN1.
* STEP/DIR come from the soldered pins and run high to the drivers.

The module sizes marked "check" are typical values, not yours. Lay your
modules out on the base plate before fixing anything. The CAD's electronics
space and the service panel are SOT-MECH-004.

## 7. Power-up checklist (G)

Do these in order. Stop at the first step that does not give the expected
result. Leave the motors unplugged until step 9.

| # | Step | How | Expected |
|---|---|---|---|
| 1 | Barrel-jack polarity | Supply plugged into the mains, plug not in J1. Meter on the plug: centre against sleeve. Then plug into J1 with nothing wired after F1, and measure F1's far side against J1 − | +12 V (positive). Negative: stop, the wiring or the supply is reversed |
| 2 | Switch | Fuse in, S1 off: TB1 to TB2 reads 0 V. S1 on: 12 V. Toggle a few times | 0 V off, 11.5–12.6 V on |
| 3 | 12 V distribution | S1 on, drivers and LM2596 still unconnected or unplugged from TB1: measure at each TB1 output and later at each VMOT pin | 12 V at every point; nothing warm |
| 4 | LM2596 to 5.0 V | Section 4, steps 1–3, CYD not connected | 5.00 V at OUT+ to OUT− |
| 5 | Common ground | Power off. Continuity from TB2 to J1 −, A5 IN−/OUT−, A2/A3 both GND pins, C1/C2 −, the CYD's P1-4 and P3-4, the expander's GND and A0–A2 | below 1 Ω everywhere |
| 6 | CYD power | Wire D1 → P1-1 VIN. USB unplugged. Power on | P1-1 about 4.6–4.7 V; the CYD boots (screen); CN1-1 3.3 V. Then plug USB in with the 12 V off: the LM2596 output must stay at 0 V (D1 blocks) |
| 7 | MCP23017 on I2C | Only after the firmware no longer drives IO21 (section 8). Power off, wire P3 → expander, power on, run an I2C scan on IO21/IO22 (the serial console will get one with the motor firmware) | one device at 0x20 |
| 8 | A4988 logic power | Power off, wire VDD, both GNDs, RESET–SLEEP, ENABLE/MS, STEP/DIR (motors still unplugged). Power on | VDD 3.3 V; SLEEP and RESET 3.3 V; ENABLE 3.3 V (R3: drivers off); MS1–MS3 about 0 V |
| 9 | Current limits | Section 2.1, for each driver, motors unplugged; then power off and plug the motors in | VREF = 8 × I × RCS on both |
| 10 | Each motor alone | Needs the motor firmware (section 8). One axis at a time, slowly, at full step: enable, a few hundred steps each way | smooth turning both ways; the right direction (else 2.2 step 4); driver warm, not hot |
| 11 | Both together | Needs the motor firmware: a small square, then a diagonal, at low speed, with the toy on and the knobs in their gears | both axes move together; nothing skips or stalls; drivers and LM2596 stay below hand-hot |

## 8. What the firmware has to do first

The firmware drives no motor pin today (SOT-PROD-003, ADR-000204). Two
changes come before this wiring is connected to the CYD. Both are in the
follow-up request REQ-AUTO-20261128-001; neither is part of this request.

1. **Free IO21.** On the resistive board the firmware drives IO21 *and* IO27
   as backlight, because some boards use one and some the other
   (`firmware/include/board.h`, `SOT_TFT_BACKLIGHT`, `SOT_TFT_BACKLIGHT2`).
   * The owner's board has its backlight on IO27 (verified).
   * IO21 is P3-1, which this wiring uses as I2C SDA. Driven high, it would
     fight the expander on the data line.
   * Until the firmware stops driving IO21 on this board, **do not connect
     P3-1**.
   * Also check that IO21 is really free: with the board unpowered, P3-1
     must show no low resistance to GND or 3.3 V.
2. **The motor driver.** The firmware must:
   * implement an A4988 + MCP23017 driver behind `core/hal/hal.h`
     (`IStepperDriver`);
   * generate steps only in `MotionEngine::advance()` (SOT-HAL-002);
   * keep the drivers disabled until a motion is started;
   * treat the position as unknown at power-up.

   It also gives the serial console an I2C scan (G7).

## 9. To verify before power

1. **J1 polarity** and the adapter's rating: 12 V, at least 2 A, centre
   positive.
2. **S1's DC rating**: at least 2 A at 12 V DC.
3. **Motor ratings** (current per phase, coil resistance) and the coil pairs
   (2.2). These set the current limit.
4. **The A4988 modules.** The pin order on the silkscreen must be the Pololu
   order used here. Read RCS (2.1).
5. **The MCP23017 module.** Its pin names, its pull-ups on SDA, SCL and
   RESET (section 3), and whether it has address jumpers. Set A0–A2 to GND
   for 0x20.
6. **The CYD.** P1 pin 1 = VIN, P3-1 = IO21, P3-2 = IO22, P3-3 = IO35,
   CN1-1 = 3.3 V (silkscreen against the manufacturer's schematic). IO21 is
   free (section 8).
7. **The soldered taps** (IO4, IO16, IO17 at the RGB LED, IO26 at R4 by the
   speaker amplifier). Check continuity from the solder point to the module
   pin before soldering.
   * The RGB LED may stay fitted: it lights while a pin is low. STEP or DIR
     pins can be left low for long periods, so expect it to glow.
   * The speaker input is AC-coupled behind R4. It loads DIR_Y only if a
     speaker is fitted.
8. **The module sizes** in the layout (F).

## Sources

* Allegro MicroSystems, *A4988 DMOS Microstepping Driver with Translator and
  Overcurrent Protection*, datasheet.
  * VMOT 8–35 V, VDD 3.0–5.5 V, logic thresholds 0.7/0.3·VDD;
  * STEP timing; MSx pull-downs and the microstep table;
  * ENABLE, SLEEP, RESET; `ITripMAX = VREF / (8 × RS)`;
  * IDD; the application circuit.
* Pololu, *A4988 Stepper Motor Driver Carrier* (product page and its
  documentation).
  * The carrier's pin order;
  * at least 47 µF bulk capacitance near the board;
  * RCS 0.068 Ω since 2017 (0.050 Ω before);
  * 70 % coil current in full step; about 1 A per phase without a heat
    sink, 2 A maximum;
  * RESET tied to SLEEP;
  * never connect or disconnect a motor while powered.
* Microchip, *MCP23017/MCP23S17 16-Bit I/O Expander with Serial Interface*,
  datasheet.
  * VDD 1.8–5.5 V, 400 kHz from 2.7 V;
  * address 0100 A2 A1 A0; A0–A2 and RESET externally biased;
  * IOCON.ODR and MIRROR; IODIR reset value; current limits.
* Texas Instruments, *LM2596 SIMPLE SWITCHER Power Converter 150-kHz 3-A
  Step-Down Voltage Regulator*, datasheet: input up to 40 V, 3 A, 1.23 V
  reference.
* The CYD manufacturer's specification and schematic package (ESP32-2432S028R,
  schematic V0.1).
  * P1, P3 and CN1 pins; VIN through the AO3401 to the 5 V net; USB through
    the 1N5819W;
  * the RGB LED on IO4/IO16/IO17; IO26 to the speaker amplifier through R4.
* `docs/CYD_CONFIGURATION.md` and `firmware/include/board.h`: the board's
  display, touch, SD and backlight pins, and what was verified on the
  owner's board.
