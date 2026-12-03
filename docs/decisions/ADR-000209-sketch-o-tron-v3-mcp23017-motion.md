# ADR-000209: Sketch-O-Tron V3: every STEP and DIR from the MCP23017, driven by an MCP23017 motion-output backend behind the existing stepper contract

**Status:** ACCEPTED; amended by ADR-000210 (MS1–MS3 wired on the drivers for half step; GPA6, GPA7, GPB0–GPB3 spare); decision 2 corrected 2026-12-02 (the step write, REQ-CHAT-20261202-004: see "Correction")
**Date:** 2026-11-29
**Type:** architecture (hardware, firmware)
**Requirements:**
* `docs/requirements/sketch_o_tron_electrical.md`: SOT-ELEC-013..017 (new), SOT-ELEC-007 (amended), SOT-ELEC-004/011 (scoped to V1/V2);
* `docs/requirements/sketch_o_tron.md`: SOT-MOT-003..008 (new), SOT-PROD-003 and SOT-HAL-002 (amended).

**Request:** REQ-CHAT-20261129-002 (owner's prompt: `docs/ELECTRICAL_V3_SPEC.md`)
**Supersedes:**
* ADR-000208 (V2, proposed; the owner superseded it);
* for the current design, ADR-000206 decisions 1–3 (V1's GPIO plan). ADR-000206 stays the record of V1.

## Context

The owner decided that both A4988 drivers take STEP and DIR from the MCP23017
and that the CYD drives no driver input. This makes the expander the
machine's external I/O and motion-signal interface. The owner asked for the
firmware that makes this work, not only a redrawn schematic. The owner also
asked for:

* safe hardware states;
* measured timing;
* a defined fault behaviour.

**How motion flows today.** A drawing command reaches the hardware like this:

```text
Application::startDrawing ──▶ job steps ──▶ MotionEngine::enqueue (validated, limits)
motion task, every 1 ms ──▶ Application::motionTick ──▶ MotionEngine::advance(elapsed)
    trapezoidal profile + Bresenham ──▶ IStepperDriver::setDirection / step(sx, sy)
```

`advance()` emits all the steps that fell due in each millisecond, back to
back. The only hardware-specific point is the `IStepperDriver`
implementation; until now there were the simulated driver and the null
driver. That interface is the narrowest place to replace the output.

## Decision

1. **Electrical (hardware/electrical/v3/).**
   * The CYD is wired only at its connectors (P1 power, P3 I2C, CN1 3.3 V:
     6 wires, 2 signals).
   * The MCP23017 (0x20, 3.3 V, 400 kHz) drives STEP_X/Y and DIR_X/Y on GPA0–3,
     ENABLE_X/Y on GPA4–5 and MS1–3 X/Y on GPA6, GPA7, GPB0 and GPB1–3. This
     is the owner's allocation, kept. GPB4–6 are reserved inputs and GPB7 a
     reserved output.
   * Resistors make the safe state independent of software:
     * ENABLE has 4.7 kΩ pull-ups;
     * STEP and DIR have 10 kΩ pull-downs at the drivers;
     * MS uses the A4988 pull-downs;
     * RESET is biased.
   * I2C pull-ups are 2.2 kΩ, with C3 decoupling at the module.
   * S1 is the hardware stop.
   * `v3/wiring.py` is the single source. Its check reads the firmware's pin
     and bus definitions and fails on any disagreement.
2. **Register strategy (core/hal/mcp23017.*).**
   * IOCON = SEQOP (byte mode, BANK 0) is set deliberately. The address
     pointer then does not increment: it toggles between the A and B
     register of a pair (DS20001952C, section 3.2.1).
   * OLAT shadows are authoritative.
   * A step is one transaction, [GPIOA, rise, OLATB value, fall]. A GPIO
     write goes to the output latch, so this writes OLATA, OLATB (unchanged)
     and OLATA. Both STEP bits move in the same byte when simultaneous. The
     high time is two bytes on the bus (45 µs at 400 kHz), so no later write
     can shorten a pulse.
   * A DIR change is its own write, only when it changes, placed before its
     pulse.
   * Initialization runs in this order:
     1. probe the chip;
     2. write IOCON;
     3. write the safe latches;
     4. check the pointer on the chip: a three-byte read from OLATA, then a
        step-shaped write that changes only DIR_X;
     5. set IODIR;
     6. read every configured register back.
3. **A backend, not a second engine (core/motion/mcp_stepper.*,
   core/motion/step_executor.*).**
   * `McpStepperDriver` implements `IStepperDriver`. `MotionEngine` passes
     each step's due time (`stepTimed`, a defaulted addition to the
     interface; the other drivers are unchanged).
   * The driver turns steps into timed events at due + 4 ms in a fixed
     ring. A `StepExecutor` plays them at their absolute deadlines: in
     order, merging simultaneous edges, with an elastic timeline (no
     catch-up bursts, at most 10 % faster while repaying lag).
   * The executor is the only writer of motion-owned bits.
   * The planner, jobs, UI, API and simulator are unchanged. The
     `mcp23017` machine profile selects the platform's driver.
4. **Execution on the device (firmware/src/esp_mcp.cpp).**
   * The task `sot-step` runs on core 1 at priority 5, above the motion task.
     A hardware-timer alarm wakes it just before each deadline; it then
     spins the last microseconds.
   * The bus is protected by the output's lock.
   * At start-up, a stuck bus gets 9 recovery clocks.
   * IO21 is freed on the resistive board (backlight on IO27 only,
     `SOT_MOTOR_BUS`).
   * Console: `i2cscan`, `mcp`, and `mcptest`, a repeatable pulse train; its
     `model` mode measures the scheduling on a board without the chip.
5. **Rate limit.**
   * `IStepperDriver::maxStepRate` caps the speed `MotionEngine` plans.
   * The V3 value is provisional, 1,000 events/s from the bus model, to be
     replaced by a measured one.
6. **Faults.** These are all faults of the driver:
   * no chip, an initialization or byte-mode failure;
   * a failed write, a timeout or stuck bus;
   * a chip reset, found by a one-register check every 20 ms during motion
     and a full read-back when idle;
   * a queue overflow.

   The motion engine notices a driver fault even when idle, stops, discards
   and counts the pending steps, and invalidates the position. Nothing moves
   until the output is initialized again.

## Alternatives rejected

* **A STEP pulse as two writes (rise, then fall).** It costs 145 µs instead
  of 118 µs of bus time. The high time would also depend on scheduling
  between the writes. Kept only as a manual instrumentation option
  (`setStepOutputs`).
* **Bit-level GPIO calls through a library.** They cost a read-modify-write
  per signal, several transactions per edge.
* **Splitting the motion signals across ports.** One byte could then not
  move both STEPs.
* **Writing DIR inside the pulse transaction.** The owner asked for direction
  writes separate from the high-frequency step writes. A separate write
  costs one transaction per reversal only.
* **Stepping straight from the 1 ms motion task.** Steps would leave in bursts
  on a 1 ms grid, and the task would block on I2C.
* **A second motion engine, or a separate drawing pipeline for V3.** The owner
  ruled both out.
* **Interrupts from the expander.** No input is fitted. Fitted inputs will be
  polled by the executor between edges, with a documented latency.
* **Dropping the steps queued at stop.** The engine has already counted them,
  so the position would be wrong. Draining them (at most 4 ms of motion)
  keeps it true.

## Conflict recorded

`AGENTS.md` (Repository Constraints) says that no motor GPIO, driver chip or
battery hardware is assigned or assumed anywhere. The owner's V3 decision
requires the firmware to drive an A4988 through the MCP23017. This decision
does that only through `core/hal/hal.h`. The CYD still assigns no STEP/DIR
GPIO, so the invariant `no-motor-gpio` holds. A missing chip reports the
motors as unavailable (SOT-HAL-001). `AGENTS.md` is protected. Its wording
stays with the pending PROCESS-CHANGE request REQ-AUTO-20261128-002, whose
proposed wording ("until a motor-driver request implements and verifies
it") fits V3. A follow-up note on that request records this.

## Consequences

* The firmware grows by 29,920 bytes (1,921,520 → 1,951,440). 145,712 bytes
  of the 2 MB application partition remain.
* The device starts with the machine profile it had. "V3 hardware (A4988 via
  MCP23017)" is chosen in Settings, Machine, once the board is built.
* Timing evidence is in `docs/PERFORMANCE.md`, separated into theoretical,
  simulated, device-timestamped and logic-analyzer results. Only the first
  two exist yet: the board was not connected for this change, and the V3
  hardware is not built. The rate limit stays provisional until the
  measurements exist.
* REQ-AUTO-20261128-001 (motor firmware for the V1 pins) is covered by V3
  for its IO21 and I2C-scan items. Its V1 STEP/DIR target is withdrawn. A
  follow-up note records this.
* No printed part changes.

## Correction (2026-12-02, REQ-CHAT-20261202-004)

The first version of decision 2 assumed that byte mode keeps the pointer on
one register, and wrote a step as [OLATA, rise, fall]. The datasheet says
otherwise: "A special mode (Byte mode with IOCON.BANK = 0) causes the address
pointer to toggle between associated A/B register pairs" (DS20001952C,
section 3.2.1). The fall byte would have gone to OLATB. Initialization step 4
caught this on the owner's chip and refused motion ("byte mode did not hold").
The register model the tests used had the same wrong assumption.

