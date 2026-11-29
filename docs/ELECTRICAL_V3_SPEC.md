# PROMPT — SKETCH-O-TRON V3 ELECTRICAL AND FIRMWARE ARCHITECTURE
## MCP23017-CONTROLLED STEPPER MOTION — ALL STEP/DIR SIGNALS ROUTED THROUGH I²C GPIO EXPANSION

### Mission

Implement Sketch-O-Tron V3 as a complete electrical and firmware redesign in which **both A4988 stepper drivers receive their STEP and DIR signals exclusively from the MCP23017 I/O expander**.

The ESP32 CYD must no longer have direct STEP or DIR connections to either motor driver.

This is an intentional architectural decision. We want the MCP23017 to serve as the central external I/O controller, substantially reducing the CYD's direct peripheral wiring.

V3 must include:

1. A redesigned electrical schematic.
2. A complete physical wiring and connection guide.
3. An updated CYD/MCP23017 GPIO allocation.
4. A firmware architecture capable of generating motion through MCP23017 outputs.
5. An updated motion-control implementation.
6. Timing and jitter measurements.
7. Motor-control and safety validation.
8. Updated documentation and automated tests.

**Do not simply redraw the existing V1/V2 schematic. Implement the software necessary to make this architecture actually work.**

---

# PART I — ARCHITECTURAL REQUIREMENTS

## 1. Target architecture

The V3 architecture must follow this arrangement:

**ESP32 CYD**
- Runs the Sketch-O-Tron application.
- Runs the existing motion planning and trajectory generation.
- Communicates with the MCP23017 over I²C.
- Schedules and coordinates X/Y motor movements.
- Does not directly drive either A4988 STEP or DIR input.
- Does not use onboard LED or speaker GPIOs for external wiring.

**MCP23017**
- Generates STEP_X.
- Generates DIR_X.
- Generates STEP_Y.
- Generates DIR_Y.
- Controls A4988 ENABLE signals.
- Controls A4988 microstepping configuration.
- Handles appropriate low-speed digital inputs and auxiliary controls.
- Acts as the external GPIO interface for the machine.

**A4988 drivers**
- Receive all four STEP/DIR signals from the MCP23017.
- Receive ENABLE and MS1/MS2/MS3 signals from the MCP23017 where practical.
- Retain appropriate power, ground, reset, and sleep connections.

**Motors**
- X-axis stepper.
- Y-axis stepper.

There must be no direct CYD-to-A4988 STEP or DIR wires in the V3 design.

## 2. Important distinction: motion planning versus motion output

Preserve the existing motion-planning architecture wherever possible.

The existing application, path planner, motion service, simulator, job system, and drawing algorithms should continue to operate through their established interfaces.

The major architectural change is the hardware output backend.

The motion system should continue to generate the intended sequence of X/Y steps, but the hardware implementation must deliver those steps through MCP23017 register writes.

Do not rewrite the drawing engine or path planner merely to accommodate the new electrical interface.

Introduce or adapt a dedicated MCP23017 motion-output backend that implements the existing motion-control contract.

The simulator must remain available and must not require physical MCP23017 hardware.

---

# PART II — ELECTRICAL DESIGN

## 3. MCP23017 pin allocation

Create a complete, documented 16-pin allocation.

Prefer placing all four motion signals on the same MCP23017 GPIO port.

A proposed starting allocation is:

| MCP23017 pin | Signal | Direction | Function |
|---|---|---|---|
| GPA0 | STEP_X | Output | X-axis step pulse |
| GPA1 | STEP_Y | Output | Y-axis step pulse |
| GPA2 | DIR_X | Output | X-axis direction |
| GPA3 | DIR_Y | Output | Y-axis direction |
| GPA4 | ENABLE_X | Output | X-driver enable |
| GPA5 | ENABLE_Y | Output | Y-driver enable |
| GPA6 | MS1_X | Output | X microstep selection |
| GPA7 | MS2_X | Output | X microstep selection |
| GPB0 | MS3_X | Output | X microstep selection |
| GPB1 | MS1_Y | Output | Y microstep selection |
| GPB2 | MS2_Y | Output | Y microstep selection |
| GPB3 | MS3_Y | Output | Y microstep selection |
| GPB4 | X_LIMIT | Input | X home/limit |
| GPB5 | Y_LIMIT | Input | Y home/limit |
| GPB6 | AUX_INPUT | Input | Reserved auxiliary input |
| GPB7 | AUX_OUTPUT | Output | Reserved auxiliary output |

