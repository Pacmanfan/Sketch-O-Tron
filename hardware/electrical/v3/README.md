# Sketch-O-Tron V3 — electrical and firmware architecture

V3 answers the owner's prompt `docs/ELECTRICAL_V3_SPEC.md`
(REQ-CHAT-20261129-002):

* **both A4988 drivers take every STEP and DIR signal from the MCP23017**;
* the CYD only talks I2C to it;
* the existing motion planner keeps the drawing geometry, and a dedicated
  backend turns its steps into scheduled register writes.

The requirements are SOT-ELEC-013..017 (`docs/requirements/sketch_o_tron_electrical.md`)
and SOT-MOT-003..008 (`docs/requirements/sketch_o_tron.md`). The decision is
ADR-000209.

**Status: revision 3, 2026-11-29.**

* **Electrical:** a draft, not built and never powered.
* **Firmware:** implemented. It builds, and is tested on the host against a
  register model of the MCP23017 with modeled bus time.
* **Not yet run on the board:** the board was not connected for this
  change, and the V3 hardware does not exist yet. Section 10 lists what has
  to be checked there.
* **Kept for comparison:** V1 (`hardware/electrical/`) and V2
  (`hardware/electrical/v2/`, superseded).

| File | What it is |
|---|---|
| `wiring_diagram.svg` / `.png` | the schematic; every STEP/DIR line starts at the MCP23017 (A4) |
| `connections.md` | A–G: the CYD, the MCP23017 (all 16 pins, with the firmware constants), both A4988s, power, the wire list, every component |
| `pin_allocation.md` | the V1/V2/V3 comparison: the CYD's pins, the expander's pins, the signals; the firmware agreement |
| `layout.svg` / `.png` | a suggested arrangement inside the body (plan view) |
| this README | architecture, motion flow, register strategy, scheduling, timing, faults and safety, wiring guide, checklist |
| `wiring.py` | the single source of everything above except this README (`python3 hardware/electrical/v3/wiring.py build`) |

`python3 hardware/electrical/v3/wiring.py check` is a test (suite
`sot_electrical_v3`). Among other things it checks that:

* every pin is connected or listed as free, and the wire list joins every net;
* the CYD is wired only at its connectors and is on no net with an A4988
  input;
* all four STEP/DIR signals come from one MCP23017 port-A pin each;
* each ENABLE has a pull-up and each STEP/DIR a pull-down at its driver;
* GPA7/GPB7 are outputs, and the I2C pull-ups suit 400 kHz and the 3 mA sink;
* **the firmware agrees:**
  * `core/hal/mcp23017.h` `v3pins` (all 16 pins), `mcp::kAddress` and
    `kIoconValue`;
  * `firmware/include/board.h` `SOT_MOTOR_SDA/SCL/I2C_HZ`;
* V1 and V2 still pass their own checks;
* the committed outputs are exactly what `wiring.py` generates.

A self-test breaks the design in nine ways and requires every one to be
rejected.

## 1. Architecture

```text
            ┌──────── CYD (A1): the computer ────────┐
 5 V in ──▶ │ application, motion planning, timing    │ CN1 3.3 V ──▶ TB3 (logic rail)
            │ P3: IO21 SDA, IO22 SCL (400 kHz), GND   │
            └───────────────────┬─────────────────────┘
                                │ I2C
                    A4 MCP23017 0x20 (I/O and motion-signal interface)
          GPA0 STEP_X  GPA2 DIR_X  GPA4 ENABLE_X ──▶ A2 (X)   MS1 to VDD, MS2/MS3 to GND: half step
          GPA1 STEP_Y  GPA3 DIR_Y  GPA5 ENABLE_Y ──▶ A3 (Y)   (wired on each driver)
          GPA6, GPA7, GPB0-GPB3 spare outputs (low); GPB4 X_LIMIT, GPB5 Y_LIMIT, GPB6 AUX_INPUT
          (reserved inputs), GPB7 AUX_OUTPUT (reserved)
```

* **The CYD** runs the application, the existing planner and trajectory
  generation, and the step timing. It connects only through P1 (5 V in,
  GND), P3 (SDA, SCL, GND) and CN1 (3.3 V): 6 wires, 2 signals. The RGB LED,
  the speaker, microSD, the display and touch keep their functions. The
  firmware no longer drives IO21 as a second backlight (`board.h`
  `SOT_MOTOR_BUS`).
* **The MCP23017** generates STEP_X, STEP_Y, DIR_X and DIR_Y, and drives each
  driver's ENABLE. The allocation is the owner's, kept as proposed, except
  that the step size is now wired at the drivers (MS1 to VDD, MS2 and MS3 to
  GND: half step, REQ-CHAT-20261129-005, ADR-000210), so GPA6, GPA7 and
  GPB0–GPB3 are spare outputs, held low. It meets every priority:
  * the four motion signals share port A, so one OLATA byte holds them;
  * GPA7 and GPB7, which are outputs only, carry outputs;
  * the inputs are on GPB4–GPB6.
* **The A4988s** take STEP, DIR and ENABLE from the expander; MS1–MS3 are
  jumpered on each driver. They keep their 12 V
  VMOT (100 µF at each), their 3.3 V VDD from the CYD, and RESET tied to
  SLEEP (high).

