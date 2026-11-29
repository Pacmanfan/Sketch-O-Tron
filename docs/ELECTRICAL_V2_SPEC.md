# PROMPT — SKETCH-O-TRON V2 ELECTRICAL ARCHITECTURE
## MCP23017-CENTRIC I/O EXPANSION — ELIMINATE CYD LED/SPEAKER PIN HACKS

### Mission

Redesign the Sketch-O-Tron V1 electrical architecture and wiring documentation into a clean, practical **V2 design centered around the MCP23017 I/O expander**.

The original reason for including the MCP23017 was to reduce the number of individual connections required from the ESP32 CYD board. The CYD should communicate with the MCP23017 over I²C, and the MCP23017 should handle the majority of the machine's peripheral control and input/output connections.

The current V1 diagram does not achieve this objective adequately.

In particular, it shows soldered connections to CYD GPIOs associated with:
- IO4 — onboard red LED
- IO16 — onboard green LED
- IO17 — onboard blue LED
- IO26 — onboard speaker amplifier

These pins should not be casually repurposed as permanent external wiring connections. The V2 design must eliminate this arrangement.

**Do not merely redraw V1 with different labels. Re-evaluate the actual electrical architecture and produce a technically sound V2.**

---

### 1. First: audit the actual hardware and firmware

Before changing the schematic, inspect the existing project sources and establish the actual hardware configuration.

Inspect, at minimum:
- `hardware/electrical/wiring.py`
- `hardware/electrical/connections.md`
- Existing schematic and wiring-generation scripts
- CYD board pin definitions and hardware documentation
- Existing ESP32 firmware GPIO assignments
- A4988 driver connections and configuration
- MCP23017 configuration, address, initialization, and GPIO assignments
- Existing limit-switch, button, and safety input plans

Do not assume the existing diagram is correct simply because it was generated from source.

Establish:
1. Which CYD GPIOs are actually exposed and usable.
2. Which GPIOs are already occupied by the display, touch controller, SD card, LEDs, speaker, or other onboard hardware.
3. Which pins are input-only.
4. Which pins are safe to use during boot and reset.
5. Which pins are available for deterministic stepper pulse generation.
6. Which connections can be moved to the MCP23017 without compromising timing or reliability.

Produce a pin-allocation table showing the existing assignment, proposed V2 assignment, and reason for each decision.

### 2. Target architecture

The MCP23017 should become the central low-speed I/O expansion device.

The intended architecture is:

**ESP32 CYD**
- Communicates with MCP23017 over I²C.
- Retains responsibility for motion timing and step generation.
- Retains the main application, user interface, and motion-control logic.
- Uses no onboard LED or speaker GPIO as a convenient source of external wiring.

**MCP23017**
- Handles peripheral control and low-speed digital I/O.
- Provides the majority of external control and input connections.
- Minimizes the number of CYD GPIOs required for external hardware.
- Uses a single documented I²C address and a properly defined reset state.

**A4988 drivers**
- Receive deterministic STEP signals.
- Receive DIR signals from the appropriate motion-control source.
- Receive ENABLE and microstepping configuration from the MCP23017 where appropriate.
- Retain proper motor-power, logic-power, and ground connections.

### 3. Important motion-control constraint

Do not route step pulses through the MCP23017 merely to achieve a visually cleaner schematic.

The MCP23017 is an I²C GPIO expander, not a dedicated stepper pulse generator. Its I²C transaction latency and timing variability make it unsuitable for reliable, high-rate, deterministic STEP pulse generation.

The preferred V2 arrangement is:

- STEP_X: direct motion-controller output.
- DIR_X: direct motion-controller output, if pin availability permits.
- STEP_Y: direct motion-controller output.
- DIR_Y: direct motion-controller output, if pin availability permits.

However, do not automatically assume four usable CYD GPIOs are available.

Investigate the actual board and determine whether this arrangement is practical without using the onboard LED or speaker connections.

If it is not practical, evaluate a dedicated motion-control/pulse-generation solution as a separate architectural option. Compare its complexity, cost, firmware implications, timing characteristics, and wiring requirements.

Do not substitute MCP23017-generated step pulses as an equivalent solution.

The goal is to minimize CYD external wiring while preserving reliable motion control.

### 4. Move peripheral I/O to the MCP23017

Allocate the MCP23017's 16 GPIOs intelligently.

The following are candidate assignments, subject to actual hardware requirements:

**Stepper driver control**
- X ENABLE
- Y ENABLE
- X MS1
- X MS2
- X MS3
- Y MS1
- Y MS2
- Y MS3