This is a proposed allocation, not permission to assume that every input or output already exists physically.

Inspect the actual hardware and existing firmware. Modify the allocation if needed, but preserve the following priorities:

1. STEP_X, STEP_Y, DIR_X, and DIR_Y must all be on the same MCP23017 port if possible.
2. Both STEP signals should be updateable with one port-register write.
3. Direction changes must be applied before the corresponding motion begins.
4. Driver-enable signals must have safe startup and shutdown states.
5. Unimplemented inputs and outputs must be clearly marked as reserved.

Do not split the four motion signals across ports without documenting why.

## 4. Optimize the motion-output register layout

The motion-output implementation must use efficient MCP23017 register operations.

Important requirements:

- Use the MCP23017 output latch registers (OLATA/OLATB) as the authoritative output state.
- Avoid unnecessary GPIO read-modify-write operations.
- Maintain a software shadow copy of the output latch state.
- Update the STEP_X and STEP_Y bits together when their edges are scheduled simultaneously.
- Avoid individual GPIO library calls for every signal transition if they generate multiple unnecessary I²C transactions.
- Keep the four motion outputs in a single port so one byte write can update all of them.
- Configure the MCP23017's BANK/SEQOP behavior deliberately and document it.
- Do not depend on unspecified register auto-increment behavior.
- Verify the actual register addresses and transaction format against the MCP23017 datasheet.

The firmware should be able to issue one I²C transaction that changes both STEP outputs simultaneously.

Direction updates should be performed before motion starts, not mixed unnecessarily into high-frequency STEP transactions.

## 5. Electrical implementation

The V3 schematic must show:

### MCP23017
- VDD to 3.3 V.
- VSS to common ground.
- SDA to CYD SDA.
- SCL to CYD SCL.
- A0/A1/A2 address configuration.
- RESET pull-up and reset behavior.
- Appropriate decoupling capacitor adjacent to the chip.
- I²C pull-up resistors.
- INT A/INT B usage, if applicable.

Retain address 0x20 if appropriate.

Design the I²C bus for 400 kHz operation at 3.3 V unless actual component documentation establishes another valid operating point.

Do not assume the MCP23017's 1.7 MHz mode is available at 3.3 V.

### A4988 drivers

Both A4988 drivers must receive:

| A4988 signal | Source |
|---|---|
| STEP | MCP23017 |
| DIR | MCP23017 |
| ENABLE | MCP23017 |
| MS1 | MCP23017 |
| MS2 | MCP23017 |
| MS3 | MCP23017 |
| RESET | Properly defined reset arrangement |
| SLEEP | Properly defined sleep arrangement |
| VMOT | Motor supply |
| VDD | Logic supply |
| GND | Common ground |

Document whether RESET and SLEEP are tied together and how they are biased.

Verify that the A4988 logic inputs are compatible with the 3.3 V MCP23017 outputs.

Show the actual motor coil connections and motor power distribution.

Include the required local motor-supply decoupling and the warning that motor connections must never be connected or disconnected while powered.

## 6. Safe hardware startup states

This is a critical requirement.

The MCP23017 powers up with its GPIO pins configured as inputs.

That means firmware cannot assume that its STEP, DIR, or ENABLE outputs immediately enter their desired states after reset.

Design the electrical circuit so that:

- A4988 drivers remain disabled during CYD startup.
- MCP23017 reset cannot accidentally enable either motor.
- STEP inputs cannot receive unintended pulses during initialization.
- DIR inputs have defined electrical states.
- Firmware configures output latches before changing the corresponding pins to outputs.
- Driver enable occurs only after successful MCP23017 initialization and motion-system readiness.

Use external resistors where necessary to guarantee safe states during power-up, reset, and I²C failure.

Do not rely exclusively on software to establish safe motor-driver states.

---

# PART III — FIRMWARE ARCHITECTURE

## 7. Inspect the existing motion system first

Before implementation, inspect:

- Existing motion service.
- Motion planner and trajectory generator.
- Step scheduling implementation.
- Hardware abstraction layer.
- MCP23017 driver.
- I²C bus manager.
- FreeRTOS task structure.
- Existing simulator.
- Position tracking.
- Homing and limit-switch handling.
- Pause, resume, abort, and shutdown paths.

Document how motion currently flows from a drawing command to physical motor outputs.