## 2. How motion reaches the motors

```text
UI / browser ──▶ Application (job, origin, erase confirmation, limits)
                 └─▶ MotionEngine::enqueue (validated moves)
motion task "sot-motion" (core 1, priority 3), every 1 ms
                 └─▶ MotionEngine::advance(elapsed): trapezoidal profile + Bresenham
                       └─▶ McpStepperDriver::stepTimed(sx, sy, dueAgo) / setDirection / enable / disable
                             └─▶ StepExecutor ring: Pulse / Direction / Enable events, deadline = due + 4 ms
step task "sot-step" (core 1, priority 5), woken by a hardware-timer alarm
                 └─▶ StepExecutor::service()
                       └─▶ McpMotionOutput: one I2C write per event ──▶ MCP23017 OLATA ──▶ A4988 inputs
```

The narrowest point to replace was the existing `IStepperDriver`. The
planner, the job system, the position and origin rules, pause, resume and
stop, the kiosk and full interfaces, the browser API and the simulator are
unchanged.

* The only change to `MotionEngine` is three small additions:
  1. it passes each step's due time (`stepTimed`, a defaulted addition to
     the interface);
  2. it never plans faster than the driver's `maxStepRate()`;
  3. it notices a driver fault even when it is idle.
* The simulator keeps its simulated motors. The machine profile "V3 hardware
  (A4988 via MCP23017)" (driver `mcp23017`) selects the backend where the
  platform has one: the device, and the tests with the register model.

## 3. MCP23017 allocation

The full table, with direction, active and default states, pulls, firmware
function and firmware constant for every pin, is in `connections.md`
section B. In short:

| Pin | Signal | Dir | Default after reset (pins are inputs) |
|---|---|---|---|
| GPA0 / GPA1 | STEP_X / STEP_Y | out | low (R6 / R8 10 kΩ pull-downs) |
| GPA2 / GPA3 | DIR_X / DIR_Y | out | low (R7 / R9 10 kΩ pull-downs) |
| GPA4 / GPA5 | ENABLE_X / ENABLE_Y | out | high = driver off (R3 / R5 4.7 kΩ pull-ups) |
| GPA6, GPA7, GPB0–GPB3 | SPARE_A6, SPARE_A7, SPARE_B0–B3 | out | low after start-up; not connected (they drove MS1–MS3 until REQ-CHAT-20261129-005) |
| GPB4, GPB5, GPB6 | X_LIMIT, Y_LIMIT, AUX_INPUT | in | reserved, not fitted |
| GPB7 | AUX_OUTPUT | out | reserved, not fitted; the only bit a non-motion caller may set |

## 4. Electrical implementation

**MCP23017 (A4).**