**Inputs and auxiliary controls**
- X limit/home switch
- Y limit/home switch
- Emergency stop or stop input, if implemented electrically
- Auxiliary physical button
- Additional future sensor or control inputs

Do not allocate pins to features that do not physically exist in V2. Clearly distinguish implemented hardware from reserved expansion capacity.

Consider whether both A4988 drivers can share configuration signals where their microstepping settings are always identical. Do not share signals unless the electrical and operational consequences are understood and documented.

Document every MCP23017 pin assignment, including:
- GPIO name
- Direction
- Active-high or active-low behavior
- Pull-up or pull-down requirements
- Default state during reset
- Connected component
- Firmware function

### 5. MCP23017 electrical implementation

Review and explicitly document:

- VDD connected to the correct 3.3 V logic rail.
- VSS connected to common ground.
- SDA and SCL connections to the CYD.
- Appropriate I²C pull-up resistors.
- A0, A1, and A2 address configuration.
- RESET behavior and pull-up.
- INT A and INT B usage, if applicable.
- GPIO input pull-ups and active-low switch wiring.
- Decoupling capacitor placement near the MCP23017.

Use the existing 0x20 address if it remains appropriate.

Do not assume the MCP23017's internal pull-ups eliminate the need to consider proper input wiring and noise immunity.

If interrupts are useful, evaluate using a single interrupt connection to the CYD. Otherwise, polling over I²C is acceptable for low-speed inputs. Do not add another CYD connection without a clear reason.

### 6. CYD connection objective

The CYD should have a clean, minimal external connection interface.

At minimum, its connection to the MCP23017 should consist of:
- SDA
- SCL
- 3.3 V
- GND

Any additional CYD-to-peripheral connections must be explicitly justified.

The only expected direct peripheral connections should be those that genuinely require deterministic timing, principally the stepper motion signals, unless a dedicated motion controller is selected.

Do not use:
- IO4 as an external connection merely because it is available.
- IO16 or IO17 as external connections that interfere with the onboard RGB LED.
- IO26 as an external connection that interferes with the onboard speaker.
- Unverified GPIOs.
- Input-only GPIOs as outputs.

Preserve the onboard CYD display, touch, SD card, LEDs, and speaker functionality wherever practical.

### 7. Power architecture review

Review the complete V1 power architecture rather than blindly copying it.

The V2 schematic must clearly distinguish:

- 12 V incoming supply.
- Main fuse and power switch.
- Switched 12 V motor supply.
- 5 V regulator output.
- CYD supply input.
- 3.3 V logic rail.
- MCP23017 supply.
- A4988 logic supply.
- A4988 VMOT supply.
- Common ground and return paths.

Verify the actual regulator, diode, and CYD input voltage requirements. In particular, establish whether the existing LM2596 plus 1N5819 arrangement is intentional and appropriate.

For each A4988:
- Show VMOT and GND correctly.
- Show VDD and logic GND correctly.
- Show motor coil connections.
- Show ENABLE, MS1/MS2/MS3, RESET, SLEEP, STEP, and DIR.
- Document the required RESET/SLEEP arrangement.
- Show appropriate local motor-supply decoupling.
- Preserve the warning that motor wiring must never be connected or disconnected while powered.

Check that the 3.3 V control signals are electrically compatible with the A4988 logic inputs.

Do not silently change power architecture without documenting the engineering reason.

### 8. Produce a proper V2 schematic

Generate a new V2 electrical schematic that makes the architecture immediately understandable.

The schematic should show:

1. 12 V input, fuse, and switch.
2. Motor power distribution.
3. Logic power regulation.
4. CYD.
5. MCP23017 as the central I/O expansion device.
6. Both A4988 drivers.
7. Both stepper motors.
8. All direct CYD-to-driver motion connections.
9. All MCP23017-to-driver control connections.
10. Limit switches and auxiliary inputs, if implemented.
11. I²C connections.
12. All ground and power connections.

Use clearly distinguishable wire colors and labels.

Show junctions accurately. Crossing wires must not imply electrical connection.

Do not use ambiguous floating labels or unexplained connection stubs.

The schematic must make it obvious that the CYD is not being used as a general-purpose external wiring hub.

### 9. Produce a new wiring and connection guide

Update the connection documentation to match the V2 schematic exactly.

Include:

**CYD connection table**
- CYD pin
- Destination
- Purpose
- Connector or solder connection
- Whether the onboard hardware is affected