Identify the narrowest architectural point where the hardware output implementation can be replaced.

Do not duplicate motion planning or create a separate drawing pipeline.

## 8. Implement an MCP23017 motion-output driver

Create a dedicated hardware abstraction for MCP23017 motion output.

Suggested responsibilities:

- MCP23017 initialization.
- Register configuration.
- Output latch shadow state.
- Atomic STEP_X/STEP_Y updates.
- DIR_X/DIR_Y updates.
- Driver enable/disable.
- Microstepping configuration.
- Output-state verification where appropriate.
- Error reporting.
- Safe shutdown.

The interface should distinguish between:

- Motion-critical operations.
- Low-speed peripheral operations.
- Input sampling.
- Initialization and configuration.

Motion-critical operations must not be blocked by unrelated peripheral activity.

A possible interface:

```cpp
class McpMotionOutput {
public:
    bool initialize();

    bool setDirections(bool xForward, bool yForward);

    bool setStepOutputs(bool xHigh, bool yHigh);

    bool setDriverEnabled(bool xEnabled, bool yEnabled);

    bool setMicrostepping(/* axis and mode */);

    void emergencyDisable();

    bool isReady() const;
};
```

Adapt this to existing project conventions. Do not introduce a duplicate interface if the existing hardware abstraction already provides a suitable contract.

## 9. Implement a dedicated motion execution task

The MCP23017 cannot autonomously generate pulses. The ESP32 must schedule the I²C transactions that create the output transitions.

Implement a dedicated, high-priority motion execution task.

Requirements:

- Use a hardware timer or equivalent timing source to establish motion deadlines.
- Use absolute deadlines rather than repeatedly sleeping for relative intervals.
- Avoid cumulative timing drift.
- Keep the motion execution task independent of UI rendering.
- Avoid blocking on unrelated application work.
- Prevent other I²C clients from monopolizing the bus during active motion.
- Use a defined bus ownership/locking strategy.
- Ensure that the motion task cannot be starved by networking or display activity.
- Keep allocation and other unpredictable operations out of the high-frequency motion path.

The task must handle simultaneous and independently scheduled X/Y transitions.

Do not issue a separate MCP23017 transaction for each motor when both motor signals can be changed with one port update.

Do not allow UI code, network code, or other services to modify motion-critical MCP23017 output bits while a drawing job is running.

The motion task must own those bits.

## 10. STEP pulse generation

Implement STEP pulse generation through the MCP23017.

For each scheduled transition:

1. Determine which axis or axes need a rising edge.
2. Update the appropriate STEP bits in the output shadow state.
3. Write the affected port register.
4. Maintain the required STEP high interval.
5. Schedule and issue the falling edge.
6. Update the motion position accounting only according to the established motion contract.

Use the A4988 minimum pulse-width specifications as electrical constraints.

The A4988 requires approximately:
- STEP high: at least 1 µs.
- STEP low: at least 1 µs.
- DIR setup: at least 200 ns.
- DIR hold: at least 200 ns.

The MCP23017 I²C transaction duration will be substantially longer than those minimum pulse widths at 400 kHz.

Nevertheless, measure actual output pulse widths at the driver input.

Do not assume that a requested high duration equals the actual high duration.

### Critical scheduling requirement

A STEP pulse must never be shortened or lost because a later I²C write occurs before the previous output transition has been completed.

The scheduler must explicitly track the current output state and the next required transition.

For simultaneous X/Y rising or falling edges, use one register write whenever possible.

For independent edges, schedule each transition against the common motion timeline.

## 11. Direction handling

DIR is a low-frequency signal and should be handled separately from STEP generation.

Requirements:

- Apply direction changes before the next movement segment.
- Allow sufficient setup time before the first STEP pulse.
- Preserve direction state across consecutive motion segments when it does not change.
- Avoid unnecessary I²C writes.
- Ensure that reversal cannot occur while a STEP pulse is active.
- Respect the A4988 direction setup and hold requirements.

The firmware must not change DIR simply because a new motion command has been received. It must coordinate the change with the motion scheduler.

## 12. X/Y coordinated motion

Preserve the existing coordinated motion behavior.

The system must support:

- X-only movement.
- Y-only movement.
- Simultaneous X/Y movement.
- Different X and Y step rates.
- Diagonal movement.
- Direction reversals.
- Acceleration and deceleration.
- Curves and complex drawing paths.
- Pause and resume.
- Stop and abort.

