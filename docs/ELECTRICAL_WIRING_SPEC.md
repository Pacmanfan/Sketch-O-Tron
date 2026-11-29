# SKETCH-O-TRON — V1 ELECTRICAL WIRING DIAGRAM

## Mission

Produce a complete, technically accurate, build-ready electrical wiring diagram for the Sketch-O-Tron hardware.

The objective is to create a wiring reference that can be followed physically at the workbench to assemble the complete electrical system.

This is an engineering deliverable, not a conceptual illustration.

## 1. Hardware inventory

The following components are confirmed:

- 1× ESP32-2432S028 CYD (Cheap Yellow Display, ESP32 development board)
- 2× bipolar stepper motors
- 2× A4988 stepper motor driver modules
- 1× MCP23017 16-bit I²C GPIO expander module
- 1× LM2596 adjustable DC-DC buck converter
- 1× 12V DC barrel jack input
- 1× push-on/push-off power switch
- 12V DC power supply
- 5V regulated supply for the CYD

## 2. Power architecture

Design the power distribution around a 12V primary supply.

Power distribution:

12V DC barrel jack
→ Master power switch
→ Main 12V distribution rail

From the 12V rail:

**Branch A — Stepper motor power**
- Supply VMOT on A4988 driver #1.
- Supply VMOT on A4988 driver #2.
- Both drivers share a common ground.

**Branch B — Logic power**
- Supply the LM2596 input with 12V.
- Adjust LM2596 output to precisely 5.0V before connecting electronics.
- Supply the CYD through its appropriate 5V input.
- Establish a common ground between the CYD, LM2596, A4988 drivers and MCP23017.

Do not connect 12V directly to the CYD or MCP23017.

Verify the CYD's actual 5V input arrangement against its board revision before specifying the connection.

## 3. A4988 stepper driver connections

Provide a complete pin-by-pin connection diagram for both A4988 modules.

For each driver identify:

- VMOT
- GND (motor supply)
- VDD
- GND (logic)
- STEP
- DIR
- ENABLE
- RESET
- SLEEP
- MS1
- MS2
- MS3
- 1A
- 1B
- 2A
- 2B

Connect each motor's two coil pairs correctly.

Do not assume motor wire colors. Explain how to identify coil pairs with a multimeter.

Configure RESET and SLEEP correctly for normal operation.

Include appropriate local bulk capacitance across VMOT and GND near each driver, following A4988 manufacturer recommendations.

Specify the required current-limit adjustment procedure for the actual A4988 module and motor ratings.

Never connect or disconnect a stepper motor while its driver is powered.

## 4. CYD control connections

The ESP32 CYD must control both stepper drivers.

Use dedicated ESP32 GPIO outputs for:

- Motor 1 STEP
- Motor 1 DIR
- Motor 2 STEP
- Motor 2 DIR
- Shared or independent ENABLE control as appropriate

Select GPIOs that are actually exposed and safe to use on the ESP32-2432S028.

Account for:
- Existing CYD display connections.
- Touchscreen connections.
- SD card connections.
- Boot-strapping GPIO restrictions.
- UART and USB programming considerations.

Do not invent GPIO availability.

If the current firmware or board pin configuration is available in the repository, inspect it before assigning pins.

Present a GPIO assignment table.

## 5. MCP23017 integration

Include the MCP23017 as an I²C peripheral connected to the CYD.

Show:

- SDA
- SCL
- VCC
- GND
- A0
- A1
- A2
- RESET
- INTA
- INTB
- GPA0–GPA7
- GPB0–GPB7

Determine the appropriate I²C address based on the address-pin configuration.

Identify whether the module has onboard pull-up resistors and whether additional pull-ups are necessary.

Allocate GPIO expander pins for auxiliary controls and future expansion.

Do not use MCP23017 outputs to generate A4988 STEP pulses.

The MCP23017 should handle auxiliary digital I/O, buttons, switches, limit switches and other suitable control signals.

## 6. Power protection and electrical safety

Include:

- Main power switch location.
- Recommended main input fuse.
- Correct polarity at the barrel jack.
- Common ground topology.
- LM2596 adjustment and verification procedure.
- A4988 VMOT bulk capacitors.
- Appropriate wire gauge recommendations for motor power.
- Separation of motor power wiring from sensitive logic and signal wiring.

Identify any components or specifications that must be confirmed before powering the assembly.

## 7. Required deliverables

Produce the following:

### A. Main wiring diagram

A complete, readable schematic showing:

- 12V input.
- Power switch.
- 12V distribution.
- LM2596 converter.
- CYD.
- Both A4988 modules.
- Both stepper motors.
- MCP23017.
- All power, ground, I²C and control connections.

### B. CYD GPIO assignment table

List every assigned ESP32 GPIO, destination, signal name and purpose.

### C. A4988 connection table

Provide separate pin-by-pin tables for driver #1 and driver #2.

### D. MCP23017 connection table

List the I²C connections, address configuration and assigned auxiliary I/O.

### E. Power distribution table

Identify each voltage rail, source, destination and expected current requirements.

### F. Physical assembly layout

Provide a suggested physical arrangement of the components inside the Sketch-O-Tron enclosure.

Minimize interference between motor power wiring and logic wiring.

### G. Initial power-up checklist

Provide a sequential commissioning procedure:

1. Verify barrel jack polarity.
2. Verify switch operation.
3. Verify 12V distribution.
4. Adjust LM2596 to 5.0V without connecting the CYD.
5. Verify common ground.
6. Verify CYD power.
7. Verify MCP23017 I²C detection.
8. Verify A4988 logic power.
9. Set motor current limits.
10. Test each motor independently.
11. Test coordinated motor operation.

## 8. Diagram presentation requirements

The main wiring diagram must be a professional engineering schematic.

Use:
- Clearly identified components.
- Actual pin names.
- Explicit wire connections.
- Color-coded power rails.
- Clearly distinguished ground connections.
- Signal labels.
- Connection junctions.
- Component reference designators.

Use red for positive power, black for ground, blue for I²C, and distinct colors for motor control signals.

Do not draw ambiguous crossing wires.

Do not substitute decorative representations for actual electrical connections.

Include a legend.

## 9. Accuracy requirements

This is a physical build reference.

Do not invent pin assignments, module specifications, current ratings or electrical characteristics.

If a component detail is unknown, explicitly flag it as requiring verification.

Use the actual A4988 and MCP23017 datasheets as technical references.

Inspect the existing Sketch-O-Tron source code and board configuration if available.

If the exact CYD revision or module pinout cannot be established, mark the affected connections provisional rather than presenting guesses as confirmed wiring.

## Final acceptance criteria

The deliverable is accepted only when:

- Every component has been accounted for.
- Every power and ground connection is documented.
- Both motors have complete driver connections.
- The CYD GPIO assignments are validated.
- The MCP23017 is correctly integrated.
- No unsafe voltage connection exists.
- The schematic and connection tables agree.
- The diagram is sufficiently detailed to follow during physical assembly.

The goal is a wiring diagram that a person can use to build Sketch-O-Tron without having to guess where any wire goes.