| Item | V3 |
|---|---|
| VDD / VSS | VCC from TB3 (the CYD's 3.3 V); GND to the CYD's P3-4 in the I2C cable |
| SDA / SCL | P3-1 IO21 / P3-2 IO22 |
| Address | A0 = A1 = A2 = GND: **0x20** (the firmware's `mcp::kAddress`) |
| Bus speed | **400 kHz** at 3.3 V (fast mode). The 1.7 MHz high-speed mode is not used. |
| Pull-ups | R1/R2 **2.2 kΩ** to 3.3 V, so the rise time stays under 300 ns with up to about 100 pF. Measure the module's own pull-ups on the unpowered module (SDA–VCC, SCL–VCC). The two in parallel must stay **at or above 1.1 kΩ** (3 mA sink): leave R1/R2 out if the module already has 2.2 kΩ or less |
| RESET | R4 10 kΩ to 3.3 V (datasheet: biased). Not driven by the CYD: a CYD restart does not reset the expander |
| Decoupling | C3 100 nF ceramic across VCC and GND at the module, unless the module has one next to the chip |
| INTA / INTB | not wired: no input is fitted. Fitted inputs will be polled (section 7) |

**A4988 drivers (A2, A3).**

| Signal | Source |
|---|---|
| STEP, DIR | MCP23017 GPA0/GPA2 (X), GPA1/GPA3 (Y); 10 kΩ pull-downs at the driver |
| ENABLE | GPA4 (X), GPA5 (Y); 4.7 kΩ pull-ups |
| MS1–MS3 | wired on the driver: MS1 jumpered to VDD, MS2 and MS3 to GND (logic) = **half step** (A4988 table 1). The firmware's `kStepDivision` is 2, and the check fails if the jumpers and it disagree |
| RESET, SLEEP | tied together on the module and wired to +3.3 V: not in reset, awake. RESET floats on the Pololu carrier; SLEEP is wired directly, so it does not depend on the carrier's own pull-up |
| VMOT | +12 V from TB1, C1/C2 100 µF 35 V across VMOT and GND (motor) **at the module** |
| VDD | +3.3 V from TB3 |
| GND | GND (motor) and GND (logic) to the TB2 star |
| Coils | 1A/1B coil A, 2A/2B coil B (V1 README section 2.2 identifies the pairs) |

**Logic levels.**

* With VDD = 3.3 V the A4988 needs at least 2.31 V for a high (0.7 × VDD)
  and at most 0.99 V for a low.
* The MCP23017's outputs at 3.3 V drive only the 10 kΩ pull-downs (0.33 mA)
  and the A4988's microamp inputs. The datasheet's VOH (VDD − 0.7 V at a few
  mA) is well above 2.31 V.
* The ENABLE pull-ups cost 0.7 mA when the expander drives ENABLE low,
  within its 25 mA per pin.
* Compatible; no level shifter.

**Power** is V1's, unchanged:

* a 12 V jack, a T2A fuse and S1 feed the two VMOT pins and the LM2596;
* the LM2596 is set to 5.0 V and feeds P1 VIN through a 1N5819, which keeps
  the CYD's USB from back-feeding;
* the CYD's AMS1117 makes the 3.3 V logic rail;
* the grounds meet in a star.

The tables are in `connections.md` section E. The V2 README section 7 has
the verification of the LM2596 + 1N5819 arrangement; it applies unchanged.

**Never connect or disconnect a motor while its driver is powered.**

## 5. Register-write strategy

* **IOCON = 0x20 (SEQOP = 1).** Byte mode with BANK = 0: the address pointer
  does not increment. It toggles between the A and B register of a pair
  (datasheet DS20001952C, 3.2.1): after OLATA comes OLATB, then OLATA again.
  BANK stays 0, so the register addresses are those of datasheet table 3-5
  (OLATA 0x14, GPIOA 0x12, IODIRA 0x00, IOCON 0x0A). Nothing depends on
  auto-increment. The first design assumed the pointer stays on one
  register; the chip refused that at start-up (REQ-CHAT-20261202-004,
  ADR-000209 "Correction").
* **OLATA/OLATB are the authoritative outputs.** The firmware keeps shadow
  copies and writes whole latches from them. It never reads GPIO to modify
  a bit.
* **A step pulse is one transaction:** `START, 0x40 (0x20 + W), 0x12 (GPIOA),
  shadow A | STEP bits, shadow B, shadow A, STOP`.
  * A GPIO write goes to the output latch, so the pointer's GPIOA → GPIOB →
    GPIOA writes OLATA (rise), OLATB (unchanged) and OLATA (fall).
  * A chip reset back to sequential mode (a power dip) runs GPIOA → GPIOB →
    OLATA instead: the same latches, never IODIR. Its pins stay inputs and
    R3/R5 keep the drivers off until the 20 ms alive check finds the reset.
    A step starting at OLATA would roll over into IODIRA there.
  * Simultaneous X and Y steps are the same bytes with both STEP bits
    set.
  * A single-axis step sets only its bit; every other output keeps its
    shadow value.
  * The high time is two data bytes on the bus, 18 SCL periods: 45 µs at
    400 kHz, 180 µs at 100 kHz (the A4988 needs 1 µs). A later write can
    never cut a pulse short, because the fall is part of the same
    transaction.
  * The low time until the next pulse is at least the next transaction's
    first three bytes (67.5 µs at 400 kHz).
* **DIR** is written in its own transaction (`0x14, shadow with the new DIR
  bits`), only when it changes. It is scheduled 200 µs before the pulse it
  belongs to and executed in order after the previous pulse, so a reversal
  never happens while a STEP is high.
  * Setup before the next rising edge: at least 45 µs (A4988: 200 ns).
  * Hold after the previous one: at least 67 µs.
* **Start-up order** (`McpMotionOutput::initialize`):
  1. probe (read IOCON);
  2. IOCON = SEQOP;
  3. OLATA/OLATB with both drivers off, STEP, DIR and the spare outputs low
     (the step size is wired, not written);
  4. a check of the pointer on the chip itself, while the pins are still
     inputs:
     * a three-byte read from OLATA must give OLATA, OLATB, OLATA. An
       incrementing pointer gives IODIRA third; one that stays put gives
       OLATA twice. The read changes nothing.
     * then a step-shaped write [GPIOA, shadow A | DIR_X, shadow B, shadow A]
       that toggles only DIR_X, and OLATA/OLATB read back;
  5. IPOL, GPINTEN and GPPU cleared;
  6. IODIRA = 0x00 and IODIRB = 0x70 (only now do pins become outputs, driving
     the safe latches);
  7. every configured register read back.

  A driver is enabled only after this succeeds and a move starts.
* **Ownership.** The step executor is the only writer of the motion-owned
  bits: all of port A, and MS on port B. The peripheral calls
  (`setAuxOutput`, `readInputs`) cannot change them; the tests check this
  during a running move. One lock serializes every transaction, so a
  peripheral call waits at most one motion write, and vice versa.

## 6. Motion task scheduling

* **Producer.** The 1 ms motion task calls `MotionEngine::advance`. For each
  step it emits, the driver computes `deadline = now − dueAgo + 4 ms`:
  * `dueAgo` is how long ago the engine says the step fell due;
  * so steps keep their planned spacing instead of the 1 ms grid;
  * 4 ms is the lead that absorbs the motion task's own jitter.

  Events go into a fixed 256-entry ring (2 KB; 256 ms at 1,000 steps/s):
  one producer, one consumer, no allocation.
* **Consumer.** The task `sot-step` runs on core 1 at priority 5, above the
  motion task (3) and the UI loop (1); Wi-Fi and the network run on core 0.
  It never sleeps for relative intervals:
  * it arms a hardware timer (1 MHz) for 60 µs before the next absolute
    deadline;
  * it blocks on a task notification;
  * it spins the last microseconds;
  * then it executes every event that is due.

  Nothing drifts, because each deadline is absolute.
* **Elastic timeline.** If the task starts late, every later deadline moves
  by the same lag instead of the backlog being fired at once. The lag is paid
  back by at most a tenth of each planned interval, so the motors never run
  more than about 10 % faster than planned. A test checks that this also
  works when events arrive one at a time.
* **Simultaneous edges.** A diagonal Bresenham step is already one event (one
  write). Pulse events planned within 20 µs that step the other axis are
  merged into one write. Different X and Y rates are a Bresenham sequence of
  single-axis and two-axis events on one timeline.
* **Bus ownership during a job.**
  * The motion executor owns the bus between edges. Its health checks run
    only when they fit before the next deadline.
  * `i2cscan` and `i2cdiag` refuse while motion runs.
  * `mcptest` takes the output exclusively: a drawing cannot start then,
    because `enable()` refuses.

## 7. Timing and performance

The kinds of evidence are kept apart (SOT-MOT-008). The full table and how
each number was obtained are in `docs/PERFORMANCE.md`, "V3 motion output".

**Theoretical (bus arithmetic, 400 kHz, SCL period 2.5 µs).**

| Transaction | Bytes (incl. address) | SCL periods (8 + ACK per byte, START, STOP) | Bus time |
|---|---|---|---|
| step pulse [GPIOA, rise, OLATB value, fall] | 5 | 47 | 117.5 µs |
| direction or enable write | 3 | 29 | 72.5 µs |
| one-register read (alive check) | 2 + 2 | 39 | 97.5 µs |

* **STEP high:** 45 µs (two bytes).
* **Theoretical maximum:** 8,511 pulse writes/s on a saturated bus with no
  software overhead. With the model's 30 µs of software per transaction it
  is 6,757/s.
* **At 100 kHz** (the `cyd-i2c100` build) every time is four times longer: a
  pulse write is 470 µs and STEP is high for 180 µs. Measured on the owner's
  board: about 1,470 writes/s at most, and on time up to 1,000 writes/s
  (`docs/PERFORMANCE.md`).
  * Simultaneous X/Y steps share a write.
  * Independent X and Y edges at different times need one write each.
* **Bus utilization at the owner's test rates**, with 148 µs per write
  (117.5 µs of bus + 30 µs modeled overhead, 400 kHz):

| Rate per axis | X and Y together (1 write) | X and Y independent (2 writes) |
|---:|---:|---:|
| 250 steps/s | 3.7 % | 7.4 % |
| 500 | 7.4 % | 14.8 % |
| 1,000 | 14.8 % | 29.6 % |
| 1,500 | 22.2 % | 44.4 % |
| 2,000 | 29.6 % | 59.2 % |
| 3,000 | 44.4 % | 88.8 % |

The real limit is set by the software time per transaction (the Arduino
`Wire` on ESP-IDF 5, FreeRTOS) and by interrupt load, which only a
measurement gives.

**Simulated (firmware simulation, modeled bus).**

* `sketch-o-tron-sim motionbus` runs every look on the four samples (32
  drawings) through the unchanged engine and this backend.
* At the device's drawing speed (120 units/s = 480 steps/s):
  * peak 480 step events/s;
  * peak bus 6.2 %;
  * worst lateness 125 µs (one write);
  * no lost steps.
* At 500 units/s with the limit raised to 3,000:
  * peak 1,870 events/s;
  * peak bus 23.5 % (36.8 % with 100 µs of overhead).
* The planner's acceleration limits on these paths keep the peak below
  about 1,900/s.

**Device-timestamped and logic-analyzer: not measured yet.**

* `mcptest` and `firmware/mcp_check.py` take timestamps on the CYD around
  each I2C transaction: interval mean, min, max, p2p and sd; lateness;
  transaction time; lost steps; the X/Y offset. They cover the owner's rates
  and conditions:
  * idle;
  * display and touch activity;
  * Wi-Fi off and on.

  `--model` measures the CYD's scheduling without the chip.
* The STEP high and low widths at the A4988 inputs, and the true edge
  timing, need a logic analyzer on STEP_X, STEP_Y, DIR_X and DIR_Y
  (section 10).

**Operational limit: provisional.**

* `McpStepperDriver` caps the planner at **1,000 step events/s**, from the
  model: 12.5 % of the bus, 25 % if both axes stepped independently.
* The default drawing speed asks for at most 480.
* This is not a validated limit. It is to be replaced by a conservative
  value from the measurements: the highest rate with no lost pulse and
  bounded jitter under Wi-Fi and display load, with margin.

## 8. Fault handling and safety

| Situation | What happens |
|---|---|
| MCP23017 not detected | `initialize` fails with "MCP23017 not found at 0x20"; the driver reports *not present*; motion is unavailable; nothing is simulated instead |
| Initialization, byte-mode or read-back failure | the pins stay inputs (resistors: drivers off); the driver reports the fault |
| Write NACK, timeout (`Wire` 5 ms) or stuck bus | the executor stops, tries to switch both drivers off, and discards and counts the pending steps. The motion engine stops, invalidates the position and refuses new motion until the output is initialized again. Bus recovery: at start-up, 9 clocks and a STOP when SDA is held low |
| MCP23017 reset during motion (power dip, RESET) | its pins become inputs, so the resistors switch the drivers off and hold STEP low. The executor notices it: an IODIRA check every 20 ms during motion, a full read-back when idle. The result is a motion fault with the position invalidated |
| CYD reset during motion | the expander keeps its last outputs. No new edge can occur without an I2C write, so the motors stop and hold. At start-up the firmware writes the safe latches first, switching the drivers off. The interrupted drawing is marked interrupted and never resumed (SOT-PROD-004) |
| Power interruption | the 12 V and logic power go together through S1; at power-up the resistors keep the drivers off until the firmware has initialized the expander (on the owner's build one driver is on in that interval: section 12, item 8) |
| Unexpected ENABLE state | the periodic read-back compares OLATA with the shadow; a difference is a fault |
| A failed write's edge | treated as unknown: it counts as lost, and the position is invalidated. A successful write is not taken as proof that an edge reached the motor |
| Queue overflow | a driver fault, with the same handling |

**Emergency stop.** S1, the master switch, removes the 12 V motor supply
without depending on the CYD or the bus. That is the independent hardware
stop. The on-screen and browser Stop are ordinary software stops and are not
presented as an emergency stop.

**Limit and home inputs** (GPB4/GPB5) are reserved and not fitted.

* If they are fitted, the executor will poll GPIOB between edges, about every
  10 ms. The worst-case detection latency is then the poll period plus one
  step interval.
* Homing must be slow enough for that latency: at 200 steps/s, about 3 steps.
* A polled limit is not an emergency stop.

**Position integrity.** Any output failure invalidates the position. A
restarted drawing is never resumed; it needs the start point and the erase
confirmation again (SOT-PROD-004, unchanged).

## 9. Physical wiring guide

* **Connectors.**
  * CYD: its own 4-pin 1.25 mm cables (P1, P3, CN1). Nothing is soldered to
    the board.
  * A4 on female headers with a small terminal strip (TB3) beside it.
  * Each A4988 on female headers on a driver board, with:
    * screw terminals for VMOT and GND;
    * a 4-pin JST-XH (or similar) per motor;
    * a 2.54 mm header for its signal cable from A4;
    * R6–R9 on that driver board.
* **Wire routing.**
  * The I2C cable (SDA, SCL, GND) goes from P3 straight down to A4, which
    sits under the CYD's P3 and CN1 connectors.
  * One signal cable goes from A4 to each driver: STEP, DIR and ENABLE
    (3 wires). Its ground is the driver's GND (logic) wire to the star.
    MS1–MS3 are short jumpers on the driver board itself.
* **I2C cable length.** At 400 kHz keep the bus short, under about 30 cm in
  total (rule of thumb: about 100 pF of wire with 2.2 kΩ pull-ups). Twist
  SDA and SCL with GND, or put GND between them in a ribbon. If the bus
  must be longer, measure the rise time, or drop to 100 kHz
  (`SOT_MOTOR_I2C_HZ`) and accept the lower step rate.
* **Motor and logic separation.**
  * 12 V and the motor leads run low on the base plate; logic and I2C run
    high, under the CYD.
  * Cross at right angles; never run I2C or the STEP/DIR cables alongside a
    motor lead.
  * Twist each coil pair, and each 12 V wire with its return.
* **Grounding.**
  * Power returns go to the TB2 star: J1 −, the LM2596 IN−/OUT−, each
    driver's GND (motor), and the CYD's P1-4.
  * Each driver's GND (logic) also goes to TB2.
  * The expander's GND rides in the I2C cable to the CYD's P3-4.
  * Leave CN1-4 free; it would only make a loop.
* **Decoupling placement.** C1/C2 directly across each driver's VMOT and GND
  pins; C3 across the expander module's VCC and GND pins.
* **Enclosure and strain relief.**
  * Tie the motor leads down where they leave through the motor pockets'
    cable ports, so a pull cannot unplug a powered motor.
  * Fix the modules to the base plate.
  * Leave the CYD's cables slack for service.
  * Keep the LM2596 and the drivers' heat sinks clear of wiring.
  * `layout.png` shows a suggested placement; check the size of A4's module
    against the CAD. No printed part changes with V3.

## 10. Power-up and hardware test checklist

Stop at the first step that fails. Leave the motors unplugged until step 9.
**Status, 2026-12-02** (REQ-CHAT-20261202-001 to -004; the owner built the V3 wiring):

* Step 6: the V3 firmware is flashed and boots (`devtool.py boot`, the
  backlight on). The voltages were not measured here.
* Step 7 **passes at 100 kHz only**. `i2cscan` found nothing at first: `i2cdiag` reported that
  SDA (IO21) had no pull-up at the CYD, while SCL (IO22) had one. The expander
  is powered and its RESET is high (the owner measured both).
  * After the owner fitted the SDA pull-up, `i2cscan` finds 0x20 and the
    chip's registers read (IODIRA 0xFF) at 100 and 200 kHz.
  * At 300 and 400 kHz every transaction fails (ESP-IDF
    `ESP_ERR_INVALID_STATE`), so the driver reports "MCP23017 not found at
    0x20 (short read)".
  * `i2cdiag` measures SDA rising in 800 ns and SCL in 100 ns. SDA's pull-up is
    about eight times weaker than SCL's: its resistor is not 2.2 kΩ (22 kΩ is
    a likely mix-up), or it is not at the line. The owner believes it is
    2.2 kΩ and chose to run the bus at 100 kHz: the board runs the
    `cyd-i2c100` build (`pio run -e cyd-i2c100`). Back to `cyd` once
    `i2cdiag` shows `max_hz` 400000.
  * At 100 kHz the driver's start-up check then found the step-write error
    of ADR-000209 (the A/B pointer toggle). With the corrected write it
    initializes: "Motion initialized (driver: A4988 via MCP23017)", ENABLE
    driven high.
* Step 8 **fails**, and **the owner accepted that as a known limitation on
  2026-12-08** ("V3 ENABLE: accept"; section 12, item 8). With the CYD
  powered and nothing written to the expander, the owner measured ENABLE
  low (driver on) on one driver, so the motors held. Expected: high,
  through R3 / R5. Not re-measured since, and not planned; step 8a is not
  recorded. The firmware drives ENABLE high once it has initialized, but
  not before.
* Step 10, CYD side only: `firmware/mcp_check.py` at 100 kHz with the drivers
  disabled. No lost steps; on time up to 1,000 writes/s; the bus saturates
  at about 1,470 writes/s (`docs/PERFORMANCE.md`). The logic-analyzer part
  is not done.
* Step 9: the motors are plugged in and run; whether VREF was set is not
  recorded.
* Steps 11 and 12 **pass** (2026-12-02 and -03, REQ-AUTO-20261203-001):
  * Free-running, both motors jogged on X, Y and diagonals at up to
    1,000 events/s with no lost step. Above about 720 events/s the executor
    lagged by up to about 100 ms (not diagnosed).
  * On the Etch A Sketch, motor X turns the vertical knob, so the profile has
    `swap_xy` and `invert_x` set (no rewiring). The touchscreen arrows and
    the drawing axes then match the toy.
  * Rectangle traces of the whole area: the counts are exact, with no lost
    step.
  * The drivers are disabled when idle (`mcp` shows `driver: disabled`); not
    measured at ENABLE.
* Calibration (`docs/PERFORMANCE.md`): origin at the top-left corner, an
  area of 559 × 388 units (588 × 446 until 2026-12-05) at 4 half-steps per
  unit, a margin of 20 units, `calibrated` set.
  Backlash and millimetres per unit are not measured.
* Step 14, first drawing: a 35 mm circle as a drawing job ran continuously.
  The owner ran a further drawing on 2026-12-03 and stopped it before the flash.
* 2026-12-03 (REQ-CHAT-20261203-011): backed up (whole flash, 460800 baud;
  921600 failed with corrupt data) and flashed with master 75130d6, build
  `cyd-i2c100`: the arrows move while held, the machine-test patterns,
  `/manual/`. It boots (LittleFS mounted, card found, "Motion initialized
  (driver: A4988 via MCP23017)", ready); the stored machine settings were
  kept (`swap_xy`, `invert_x`, 588 × 446, `calibrated`). The boot log shows
  two `i2cWrite(): ... ESP_ERR_INVALID_STATE` lines before the banner; the
  expander initializes after them.
* 2026-12-04 (REQ-CHAT-20261204-001): backed up (whole flash, 460800 baud)
  and flashed with master 95c4d37, build `cyd-i2c100`: the drawing margin
  and Go to origin. It boots (LittleFS mounted, card found, motion
  initialized, ready); the stored machine settings were kept, and the margin
  was set to 20 units (about 5 mm at the unmeasured 0.255 mm per unit). The
  same two `i2cWrite()` lines appear before the banner. The owner's drawings
  had come out badly; before an outline test at three speeds was run, the
  owner found the cause: the knob gears slip on the knobs, because the
  printed case stands off the toy's face and the sockets grip too little of
  the knob. The gears were redesigned (REQ-CHAT-20261204-002); a drawing test
  follows the reprint.
* 2026-12-05 (REQ-CHAT-20261205-001): the reprinted knob gears fitted; the
  board restarted (it boots as before, the same two `i2cWrite()` lines). In
  the log before the restart, while the owner drove the stylus by hand with
  the old gears: "The step queue to the MCP23017 overflowed" (not
  reproduced; not diagnosed). Rectangle traces of the whole 588 × 446 area at
  30, 90 and 150 units/s: exact counts, no lost step reported; on the toy the
  first two close, the 150 units/s trace ends about 5 mm short on its last
  side, and the rectangle ran past the right and bottom edges. The area was
  re-measured at 559 × 388 and set, the margin kept at 20; a rectangle along
  the margin at 120 units/s (the configured maximum) is "fast and accurate"
  (`docs/PERFORMANCE.md`).
* 2026-12-05 (REQ-CHAT-20261205-006): the queue overflow came back on the
  manual screen after taking control from a phone, with "not enough memory"
  in the browser; diagnosed and fixed in 7fa9040 (REQ-CHAT-20261205-005: the
  engine waits for room in the step queue, the web server runs on core 0,
  the live status no longer piles up for a phone that stops reading).
  Backed up (whole flash, 460800 baud,
  `hardware/backup/cyd-board-2026-12-05-before-7fa9040-flash-4MB.bin`, not
  committed) and flashed with 7fa9040, build `cyd-i2c100`, which also
  carries the edge safe zone (4483162). It boots (LittleFS mounted, card
  found, motion initialized, ready with 149,968 bytes free; the same two
  `i2cWrite()` lines); the settings were kept (559 × 388, margin 20,
  `swap_xy`, `invert_x`, calibrated) and motion is idle without a fault.
  Motion and uploads from a phone are left to the owner to try.
* 2026-12-05 (REQ-CHAT-20261205-011): backed up (whole flash, 460800 baud,
  `hardware/backup/cyd-board-2026-12-05-before-138e5cd-flash-4MB.bin`, not
  committed) and flashed with 138e5cd, build `cyd-i2c100` made in a clean
  worktree of the commit (1,979,616 bytes; the uncommitted gallery work was
  not in it). It carries the way in along the border (b99669f,
  REQ-CHAT-20261205-009) and the movement planner (138e5cd,
  REQ-CHAT-20261205-010); both change only newly converted drawings, saved
  jobs keep their path. It boots (LittleFS mounted, card found, motion
  initialized, ready with 148,304 bytes free; the same two `i2cWrite()`
  lines, and "no core dump partition", which the partition table does not
  have); the settings were kept (559 × 388, margin 20, `swap_xy`,
  `invert_x`, calibrated) and motion is idle without a fault. Drawing with
  the new paths is left to the owner.
* Steps 13 and 15 have not been run.

| # | Step | How | Expected |
|---|---|---|---|
| 1–4 | Polarity, switch, 12 V distribution, LM2596 at 5.0 V | V1 README section 7, steps 1–4 | as there |
| 5 | Common ground | continuity from TB2 to every GND pin, C1/C2 −, P1-4, P3-4, A4 GND and A0–A2, R6–R9 ground ends | below 1 Ω |
| 6 | CYD power, V3 firmware | D1 → P1-1 VIN; flash the V3 firmware; `devtool.py boot` | P1-1 about 4.6–4.7 V; boots; the backlight on (IO27); CN1-1 3.3 V |
| 7 | IO21 free, bus alive | before wiring P3: unpowered, P3-1 to GND and to 3.3 V not low-ohm; then wire P3 → A4 and run `i2cscan` | `i2cscan 0x20`; no stuck bus; `i2cdiag` `max_hz` 400000 and both `rise_ns` at most about 250. If not: `i2cdiag` shows each line's pull-up (`pulled_up`, `no_pull_up`, `held_low`) and rise time, the address probe (also with SDA/SCL exchanged; ESP-IDF probes at 100 kHz whatever the bus speed, so `i2cscan` alone does not prove 400 kHz), register reads at 100–400 kHz, and names the likely fault |
| 8 | Safe states (CYD first, then motor power first) | drivers' logic wired, motors unplugged. Power the CYD with the 12 V off, then the other order. Measure before choosing the V3 profile | ENABLE ≥ 2.5 V (off), STEP and DIR about 0 V, MS about 0 V, in both orders |
| 8a | MCP23017 reset | short the expander's RESET to GND for a moment while `mcp` shows it ready | the drivers stay off (ENABLE high); with the V3 profile active, a motion fault and an invalid position |
| 9 | Current limits | V1 README section 2.1; then power off and plug the motors in | VREF = 8 × I × RCS |
| 10 | Waveforms | logic analyzer on STEP_X, STEP_Y, DIR_X, DIR_Y at the A4988 inputs. `mcptest <rate> 5 xy` and `... alt` at 250, 500, 1,000, 1,500, 2,000, 3,000 (`firmware/mcp_check.py`) | STEP high ≈ 45 µs at 400 kHz, 180 µs at 100 kHz (≥ 1 µs), low ≥ 1 µs; DIR changes only between pulses; the intervals and jitter recorded |
| 11 | Driver enable | choose "V3 hardware (A4988 via MCP23017)" (Settings, Machine), jog slowly | ENABLE low only while moving (unless hold-when-idle); the right direction (else swap one coil pair or set invert in the profile) |
| 12 | Independent and simultaneous motion, reversals | jogs on X, Y and diagonals; a small square | both motors smooth; nothing skips |
| 13 | Sustained motion at the validated rates | a long move at each rate that passed step 10, Wi-Fi on and off | no lost steps (the stylus returns to the start mark) |
| 14 | Drawings | representative looks from the simple mode | the drawing matches the preview |
| 15 | I2C failure and recovery | pull SDA or SCL during a slow move | a motion fault, the position invalid, the drivers off; a restart recovers |

Record the results in `docs/PERFORMANCE.md`. Replace the provisional rate
limit only with a measured one.

## 11. Using it

* **Choose the profile:** Settings, Machine, "V3 hardware (A4988 via
  MCP23017)". Without the chip, motion reports "MCP23017 not found at
  0x20".
* **Console:**
  * `i2cscan`;
  * `i2cdiag` (bring-up: each line's pull-up and rise time, the address
    probe, also with SDA/SCL exchanged, register reads at 100, 200, 300 and
    400 kHz, a verdict);
  * `mcp` (state and counters);
  * `mcptest <rate> <seconds> [x|y|xy|alt] [model]` (the drivers stay
    disabled).
* **The device check:** `~/.platformio/penv/bin/python firmware/mcp_check.py
  [--model]` writes `tmp/mcp_check.tsv`.
* **The simulator's bus report:** `build/debug/sketch-o-tron-sim motionbus
  --out DIR [--speed U/S] [--rate N] [--overhead US]`.

## 12. Open questions and limitations

1. **Measurements so far** (`docs/PERFORMANCE.md`):
   * the device-timestamped timing at 100 kHz (2026-12-02);
   * motor runs and the calibration on the owner's machine (2026-12-02 and
     -03).

   Still pending: the logic analyzer, sustained runs, and the lag above about
   720 events/s. The rate limit is provisional.
2. **Software overhead per transaction:** the model assumes 30 µs. The real
   figure (Wire on ESP-IDF 5) decides the achievable rate.
3. **The A/B pointer toggle** is taken from the datasheet (3.2.1) and was
   confirmed on the owner's chip: its start-up check refused the first
   design's write, and the corrected one passes. The waveform has still to
   be seen once on the analyzer.
4. **IO21 free on the owner's board:** expected, since the backlight is
   IO27, but not yet checked (step 7).
5. **Module details:**
   * the MCP23017 breakout's pull-ups, decoupling and size;
   * the A4988 carriers' ENABLE pull-down value, pin order and RCS;
   * the motors' ratings.
6. **Supply parts:** J1 polarity and S1's DC rating, as in V1.
7. **Limit inputs** are reserved; their polling is specified, not
   implemented.
8. **Known limitation, accepted by the owner (2026-12-08): one driver is on
   before the firmware is in charge.** Checklist step 8 failed on the
   owner's build: with the CYD powered and nothing yet written to the
   expander, ENABLE was low on one driver. Once the firmware has started it
   drives both ENABLE lines high and enables a driver only for a move, so
   drawing is not affected, and the expander keeps that state through a
   restart of the CYD (its RESET is not driven by the CYD). What it means
   in use: from switching the power on until the firmware has initialized
   the expander, that motor is energized and holds. It stays so, and warms
   until S1 is switched off, when the firmware does not get that far (it
   does not start, or a machine profile other than V3 is chosen: the
   expander is written only with V3), and it may come back when the
   expander is reset later (a dip of its supply; step 8a is not recorded).
   Section 8's rows "Initialization ... failure", "MCP23017 reset during
   motion" and "Power interruption" rely on the resistors holding the
   drivers off: on this build that holds for one driver only. The cause is
   not established: R3 / R5 (4.7 kΩ to 3.3 V) should hold ENABLE high, and
   whether the pull-up of that driver makes contact was not checked (power
   off, ENABLE to 3.3 V should read about 4.7 kΩ). The specification's
   "Startup and shutdown states are safe" (`docs/ELECTRICAL_V3_SPEC.md`,
   section 28) is therefore not met on this build, by the owner's
   decision.

## Sources

* Microchip, *MCP23017/MCP23S17 16-Bit I/O Expander with Serial Interface*,
  DS20001952, revision D or later.
  * Register map (BANK = 0); IOCON bits; byte and sequential modes (SEQOP);
  * reset values; GPA7/GPB7 output only;
  * 400 kHz at 2.7–5.5 V (1.7 MHz only at higher VDD);
  * RESET biasing; bypass capacitor; VOH; current limits.
* Allegro MicroSystems, *A4988* datasheet: STEP minimum 1 µs high and 1 µs
  low; DIR setup and hold 200 ns; VIH/VIL 0.7/0.3 × VDD; MSx pull-downs;
  ENABLE, RESET and SLEEP.
* Pololu, *A4988 Stepper Motor Driver Carrier*: pin order; RESET floats; at
  least 47 µF on VMOT; never connect or disconnect a motor while powered.
* NXP, *UM10204 I2C-bus specification*: fast mode 400 kHz, rise time
  300 ns, 3 mA sink.
* Espressif / Arduino-ESP32 3.3: `Wire` (timeouts, return codes) and the
  hardware-timer API (`timerBegin`, `timerAlarm`).
* The V1 and V2 references (`hardware/electrical/README.md`,
  `hardware/electrical/v2/README.md`) for the power architecture,
  procedures and the CYD audit.