Use the existing trajectory and interpolation mechanisms wherever possible.

If the current system uses Bresenham-style or equivalent coordinated stepping, preserve its geometric behavior.

The MCP23017 output layer must not change the intended number of steps or the path geometry.

### Simultaneous edge optimization

When X and Y require a step at the same scheduled instant:

- Raise both STEP bits in one output update.
- Lower both STEP bits in one output update.

When only one axis requires a step, update only that axis's STEP bit while preserving the other output states.

Avoid unnecessary writes that create additional timing variation.

---

# PART IV — TIMING, JITTER, AND PERFORMANCE

## 13. Establish the actual performance envelope

Do not hardcode an assumed maximum step rate.

Determine the achievable rate experimentally.

Use the following initial test targets:

| Test | X rate | Y rate |
|---|---:|---:|
| Initial | 250 steps/s | 250 steps/s |
| Low | 500 steps/s | 500 steps/s |
| Normal | 1,000 steps/s | 1,000 steps/s |
| Extended | 1,500 steps/s | 1,500 steps/s |
| High | 2,000 steps/s | 2,000 steps/s |
| Stress | 3,000 steps/s | 3,000 steps/s |

These are test points, not guaranteed operating specifications.

The system must not claim that every target is supported until it has been measured.

Use the 400 kHz I²C bus as the initial design assumption.

A basic three-byte I²C register write takes approximately 27 clock pulses, or 67.5 µs at 400 kHz, excluding additional bus overhead and software latency.

A complete high/low STEP pulse requires at least two output updates.

The practical performance limit will depend on:

- I²C transaction duration.
- Number of output writes.
- Software scheduling latency.
- FreeRTOS task behavior.
- Bus arbitration.
- Other I²C traffic.
- Independent X/Y edge timing.
- Acceleration requirements.

Measure the actual system instead of relying solely on theoretical bus calculations.

## 14. Measure jitter

Provide an instrumentation mode that can execute a repeatable pulse train.

Measure at the physical A4988 STEP inputs using a logic analyzer or oscilloscope.

For every test rate, collect:

- Requested step interval.
- Actual step interval.
- Average interval.
- Minimum interval.
- Maximum interval.
- Peak-to-peak jitter.
- Standard deviation.
- STEP high duration.
- STEP low duration.
- Missed or duplicated pulses.
- X/Y relative edge timing.

Measure both motors operating simultaneously.

Repeat under these conditions:

1. Idle application.
2. Active display rendering.
3. Active UI interaction.
4. Wi-Fi disabled.
5. Wi-Fi active.
6. Sustained drawing workload.
7. Acceleration and deceleration.
8. Direction reversals.

Provide a timing report with actual measured data.

Do not invent or extrapolate hardware measurements.

Clearly distinguish:
- Theoretical bus limits.
- Firmware simulation results.
- Logic-analyzer measurements.
- Physical motor test results.

## 15. Define an operational motion limit

Based on actual measurements, establish a conservative maximum supported step rate.

Do not use the highest rate that occasionally works.

The supported rate must include adequate margin for scheduling variation and other application activity.

Document:

- Maximum tested rate.
- Recommended continuous rate.
- Maximum tested simultaneous X/Y rate.
- Worst measured jitter.
- Any conditions that reduce the supported rate.

If 2,000 steps/s cannot be achieved reliably, establish the actual supported limit rather than attempting to conceal the limitation.

The application must not request a rate higher than the validated hardware limit.

If necessary, adapt acceleration profiles or motion planning to respect the MCP23017 output constraints.

---

# PART V — SAFETY AND FAULT HANDLING

## 16. I²C failure behavior

A failure of the I²C bus must not leave the motion system operating unpredictably.

Handle:

- MCP23017 not detected.
- Initialization failure.
- I²C transaction timeout.
- Bus stuck low.
- Output update failure.
- MCP23017 reset during motion.
- CYD reset during motion.
- Power interruption.
- Unexpected driver-enable state.

The motion service must enter a defined fault state.

Do not continue executing a drawing job when the output state is unknown.

Do not assume a successful I²C API return proves that a physical STEP edge occurred.

The firmware must stop scheduling new motion after a critical output failure and report the fault to the application.

## 17. Emergency stop and limit-switch safety

Do not make the MCP23017/I²C path the sole safety mechanism for emergency stop.