What changed:

* **The step write is [GPIOA, rise, OLATB value, fall].**
  * In byte mode the pointer runs GPIOA → GPIOB → GPIOA, which writes OLATA,
    OLATB (rewritten with its shadow) and OLATA.
  * A chip reset by a power dip is back in sequential mode. There it runs
    GPIOA → GPIOB → OLATA: the same latches, and never IODIR. The pins stay
    inputs, and the resistors keep the drivers off until the 20 ms alive
    check finds the reset.
  * A step starting at OLATA would have rolled over into IODIRA in
    sequential mode, making port A outputs with ENABLE low. The integration
    test `mcp_motion_chip_reset_during_motion_is_detected` found this.
* **The cost:** one byte more per step. The high time is two bytes: 45 µs at
  400 kHz, 180 µs at 100 kHz. A pulse write is 47 SCL periods instead of 38.
* **Initialization step 4** first reads three bytes from OLATA (expected:
  OLATA, OLATB, OLATA; no side effects). It then makes the step-shaped write
  with DIR_X.
* **BANK = 1 was not chosen.** BANK = 1 keeps the pointer on one register
  but moves every register address. After a CYD restart the chip could still
  be in either bank, and a write meant for IOCON could land on OLATA.
* **The register model** now toggles the A/B pointer in byte mode. Two fault
  modes now prove that initialization refuses a chip whose pointer behaves
  otherwise: `setIgnoreSeqop` (increments) and `setFixedPointer` (stays put,
  the old assumption).

The owner's board runs the bus at 100 kHz for now (PlatformIO environment
`cyd-i2c100`): its SDA edge is too slow for 400 kHz (`i2cdiag`,
REQ-CHAT-20261202-003). The design default stays 400 kHz. The measurements
at 100 kHz are in `docs/PERFORMANCE.md`.