**MCP23017 connection table**
- MCP GPIO
- Direction
- Destination
- Active state
- Pull-up/pull-down
- Purpose

**A4988 connection tables**
- Driver pin
- Signal source
- Signal name
- Electrical level
- Purpose

**Power distribution table**
- Source
- Destination
- Voltage
- Wire gauge recommendation
- Fuse or protection requirement, where applicable

**Physical wiring instructions**
- Recommended wire lengths for I²C.
- Grounding and return-path guidance.
- Decoupling capacitor placement.
- Connector recommendations.
- Separation of motor wiring from logic and I²C wiring.
- Strain relief and enclosure considerations.

Use connectors wherever practical. The design should be serviceable and should not depend on a collection of fragile soldered flying wires.

### 10. Source-of-truth and documentation consistency

The schematic, wiring diagram, connection tables, and firmware pin definitions must agree.

Maintain one authoritative source of truth wherever the existing generator architecture supports it.

If `wiring.py` generates the schematic and `connections.md`, preserve that relationship. Do not manually edit generated output in a way that will be overwritten by the next generation.

Create a clearly identified V2 source set. Preserve the V1 design and documentation for historical comparison.

Suggested organization:

- `hardware/electrical/v2/`
- V2 wiring source.
- V2 connection tables.
- V2 schematic output.
- V2 assembly and wiring instructions.
- V2 pin-allocation documentation.

Adapt this to the repository's existing conventions rather than creating redundant parallel systems.

### 11. Firmware compatibility

Review the existing firmware GPIO definitions and MCP23017 driver implementation.

If the V2 design changes GPIO assignments:
- Update the authoritative pin definitions.
- Update MCP23017 initialization.
- Update driver-enable and microstepping control.
- Update limit-switch and auxiliary-input handling.
- Preserve safe driver states during boot, reset, and shutdown.
- Ensure the motion engine continues to generate STEP pulses through the correct deterministic output mechanism.

Do not claim that a wiring diagram is firmware-compatible without checking the actual firmware.

Do not implement hardware-dependent changes that cannot be verified against the actual board.

If a dedicated motion controller is recommended, present that as an architectural proposal and keep it separate from the baseline V2 implementation until approved.

### 12. Validation requirements

Before declaring V2 complete:

- Verify every CYD GPIO against the actual board pinout.
- Verify all MCP23017 assignments.
- Verify I²C address and pull-ups.
- Verify all power rails and voltage levels.
- Verify A4988 logic and motor connections.
- Verify that no onboard LED or speaker pin is repurposed.
- Verify all schematic connections against the connection tables.
- Verify all firmware assignments against the schematic.
- Run any existing electrical-document generation and validation scripts.
- Add automated consistency checks where practical.
- Confirm that the generated schematic and connection tables can be regenerated from the source.

Provide a pin-by-pin comparison of V1 and V2.

Clearly identify any remaining direct CYD connections and explain why each one cannot reasonably be moved to the MCP23017.

### 13. Scope boundaries

This task is an electrical architecture and documentation redesign.

Do not redesign the mechanical assembly, image processing, user interface, or drawing algorithms.

Do not introduce unnecessary hardware complexity just to minimize the number of wires.

Do not sacrifice stepper timing, electrical safety, or reliability for schematic simplicity.

Preserve V1 as a historical reference.

### 14. Definition of Done

V2 is complete when:

- The MCP23017 is genuinely the central peripheral I/O expansion device.
- CYD LED and speaker GPIOs are no longer used for external wiring.
- The CYD has a clean I²C connection to the MCP23017.
- Stepper timing remains deterministic and reliable.
- The number of CYD external connections is minimized and every remaining connection is justified.
- Power distribution is clearly documented and electrically verified.
- Both A4988 drivers and both motors are completely represented.
- The schematic and wiring tables agree.
- Firmware assignments agree with the documented hardware architecture.
- V1 remains preserved.
- V2 documentation can be regenerated and validated.

### Final report

Provide:
1. Summary of the architectural changes.
2. V1 versus V2 CYD pin-allocation table.
3. MCP23017 GPIO assignment table.
4. Final CYD external connection count.
5. Explanation of which signals remain direct and why.
6. Power architecture verification.
7. Updated schematic and wiring-document locations.
8. Validation and test results.
9. Any unresolved hardware questions or assumptions.

**The central design principle: The CYD is the computer. The MCP23017 is the peripheral I/O hub. The motion-control signals retain deterministic timing. The wiring should reflect that architecture.**