I²C polling and output updates have latency and can fail.

If an emergency stop is implemented, provide an independent hardware mechanism that can disable the drivers or interrupt motor power without depending on successful I²C communication.

For ordinary homing and limit inputs, the MCP23017 may be used if the measured input latency is acceptable.

However:
- Document the input polling interval.
- Document worst-case detection latency.
- Ensure the homing speed is limited appropriately.
- Ensure the motion system stops safely after a limit event.
- Do not represent a software-polled limit input as a hardware emergency stop.

## 18. Position integrity

A motion-output failure creates uncertainty about actual physical position.

If the firmware cannot establish how many steps were physically accepted, invalidate the position estimate as appropriate.

Do not continue drawing from a potentially incorrect position.

Use the existing homing/origin mechanism to recover position.

Preserve the established Sketch-O-Tron rule that a restarted drawing job must not automatically resume without the required position and erase acknowledgement procedure.

---

# PART VI — APPLICATION AND SIMULATOR INTEGRATION

## 19. Preserve the existing application

The new hardware backend must integrate with the existing application.

Preserve:
- Existing image conversion.
- Drawing algorithms and styles.
- Path planning.
- Artwork library.
- Job storage.
- Kiosk workflow.
- Advanced UI.
- Position/origin system.
- Pause/resume/stop behavior.
- Existing simulator.
- Existing job lifecycle.

Do not create a second motion engine.

Do not make the UI communicate directly with the MCP23017.

The application should continue to issue motion commands through the existing motion service.

## 20. Simulator behavior

The simulator must continue to operate without physical hardware.

Introduce a hardware-independent motion-output interface if necessary.

The simulator should be able to consume the same scheduled motion events as the MCP23017 backend.

Use this to test:
- Step counts.
- X/Y synchronization.
- Direction changes.
- Acceleration.
- Pulse ordering.
- Pause/resume.
- Abort.
- Fault recovery.

Add a timing model for MCP23017 transactions if practical, so the simulator can identify motion schedules that exceed the estimated bus budget.

Clearly distinguish modeled timing from real hardware timing.

---

# PART VII — V3 SCHEMATIC AND DOCUMENTATION

## 21. Generate the V3 schematic

Produce a complete V3 electrical schematic showing:

- 12 V power input.
- Fuse and main power switch.
- Motor supply.
- Logic supply.
- CYD.
- MCP23017.
- Both A4988 drivers.
- Both stepper motors.
- All four MCP23017 STEP/DIR connections.
- Driver ENABLE connections.
- Microstepping connections.
- Limit and auxiliary inputs.
- I²C connections.
- Pull-ups and decoupling.
- Ground and power distribution.
- Safety circuitry.

The schematic must make it visually obvious that **all STEP and DIR signals originate at the MCP23017**.

There must be no direct CYD-to-driver STEP/DIR connections.

## 22. Generate complete wiring documentation

Provide:

### CYD connection table
- CYD GPIO.
- Destination.
- Signal.
- Purpose.
- Whether the connection uses an existing onboard function.

### MCP23017 connection table
- MCP pin.
- Signal.
- Direction.
- Destination.
- Active state.
- Default state.
- Pull-up/pull-down.
- Firmware function.

### A4988 connection tables
- Driver.
- Pin.
- Source.
- Signal.
- Voltage level.
- Purpose.

### Power table
- Source.
- Destination.
- Voltage.
- Wire gauge recommendation.
- Protection requirements.

### Physical wiring guide
- Recommended connectors.
- Wire routing.
- I²C cable length guidance.
- Motor/logic separation.
- Grounding.
- Decoupling placement.
- Enclosure and strain relief.

Include a pin-by-pin comparison of V1, V2, and V3.

Preserve previous versions for historical comparison.

## 23. Source-of-truth requirements

Maintain the existing generated-document architecture where possible.

If `hardware/electrical/wiring.py` is the source for schematics and connection tables, update the generator rather than manually editing generated outputs.

Create a distinct V3 source set using repository conventions.

All of the following must agree:
- Schematic.
- Wiring tables.
- Firmware GPIO definitions.
- MCP23017 driver configuration.
- Motion-output implementation.
- Assembly instructions.

Add automated consistency checks where practical.

---

# PART VIII — TESTING AND ACCEPTANCE

## 24. Required software tests

Add tests covering:

- MCP23017 initialization.
- Register configuration.
- Output shadow-state correctness.
- Atomic STEP_X/STEP_Y updates.
- Direction setup sequencing.
- Simultaneous X/Y pulses.
- Independent X/Y pulses.
- No lost or duplicated scheduled edges in the modeled execution.
- Driver-enable sequencing.
- Initialization failure.
- I²C transaction failure.
- Bus timeout.
- Motion abort.
- Position invalidation after uncertain output failure.
- Simulator compatibility.

Test that non-motion MCP23017 operations cannot corrupt STEP/DIR output states.

Test that no unrelated task can modify motion-owned output bits during an active job.

## 25. Required hardware tests

With the MCP23017 and A4988 drivers physically connected:

1. Verify safe startup with the CYD powered first.
2. Verify safe startup with motor power applied first.
3. Verify MCP23017 reset behavior.
4. Verify driver-enable behavior.
5. Verify STEP_X and STEP_Y waveforms.
6. Verify DIR_X and DIR_Y changes.
7. Verify simultaneous pulses.
8. Verify independent motor rates.
9. Verify direction reversals.
10. Run sustained motion at each validated test rate.
11. Run representative Sketch-O-Tron drawing paths.
12. Test I²C failure and recovery.

Use a logic analyzer or oscilloscope for timing verification.

Do not claim physical validation if only the simulator has been used.

## 26. Regression testing

Run the existing project test suites and the repository's required verification workflow.

At minimum:
- Existing unit tests.
- Integration tests.
- Simulator tests.
- Image regression tests.
- Web tests.
- `scripts/run_tests.py --tier t2`.
- PlatformIO firmware build.

Preserve all existing functionality.

Document any test that cannot be run and why.

---

# PART IX — IMPLEMENTATION WORKFLOW

## 27. Repository discipline

Follow the existing repository workflow:

- Read `AGENTS.md`.
- Inspect existing requirements and architecture.
- Use `scripts/claim.py` and the established request/work tracking system.
- Create or update requirements.
- Record architectural decisions in an ADR.
- Maintain verification evidence.
- Keep changes focused and reviewable.
- Run the required tests before declaring completion.
- Commit and push according to the project's established process.

Do not begin by replacing large portions of the motion engine.

First document the existing architecture, then implement the narrowest suitable hardware-backend change.

## 28. Definition of Done

V3 is complete only when:

- Both STEP signals originate exclusively from the MCP23017.
- Both DIR signals originate exclusively from the MCP23017.
- There are no direct CYD-to-A4988 STEP/DIR wires.
- The MCP23017 has a documented, verified pin allocation.
- The firmware generates motion through the MCP23017 backend.
- Both motors can move independently and simultaneously.
- Coordinated X/Y drawing still works.
- Acceleration and deceleration work within the validated rate envelope.
- Startup and shutdown states are safe.
- I²C failures produce a controlled motion fault.
- The simulator remains functional.
- Existing drawing and UI functionality is preserved.
- Timing and jitter have been measured and documented.
- The V3 schematic and wiring documentation agree with the firmware.
- All required tests and builds pass.
- V1 and V2 documentation remain preserved.

## 29. Final engineering report

Provide:

1. V3 architecture summary.
2. V1/V2/V3 wiring comparison.
3. Final CYD GPIO allocation.
4. Complete MCP23017 pin assignment.
5. STEP/DIR register-write strategy.
6. Motion task scheduling architecture.
7. I²C bus utilization calculations.
8. Theoretical maximum output rate.
9. Measured sustained X-axis rate.
10. Measured sustained Y-axis rate.
11. Measured simultaneous X/Y rate.
12. Average, minimum, maximum, and peak-to-peak jitter.
13. STEP high/low pulse measurements.
14. Fault handling and safety behavior.
15. Firmware and schematic file locations.
16. Test and build results.
17. Outstanding hardware limitations.

Clearly label all results as theoretical, simulated, or physically measured.

Do not report a successful physical motor test unless the motors were actually connected and tested.

---

# FINAL DESIGN PRINCIPLE

**The ESP32 CYD is the computer. The MCP23017 is the external I/O and motion-signal interface. Both A4988 drivers receive every STEP and DIR signal from the MCP23017. The existing motion planner remains responsible for drawing geometry, while a dedicated motion-output backend translates its commands into carefully scheduled I²C register updates.**

The purpose of V3 is to prove that this simpler wiring architecture can deliver adequate drawing performance without compromising motion quality or safety.
