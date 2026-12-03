#!/usr/bin/env python3
"""Sketch-O-Tron V3 electrical architecture (REQ-CHAT-20261129-002, SOT-ELEC-013..017, ADR-000209).

In V3 the MCP23017 is the machine's external I/O and motion-signal
interface. Both A4988 drivers take STEP, DIR and ENABLE from it; their
MS1-MS3 are wired at each driver for half step (MS1 to +3.3 V, MS2 and MS3
to GND; REQ-CHAT-20261129-005, ADR-000210). The CYD drives no driver input directly and uses only its connectors (P1
power, P3 I2C, CN1 3.3 V). The firmware's MCP23017 motion backend
(core/hal/mcp23017.*, core/motion/step_executor.*, core/motion/mcp_stepper.*)
schedules every edge as an I2C register write.

One data model holds every component, pin and connection of V3. The
schematic (wiring_diagram.svg), the layout (layout.svg), the connection
tables (connections.md) and the pin allocation with the V1/V2/V3 comparison
(pin_allocation.md) are generated from it. The drawing primitives, the wire
list and its connectivity proof are shared with V1 and V2 (../wirelib.py),
which are kept unchanged for comparison.

The check also reads the firmware's own pin and bus definitions
(core/hal/mcp23017.h `v3pins`, firmware/include/board.h `SOT_MOTOR_*`)
and fails when they and this schematic disagree.

    python3 hardware/electrical/v3/wiring.py check   # rules, firmware agreement, generated files current, self-test
    python3 hardware/electrical/v3/wiring.py build   # rules, then write the SVGs, the Markdown (and PNGs with a headless browser)

Standard library only.
"""
import copy
import html
import importlib.util
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ELEC = HERE.parent
ROOT = ELEC.parent.parent
BOARD_H = ROOT / "firmware/include/board.h"
MCP_H = ROOT / "core/hal/mcp23017.h"
sys.path.insert(0, str(ELEC))
import wirelib as lib  # noqa: E402
from wirelib import box, warn, pin, ground, port, port_left, resistor_v, md_table  # noqa: E402


def load(name, path):
    """Another revision's wiring.py, read only (every revision's file has the same name)."""
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


REVISION = "Revision 3 (draft) · 2026-11-29 · not built or powered"
I2C_HZ = 400000            # fast mode at 3.3 V; the 1.7 MHz mode is not used
LEAD_REFS = "CRD"

# ---------------------------------------------------------------------------
# Components
# ---------------------------------------------------------------------------
COMPONENTS = {
    "J1": dict(name="12 V DC barrel jack", part="panel jack, 11 mm hole (owner)", pins=["+", "-"],
               note="Centre pin = +12 V is assumed (the usual 'centre positive' adapter). Check the symbol on the power supply and measure before connecting anything.", provisional=True),
    "F1": dict(name="Input fuse", part="T2A slow-blow, 5 x 20 mm in an inline holder", pins=["1", "2"],
               note="Protects the wiring; sized for about 1.5 A of load (estimate, see the power table)."),
    "S1": dict(name="Master power switch (the hardware stop)", part="push-on/push-off, 12.5 mm hole (owner)", pins=["1", "2"],
               note="Switches +12 V after the fuse: it removes motor power without depending on the CYD or the I2C bus. Its DC current rating is not known: it must be rated for at least 2 A at 12 V DC.", provisional=True),
    "A5": dict(name="LM2596 buck converter module", part="LM2596 adjustable module", pins=["IN+", "IN-", "OUT+", "OUT-"],
               note="Input up to 40 V, 3 A (TI LM2596 datasheet). Set the output to 5.0 V with nothing connected to it."),
    "D1": dict(name="CYD back-feed diode", part="1N5819 Schottky, 1 A 40 V", pins=["A", "K"],
               note="Stops the CYD's USB 5 V from feeding back into the LM2596 when USB is plugged in with the 12 V switched off."),
    "A1": dict(name="ESP32-2432S028R (CYD)", part="resistive-touch CYD, development board (backlight on IO27)",
               pins=["P1-1 VIN", "P1-2 TX", "P1-3 RX", "P1-4 GND", "P3-1 IO21", "P3-2 IO22", "P3-3 IO35", "P3-4 GND",
                     "CN1-1 3V3", "CN1-2 IO27", "CN1-3", "CN1-4 GND"],
               note="Only the board's connectors are used. Nothing is soldered to the board; the RGB LED (IO4, IO16, IO17), the speaker (IO26), the microSD slot, the display and the touch controller keep their functions. The firmware drives only IO27 as the backlight when the motor bus is on (board.h SOT_MOTOR_BUS)."),
    "A2": dict(name="A4988 driver #1 (motor 1, X, left knob)", part="A4988 carrier (Pololu pin-out)",
               pins=["ENABLE", "MS1", "MS2", "MS3", "RESET", "SLEEP", "STEP", "DIR", "VMOT", "GND (motor)", "2B", "2A", "1A", "1B", "VDD", "GND (logic)"],
               note="Pin order of the Pololu carrier and the common clones; check the silkscreen of your modules."),
    "A3": dict(name="A4988 driver #2 (motor 2, Y, right knob)", part="A4988 carrier (Pololu pin-out)",
               pins=["ENABLE", "MS1", "MS2", "MS3", "RESET", "SLEEP", "STEP", "DIR", "VMOT", "GND (motor)", "2B", "2A", "1A", "1B", "VDD", "GND (logic)"],
               note="As A2."),
    "A4": dict(name="MCP23017 I2C expander module (I/O and motion-signal interface)", part="MCP23017 breakout",
               pins=["VCC", "GND", "SCL", "SDA", "RESET", "A0", "A1", "A2", "INTA", "INTB"] + [f"GPA{i}" for i in range(8)] + [f"GPB{i}" for i in range(8)],
               note="Breakout boards differ: some have pull-ups on SDA/SCL and RESET, a decoupling capacitor or address jumpers. Check yours (see the MCP23017 table)."),
    "M1": dict(name="Stepper motor 1 (X)", part="bipolar stepper, 4 wires (owner)", pins=["coil A", "coil A'", "coil B", "coil B'"],
               note="Rated current and coil resistance are not known yet: read the label or datasheet; they set the current limit.", provisional=True),
    "M2": dict(name="Stepper motor 2 (Y)", part="bipolar stepper, 4 wires (owner)", pins=["coil A", "coil A'", "coil B", "coil B'"],
               note="As M1.", provisional=True),
    "C1": dict(name="VMOT bulk capacitor, driver #1", part="100 uF 35 V electrolytic", pins=["+", "-"],
               note="Pololu: at least 47 uF across VMOT and GND, close to the board; the Allegro application circuit shows 100 uF."),
    "C2": dict(name="VMOT bulk capacitor, driver #2", part="100 uF 35 V electrolytic", pins=["+", "-"], note="As C1."),
    "C3": dict(name="MCP23017 decoupling capacitor", part="100 nF ceramic", pins=["1", "2"],
               note="The datasheet asks for a bypass capacitor from VDD to VSS. Solder it across the module's VCC and GND pins; leave it out only if the module already has one next to the chip.", provisional=True),
    "R1": dict(name="I2C SDA pull-up (400 kHz)", part="2.2 kOhm", pins=["1", "2"],
               note="Sized for 400 kHz (rise time under 300 ns with up to about 100 pF). With the module's own pull-up in parallel the total must stay at or above 1.1 kOhm (3 mA sink, I2C specification): leave R1 out if the module already has 2.2 kOhm or less.", provisional=True),
    "R2": dict(name="I2C SCL pull-up (400 kHz)", part="2.2 kOhm", pins=["1", "2"], note="As R1.", provisional=True),
    "R3": dict(name="ENABLE_X pull-up (driver #1 off whenever the expander does not drive it)", part="4.7 kOhm", pins=["1", "2"],
               note="Holds A2's ENABLE high (outputs off) at power-up, during the expander's reset and when its pins are inputs. 4.7 k because the carrier's own ENABLE pull-down is of unknown value (check: ENABLE reads at least 2.5 V before the firmware runs)."),
    "R4": dict(name="MCP23017 RESET pull-up", part="10 kOhm", pins=["1", "2"], note="The datasheet: RESET must be externally biased. Not needed if the module already pulls it up."),
    "R5": dict(name="ENABLE_Y pull-up (driver #2 off whenever the expander does not drive it)", part="4.7 kOhm", pins=["1", "2"], note="As R3, for A3."),
    "R6": dict(name="STEP_X pull-down", part="10 kOhm", pins=["1", "2"], note="Holds STEP_X low while the expander's pins are inputs (power-up, reset, a loose cable): no stray step. At the driver."),
    "R7": dict(name="DIR_X pull-down", part="10 kOhm", pins=["1", "2"], note="Gives DIR_X a defined level while the expander does not drive it. At the driver."),
    "R8": dict(name="STEP_Y pull-down", part="10 kOhm", pins=["1", "2"], note="As R6, for A3."),
    "R9": dict(name="DIR_Y pull-down", part="10 kOhm", pins=["1", "2"], note="As R7, for A3."),
    "TB1": dict(name="+12 V distribution", part="terminal strip or lever connectors", pins=["IN", "OUT1", "OUT2", "OUT3"], note=""),
    "TB2": dict(name="Ground star point", part="ground bus: 8-way terminal strip, or two linked 5-way lever connectors", pins=["1", "2", "3", "4", "5", "6", "7", "8"], note="The one point where the power returns meet."),
    "TB3": dict(name="+3.3 V distribution", part="small terminal strip next to A4", pins=["IN", "1", "2", "3", "4", "5", "6"], note="Fed from the CYD's CN1-1 (its 3.3 V regulator)."),
}

CLASSES = {
    "12V": ("#b00020", 4.0, "+12 V (motor and input power)"),
    "12VIN": ("#b00020", 4.0, "+12 V before the switch"),
    "5V": ("#e03131", 3.0, "+5 V (CYD supply)"),
    "3V3": ("#ff7b7b", 2.4, "+3.3 V (logic supply)"),
    "GND": ("#111111", 2.4, "ground"),
    "I2C": ("#1c64d6", 2.0, "I2C (SDA, SCL)"),
    "STEP": ("#2b8a3e", 2.0, "STEP (from the MCP23017)"),
    "DIR": ("#7048e8", 2.0, "DIR (from the MCP23017)"),
    "EN": ("#e67700", 2.0, "ENABLE (active low)"),
    "COILA": ("#c2255c", 2.6, "motor coil A pair"),
    "COILB": ("#5c7c0d", 2.6, "motor coil B pair"),
    "RST": ("#ff7b7b", 2.0, "expander RESET (pulled up)"),
}
RAILS = {"+12V": 12.0, "+12V_IN": 12.0, "+12V_FUSED": 12.0, "+5V_LM": 5.0, "+5V_CYD": 4.7, "+3V3": 3.3, "EXP_RESET": 3.3}

# The expander's 16 GPIOs (owner's allocation, docs/ELECTRICAL_V3_SPEC.md section 3, kept).
# signal = the net name = the firmware's v3pins constant. implemented = hardware that exists.
EXPANDER_IO = [
    dict(pin="GPA0", signal="STEP_X", dir="out", dest="A2 STEP", active="rising edge = one microstep", default="input (hi-Z): R6 holds STEP_X low", pull="R6 10 kOhm to GND", fw="step pulses, motor 1 (byte-mode write: rise and fall in one transaction)", implemented=True),
    dict(pin="GPA1", signal="STEP_Y", dir="out", dest="A3 STEP", active="rising edge = one microstep", default="input (hi-Z): R8 holds STEP_Y low", pull="R8 10 kOhm to GND", fw="step pulses, motor 2 (same OLATA write as STEP_X when simultaneous)", implemented=True),
    dict(pin="GPA2", signal="DIR_X", dir="out", dest="A2 DIR", active="high = positive", default="input (hi-Z): R7 holds DIR_X low", pull="R7 10 kOhm to GND", fw="direction, motor 1 (own write, before the pulse it belongs to)", implemented=True),
    dict(pin="GPA3", signal="DIR_Y", dir="out", dest="A3 DIR", active="high = positive", default="input (hi-Z): R9 holds DIR_Y low", pull="R9 10 kOhm to GND", fw="direction, motor 2", implemented=True),
    dict(pin="GPA4", signal="ENABLE_X", dir="out", dest="A2 ENABLE", active="low = outputs on", default="input (hi-Z): R3 holds ENABLE high, driver off", pull="R3 4.7 kOhm to +3.3 V", fw="driver 1 on/off, queued in order with the pulses", implemented=True),
    dict(pin="GPA5", signal="ENABLE_Y", dir="out", dest="A3 ENABLE", active="low = outputs on", default="input (hi-Z): R5 holds ENABLE high, driver off", pull="R5 4.7 kOhm to +3.3 V", fw="driver 2 on/off", implemented=True),
    dict(pin="GPA6", signal="SPARE_A6", dir="out", dest="spare (not connected)", active="—", default="output low after start-up", pull="—", fw="spare output, held low; drove MS1_X until the step size was wired at the drivers (REQ-CHAT-20261129-005)", implemented=False),
    dict(pin="GPA7", signal="SPARE_A7", dir="out", dest="spare (not connected)", active="—", default="output low after start-up", pull="—", fw="spare output, held low; drove MS2_X until the step size was wired at the drivers (REQ-CHAT-20261129-005) (output-only pin)", implemented=False),
    dict(pin="GPB0", signal="SPARE_B0", dir="out", dest="spare (not connected)", active="—", default="output low after start-up", pull="—", fw="spare output, held low; drove MS3_X until the step size was wired at the drivers (REQ-CHAT-20261129-005)", implemented=False),
    dict(pin="GPB1", signal="SPARE_B1", dir="out", dest="spare (not connected)", active="—", default="output low after start-up", pull="—", fw="spare output, held low; drove MS1_Y until the step size was wired at the drivers (REQ-CHAT-20261129-005)", implemented=False),
    dict(pin="GPB2", signal="SPARE_B2", dir="out", dest="spare (not connected)", active="—", default="output low after start-up", pull="—", fw="spare output, held low; drove MS2_Y until the step size was wired at the drivers (REQ-CHAT-20261129-005)", implemented=False),
    dict(pin="GPB3", signal="SPARE_B3", dir="out", dest="spare (not connected)", active="—", default="output low after start-up", pull="—", fw="spare output, held low; drove MS3_Y until the step size was wired at the drivers (REQ-CHAT-20261129-005)", implemented=False),
    dict(pin="GPB4", signal="X_LIMIT", dir="in", dest="X home / limit switch (not fitted)", active="low (switch to GND)", default="input", pull="when fitted: 10 kOhm to +3.3 V and 100 nF to GND at the switch", fw="reserved: homing / limit, polled by the executor between edges", implemented=False),
    dict(pin="GPB5", signal="Y_LIMIT", dir="in", dest="Y home / limit switch (not fitted)", active="low (switch to GND)", default="input", pull="when fitted: as GPB4", fw="reserved: homing / limit", implemented=False),
    dict(pin="GPB6", signal="AUX_INPUT", dir="in", dest="auxiliary input (not fitted)", active="—", default="input", pull="when fitted: as GPB4", fw="reserved", implemented=False),
    dict(pin="GPB7", signal="AUX_OUTPUT", dir="out", dest="auxiliary output (not fitted)", active="—", default="output low after start-up", pull="—", fw="reserved; the only output a non-motion caller may set (setAuxOutput); output-only pin", implemented=False),
]
OUTPUT_ONLY = {"GPA7", "GPB7"}
MOTION = {"STEP_X", "STEP_Y", "DIR_X", "DIR_Y"}


def _signal_net(e):
    drv = e["dest"].split()[0]
    pinname = e["dest"].split()[1]
    cls = {"STEP": "STEP", "DIR": "DIR", "ENABLE": "EN"}[pinname]
    members = [f"A4.{e['pin']}", f"{drv}.{pinname}"]
    pull = {"STEP_X": "R6.2", "DIR_X": "R7.2", "STEP_Y": "R8.2", "DIR_Y": "R9.2", "ENABLE_X": "R3.2", "ENABLE_Y": "R5.2"}.get(e["signal"])
    if pull:
        members.append(pull)
    return dict(name=e["signal"], cls=cls, members=members, note=e["fw"])


NETS = [
    dict(name="+12V_IN", cls="12VIN", members=["J1.+", "F1.1"], note="jack centre pin to fuse"),
    dict(name="+12V_FUSED", cls="12VIN", members=["F1.2", "S1.1"], note="fuse to switch"),
    dict(name="+12V", cls="12V", members=["S1.2", "TB1.IN", "TB1.OUT1", "TB1.OUT2", "TB1.OUT3", "A2.VMOT", "A3.VMOT", "C1.+", "C2.+", "A5.IN+"],
         note="switched 12 V rail: the two VMOT pins and the LM2596 only"),
    dict(name="+5V_LM", cls="5V", members=["A5.OUT+", "D1.A"], note="LM2596 output, set to 5.0 V"),
    dict(name="+5V_CYD", cls="5V", members=["D1.K", "A1.P1-1 VIN"], note="about 4.7 V after the Schottky, the same as the CYD gets from USB through its own Schottky"),
    dict(name="+3V3", cls="3V3", members=["A1.CN1-1 3V3", "TB3.IN", "TB3.1", "TB3.2", "TB3.3", "TB3.4", "TB3.5", "TB3.6",
                                          "A4.VCC", "A2.VDD", "A3.VDD", "A2.RESET", "A2.SLEEP", "A3.RESET", "A3.SLEEP", "A2.MS1", "A3.MS1",
                                          "R1.1", "R2.1", "R3.1", "R4.1", "R5.1", "C3.1"],
         note="from the CYD's 3.3 V regulator (CN1-1); the logic rail of the expander and both drivers, each driver's RESET+SLEEP (normal operation) and MS1 (half step)"),
    dict(name="GND", cls="GND", members=["J1.-", "TB2.1", "TB2.2", "TB2.3", "TB2.4", "TB2.5", "TB2.6", "TB2.7", "TB2.8", "A5.IN-", "A5.OUT-",
                                         "A2.GND (motor)", "A3.GND (motor)", "C1.-", "C2.-", "A1.P1-4 GND", "A1.P3-4 GND",
                                         "A4.GND", "A2.GND (logic)", "A3.GND (logic)", "A4.A0", "A4.A1", "A4.A2", "C3.2",
                                         "R6.1", "R7.1", "R8.1", "R9.1", "A2.MS2", "A2.MS3", "A3.MS2", "A3.MS3"],
         note="one ground (also each driver's MS2 and MS3: half step); the power returns meet at TB2, the expander's ground rides in the I2C cable"),
    dict(name="I2C_SDA", cls="I2C", members=["A1.P3-1 IO21", "A4.SDA", "R1.2"], note=""),
    dict(name="I2C_SCL", cls="I2C", members=["A1.P3-2 IO22", "A4.SCL", "R2.2"], note=""),
    dict(name="EXP_RESET", cls="RST", members=["A4.RESET", "R4.2"], note="pulled up to +3.3 V"),
] + [_signal_net(e) for e in EXPANDER_IO if e["implemented"]] + [
    dict(name="M1_COIL_A", cls="COILA", members=["A2.1A", "M1.coil A"], note=""),
    dict(name="M1_COIL_A'", cls="COILA", members=["A2.1B", "M1.coil A'"], note=""),
    dict(name="M1_COIL_B", cls="COILB", members=["A2.2A", "M1.coil B"], note=""),
    dict(name="M1_COIL_B'", cls="COILB", members=["A2.2B", "M1.coil B'"], note=""),
    dict(name="M2_COIL_A", cls="COILA", members=["A3.1A", "M2.coil A"], note=""),
    dict(name="M2_COIL_A'", cls="COILA", members=["A3.1B", "M2.coil A'"], note=""),
    dict(name="M2_COIL_B", cls="COILB", members=["A3.2A", "M2.coil B"], note=""),
    dict(name="M2_COIL_B'", cls="COILB", members=["A3.2B", "M2.coil B'"], note=""),
]


def _unconnected():
    u = {
        "A1.P1-2 TX": "serial console and programming (UART0, IO1): keep free",
        "A1.P1-3 RX": "serial console and programming (UART0, IO3): keep free",
        "A1.P3-3 IO35": "input only, no pull-up: reserved for the expander's INTA if fitted inputs ever need an interrupt; V3 polls, so no wire",
        "A1.CN1-2 IO27": "the backlight on this board (verified: the picture appears with IO27 high): do not connect",
        "A1.CN1-3": "IO22 per the community pin table, unconnected on the manufacturer's schematic; IO22 is already used on P3: leave free",
        "A1.CN1-4 GND": "ground; the CYD is already grounded through P1-4 (to TB2) and P3-4 (the I2C cable): a third ground wire would only make a loop",
        "A4.INTA": "not wired: no input is fitted; fitted inputs are polled by the executor between edges (README section 7)",
        "A4.INTB": "not needed",
    }
    for e in EXPANDER_IO:
        if not e["implemented"]:
            u[f"A4.{e['pin']}"] = ("reserved input: " if e["dir"] == "in" else "reserved output: ") + e["dest"]
    return u


UNCONNECTED = _unconnected()

LANDING = {
    "C1.+": "A2.VMOT", "C1.-": "A2.GND (motor)",
    "C2.+": "A3.VMOT", "C2.-": "A3.GND (motor)",
    "A2.RESET": "A2.SLEEP", "A3.RESET": "A3.SLEEP",
    "R1.1": "A4.VCC", "R2.1": "A4.VCC", "R3.1": "A4.VCC", "R4.1": "A4.VCC", "R5.1": "A4.VCC",
    "C3.1": "A4.VCC", "C3.2": "A4.GND",
    "R6.1": "A2.GND (logic)", "R7.1": "A2.GND (logic)", "R8.1": "A3.GND (logic)", "R9.1": "A3.GND (logic)",   # pull-downs at the driver
    "A4.GND": "A1.P3-4 GND", "A1.P3-4 GND": None,
    "A4.A0": "A4.GND", "A4.A1": "A4.GND", "A4.A2": "A4.GND",
    # the step size, wired at each driver (REQ-CHAT-20261129-005): MS1 high, MS2 and MS3 low = half step
    "A2.MS1": "A2.VDD", "A2.MS2": "A2.GND (logic)", "A2.MS3": "A2.GND (logic)",
    "A3.MS1": "A3.VDD", "A3.MS2": "A3.GND (logic)", "A3.MS3": "A3.GND (logic)",
}
# A4988 datasheet table 1: (MS1, MS2, MS3) -> steps per full step
A4988_STEP_TABLE = {(0, 0, 0): 1, (1, 0, 0): 2, (0, 1, 0): 4, (1, 1, 0): 8, (1, 1, 1): 16}
OWN_WIRES = {
    "I2C_SDA": [("A1.P3-1 IO21", "A4.SDA"), ("R1.2", "A4.SDA")],
    "I2C_SCL": [("A1.P3-2 IO22", "A4.SCL"), ("R2.2", "A4.SCL")],
    "EXP_RESET": [("R4.2", "A4.RESET")],
    "ENABLE_X": [("A4.GPA4", "A2.ENABLE"), ("R3.2", "A4.GPA4")],
    "ENABLE_Y": [("A4.GPA5", "A3.ENABLE"), ("R5.2", "A4.GPA5")],
    "STEP_X": [("A4.GPA0", "A2.STEP"), ("R6.2", "A2.STEP")],
    "DIR_X": [("A4.GPA2", "A2.DIR"), ("R7.2", "A2.DIR")],
    "STEP_Y": [("A4.GPA1", "A3.STEP"), ("R8.2", "A3.STEP")],
    "DIR_Y": [("A4.GPA3", "A3.DIR"), ("R9.2", "A3.DIR")],
}
INTERNAL = [("A1.P1-4 GND", "A1.P3-4 GND", "both are the CYD's ground (manufacturer schematic)")]

GPIO = [
    dict(gpio=21, where="P3-1 (connector)", signal="I2C_SDA", dest="A4 SDA", dir="open-drain", status="provisional",
         prereq="IO21 is the backlight on the manufacturer's schematic revision; on this board the backlight is IO27. The V3 firmware no longer drives IO21 as a backlight (board.h SOT_MOTOR_BUS = 1) but IO21 being free is not yet checked on the board: with the board unpowered, IO21 (P3-1) must show no low resistance to GND or 3.3 V, and `i2cscan` must not report a stuck bus."),
    dict(gpio=22, where="P3-2 (connector)", signal="I2C_SCL", dest="A4 SCL", dir="open-drain", status="confirmed", prereq=""),
]

A4988 = dict(vmot=(8, 35), vdd=(3.0, 5.5), vih_frac=0.7, vil_frac=0.3, bulk_min_uf=47)


def net_of(p):
    return lib.net_of(p, NETS)


def wire_list():
    return lib.wire_list(NETS, LANDING, OWN_WIRES, LEAD_REFS)


def i2c_address():
    bits = {a: 0 if net_of(f"A4.{a}")["name"] == "GND" else 1 for a in ("A0", "A1", "A2")}
    return 0x20 | (bits["A2"] << 2) | (bits["A1"] << 1) | bits["A0"]


def cyd_wire_count():
    return sum(1 for a, b, _, k in wire_list() if a.startswith("A1.") or b.startswith("A1."))


# ---------------------------------------------------------------------------
# The firmware's definitions (one source each; the check compares)
# ---------------------------------------------------------------------------
FW_STEP_DIVISION = [None]


def firmware_pins():
    """core/hal/mcp23017.h v3pins: {name: (port, bit)}; the comment must agree with the shift."""
    text = MCP_H.read_text()
    block = text[text.index("namespace v3pins {"):text.index("// End of the pin table")]
    pins, errors = {}, []
    for m in re.finditer(r"constexpr uint8_t (\w+) = 1u << (\d);\s*// GP([AB])(\d)", block):
        name, shift, port, bit = m.group(1), int(m.group(2)), m.group(3), int(m.group(4))
        if shift != bit:
            errors.append(f"core/hal/mcp23017.h: {name} is 1u << {shift} but commented GP{port}{bit}")
        pins[name] = (port, bit)
    address = re.search(r"constexpr uint8_t kAddress = 0x([0-9A-Fa-f]+);", text)
    division = re.search(r"constexpr int kStepDivision = (\d+);", text)
    if not division:
        errors.append("core/hal/mcp23017.h: no kStepDivision (the step size the firmware assumes)")
    FW_STEP_DIVISION[0] = int(division.group(1)) if division else None
    iocon = re.search(r"constexpr uint8_t kIoconValue = (\w+);", text)
    return pins, int(address.group(1), 16) if address else None, iocon.group(1) if iocon else None, errors


def firmware_bus():
    text = BOARD_H.read_text()
    get = lambda name: int(re.search(rf"#define\s+{name}\s+(\d+)", text).group(1)) if re.search(rf"#define\s+{name}\s+(\d+)", text) else None
    return dict(enabled=get("SOT_MOTOR_BUS"), sda=get("SOT_MOTOR_SDA"), scl=get("SOT_MOTOR_SCL"), hz=get("SOT_MOTOR_I2C_HZ"))


# ---------------------------------------------------------------------------
# Rules
# ---------------------------------------------------------------------------
def check(verbose=True):
    errors, provisional = [], []
    idx = lib.pin_index(COMPONENTS)
    seen = {}
    for n in NETS:
        for m in n["members"]:
            if m not in idx:
                errors.append(f"net {n['name']}: unknown pin {m}")
            if m in seen:
                errors.append(f"pin {m} is in two nets: {seen[m]} and {n['name']}")
            seen[m] = n["name"]
    for m in UNCONNECTED:
        if m not in idx:
            errors.append(f"unconnected list: unknown pin {m}")
        if m in seen:
            errors.append(f"pin {m} is listed as unconnected but is in net {seen[m]}")
    for p in idx:
        if p not in seen and p not in UNCONNECTED:
            errors.append(f"pin {p} is neither connected nor listed as deliberately free")

    # ---- the CYD: connectors only; no STEP/DIR (or any driver input) from it (SOT-ELEC-013)
    for p in COMPONENTS["A1"]["pins"]:
        if not re.match(r"(P1|P3|CN1)-\d", p):
            errors.append(f"A1.{p}: V3 uses only the CYD's connectors")
    for n in NETS:
        ms = n["members"]
        # (MS1-MS3 sit on the +3.3 V and GND rails, which the CYD also supplies: they are wired, not driven, and have their own rule)
        if any(m.startswith("A1.") for m in ms) and any(m.startswith(("A2.", "A3.")) and m.split(".")[1] in ("STEP", "DIR", "ENABLE") for m in ms):
            errors.append(f"net {n['name']}: a CYD pin drives an A4988 input directly")
    v2 = load("sot_wiring_v2", ELEC / "v2/wiring.py")
    audit = {r["gpio"]: r for r in v2.CYD_AUDIT}
    a1_signal = {m: n["name"] for n in NETS for m in n["members"] if m.startswith("A1.") and re.search(r"\bIO\d+\b", m)}
    for g in GPIO:
        n_, label = g["gpio"], f"IO{g['gpio']} ({g['signal']})"
        p = next((m for m in a1_signal if re.search(rf"\bIO{n_}\b", m)), None)
        if p is None or a1_signal[p] != g["signal"]:
            errors.append(f"{label}: the GPIO table and the nets disagree")
        free, why = v2.audit_verdict(audit[n_])
        if not free or why != "yes":
            errors.append(f"{label}: the audit says {why}")
        if g["status"] == "provisional":
            provisional.append(f"IO{n_} {g['signal']}: {g['prereq']}")
    if len(a1_signal) != len(GPIO):
        errors.append("every CYD GPIO in a net must be in the GPIO table")

    # ---- every motion signal comes from the MCP23017, on port A (SOT-ELEC-014)
    for sig in MOTION:
        ms = next(n for n in NETS if n["name"] == sig)["members"]
        src = [m for m in ms if m.startswith("A4.")]
        if len(src) != 1 or not src[0].startswith("A4.GPA"):
            errors.append(f"{sig} must come from one MCP23017 port-A pin")
        if any(m.startswith("A1.") for m in ms):
            errors.append(f"{sig}: no CYD pin may be on a STEP/DIR net")

    # ---- the expander table, and the firmware's definitions agree with it (SOT-ELEC-015)
    pins16 = [f"GPA{i}" for i in range(8)] + [f"GPB{i}" for i in range(8)]
    if [e["pin"] for e in EXPANDER_IO] != pins16:
        errors.append("the expander table must list GPA0-GPA7 and GPB0-GPB7 in order")
    fw, fw_addr, fw_iocon, fw_err = firmware_pins()
    errors += fw_err
    for e in EXPANDER_IO:
        p = f"A4.{e['pin']}"
        if e["pin"] in OUTPUT_ONLY and e["dir"] != "out":
            errors.append(f"{p}: output only (datasheet), but listed as {e['dir']}")
        n = net_of(p)
        if e["implemented"] and (n is None or n["name"] != e["signal"]):
            errors.append(f"{p}: implemented in the table but its net is {n['name'] if n else 'missing'}")
        if not e["implemented"] and n is not None:
            errors.append(f"{p}: reserved in the table but connected to {n['name']}")
        want = (e["pin"][2], int(e["pin"][3]))
        if fw.get(e["signal"]) != want:
            errors.append(f"firmware disagrees: core/hal/mcp23017.h has {e['signal']} at {fw.get(e['signal'])}, the schematic at {e['pin']}")
        for k in ("dir", "active", "default", "pull", "fw", "dest"):
            if not e.get(k):
                errors.append(f"{p}: the table has no {k}")
    if set(fw) != {e["signal"] for e in EXPANDER_IO}:
        errors.append(f"firmware disagrees: v3pins names {sorted(set(fw) ^ {e['signal'] for e in EXPANDER_IO})} that the schematic does not (or vice versa)")
    ports = {fw[s][0] for s in MOTION if s in fw}
    if ports != {"A"}:
        errors.append("the four motion signals must share port A so one OLATA write updates both STEPs")
    if fw_addr != i2c_address():
        errors.append(f"firmware address 0x{fw_addr or 0:02X} differs from A0-A2 (0x{i2c_address():02X})")
    if fw_iocon != "IOCON_SEQOP":
        errors.append("the firmware must configure byte mode (IOCON = SEQOP) deliberately")
    bus = firmware_bus()
    sda = next(g["gpio"] for g in GPIO if g["signal"] == "I2C_SDA")
    scl = next(g["gpio"] for g in GPIO if g["signal"] == "I2C_SCL")
    if bus != dict(enabled=1, sda=sda, scl=scl, hz=I2C_HZ):
        errors.append(f"firmware bus {bus} differs from the schematic (IO{sda}/IO{scl}, {I2C_HZ} Hz, enabled)")

    # ---- safe states without software (SOT-ELEC-016)
    for drv, axis in (("A2", "X"), ("A3", "Y")):
        en = net_of(f"{drv}.ENABLE")
        pulls = [m for m in en["members"] if m.startswith("R")]
        if len(pulls) != 1 or net_of(pulls[0].split(".")[0] + ".1")["name"] != "+3V3":
            errors.append(f"{drv}: ENABLE needs a pull-up to +3.3 V (driver off whenever the expander does not drive it)")
        for sig in ("STEP", "DIR"):
            n = net_of(f"{drv}.{sig}")
            pulls = [m for m in n["members"] if m.startswith("R")]
            if len(pulls) != 1 or net_of(pulls[0].split(".")[0] + ".1")["name"] != "GND":
                errors.append(f"{drv}: {sig} needs a pull-down to GND (no stray step, defined direction)")
            elif LANDING.get(pulls[0].split(".")[0] + ".1") != f"{drv}.GND (logic)":
                errors.append(f"{drv}: the {sig} pull-down belongs at the driver")

    # ---- A4988 drivers
    for ref, cap in (("A2", "C1"), ("A3", "C2")):
        if not A4988["vmot"][0] <= RAILS["+12V"] <= A4988["vmot"][1] or net_of(f"{ref}.VMOT")["name"] != "+12V":
            errors.append(f"{ref}: VMOT must be on the 12 V rail")
        vdd = RAILS.get(net_of(f"{ref}.VDD")["name"], 0)
        if not A4988["vdd"][0] <= vdd <= A4988["vdd"][1] or A4988["vih_frac"] * vdd > 3.3 * 0.9:
            errors.append(f"{ref}: VDD {vdd} V must make 3.3 V outputs a valid high")
        tie = net_of(f"{ref}.RESET")
        if tie is None or f"{ref}.SLEEP" not in tie["members"] or RAILS.get(tie["name"]) != 3.3:
            errors.append(f"{ref}: RESET and SLEEP must be tied together to the logic supply")
        if net_of(f"{cap}.+")["name"] != "+12V" or net_of(f"{cap}.-")["name"] != "GND" or LANDING.get(f"{cap}.+") != f"{ref}.VMOT":
            errors.append(f"{cap}: bulk capacitor across {ref}'s own VMOT and GND")
        if int(re.match(r"(\d+)", COMPONENTS[cap]["part"]).group(1)) < A4988["bulk_min_uf"]:
            errors.append(f"{cap}: less than {A4988['bulk_min_uf']} uF")
        for p in ("ENABLE", "STEP", "DIR"):
            ms = net_of(f"{ref}.{p}")["members"]
            if not any(m.startswith("A4.GP") for m in ms) or any(m.startswith(("A2.", "A3.")) and not m.startswith(ref + ".") for m in ms):
                errors.append(f"{ref}.{p} must be driven by the expander, for this driver alone")
        # the step size is wired at the driver (REQ-CHAT-20261129-005): each MS pin on a rail, jumpered to the driver's own
        # VDD or GND (logic), and the pattern is the step size the firmware assumes
        levels = []
        for p in ("MS1", "MS2", "MS3"):
            n = net_of(f"{ref}.{p}")
            if n is None or n["name"] not in ("+3V3", "GND") or any(m.startswith("A4.") for m in n["members"]) and n["name"] not in ("+3V3", "GND"):
                errors.append(f"{ref}.{p} must be wired to +3.3 V or GND at the driver (the step size is not driven)")
                levels.append(None)
                continue
            want = f"{ref}.VDD" if n["name"] == "+3V3" else f"{ref}.GND (logic)"
            if LANDING.get(f"{ref}.{p}") != want:
                errors.append(f"{ref}.{p}: its jumper belongs on the driver's own {want.split('.')[1]}")
            levels.append(1 if n["name"] == "+3V3" else 0)
        division = A4988_STEP_TABLE.get(tuple(levels))
        if division is None:
            errors.append(f"{ref}: MS1-MS3 {levels} is not a step size of the A4988")
        elif FW_STEP_DIVISION[0] is not None and division != FW_STEP_DIVISION[0]:
            errors.append(f"{ref}: MS1-MS3 wired for 1/{division} step, but the firmware assumes 1/{FW_STEP_DIVISION[0]} (core/hal/mcp23017.h kStepDivision)")

    # ---- MCP23017 and the bus
    if net_of("A4.VCC")["name"] != "+3V3":
        errors.append("A4: VCC must be on the CYD's +3.3 V")
    for a in ("A0", "A1", "A2", "RESET"):
        if net_of(f"A4.{a}") is None:
            errors.append(f"A4.{a} must be biased (datasheet)")
    if LANDING.get("C3.1") != "A4.VCC" or LANDING.get("C3.2") != "A4.GND":
        errors.append("C3 must decouple the expander at its own pins")
    for name, pull in (("I2C_SDA", "R1"), ("I2C_SCL", "R2")):
        if f"{pull}.2" not in net_of(f"{pull}.2")["members"] or net_of(f"{pull}.1")["name"] != "+3V3":
            errors.append(f"{name}: needs its pull-up to +3.3 V")
        ohms = float(re.match(r"([\d.]+)", COMPONENTS[pull]["part"]).group(1)) * 1000
        if ohms > 2.7e3 and I2C_HZ >= 400000:
            errors.append(f"{pull}: {ohms:.0f} Ohm is too weak for {I2C_HZ} Hz (rise time)")
        if 3.3 / ohms > 3e-3:
            errors.append(f"{pull}: {ohms:.0f} Ohm exceeds the 3 mA sink current")
    rail3 = net_of("A1.CN1-1 3V3")["members"]
    if [m for m in rail3 if m in ("A1.CN1-1 3V3", "A5.OUT+")] != ["A1.CN1-1 3V3"]:
        errors.append("+3V3 must have exactly one source, the CYD's regulator")

    # ---- power: no 12 V or 5 V on a logic input
    for n in NETS:
        v = RAILS.get(n["name"], 0)
        for m in n["members"]:
            ref = m.split(".")[0]
            if v > 5.5 and (ref in ("A1", "A4") or m.endswith(".VDD")):
                errors.append(f"{m}: 12 V would reach a logic part")
            if 3.6 < v <= 5.5 and (ref == "A4" or m.endswith(".VDD")):
                errors.append(f"{m}: 5 V would reach a 3.3 V logic input")

    errors += lib.wiring_errors(NETS, LANDING, OWN_WIRES, INTERNAL, LEAD_REFS)
    # V1 and V2 are preserved and still pass their own checks
    errors += [f"V1: {e}" for e in load("sot_wiring_v1", ELEC / "wiring.py").check(verbose=False)[0]]
    errors += [f"V2: {e}" for e in v2.check(verbose=False)[0]]

    if verbose:
        for e in errors:
            print("ERROR", e)
        print(f"V3 wiring check: {len(NETS)} nets, {len(idx)} pins ({len(UNCONNECTED)} deliberately free), {len(GPIO)} CYD GPIOs "
              f"({len(provisional)} provisional), {cyd_wire_count()} wires at the CYD, I2C 0x{i2c_address():02X} at {I2C_HZ // 1000} kHz, "
              f"firmware pins {len(fw)} agree; {len(errors)} errors")
    return errors, provisional


# ---------------------------------------------------------------------------
# Schematic
# ---------------------------------------------------------------------------
class Drawing(lib.Drawing):
    def __init__(self, w, h):
        super().__init__(w, h, NETS, CLASSES)


def build_schematic():
    W, H = 1960, 1400
    d = Drawing(W, H)
    d.text(30, 40, "Sketch-O-Tron V3 — electrical wiring diagram", 22, weight="bold")
    d.text(30, 62, "REQ-CHAT-20261129-002 · generated from hardware/electrical/v3/wiring.py · connections.md and pin_allocation.md come from the same data; the check compares it with the firmware", 11.5, fill="#5a6675")
    d.text(30, 82, "Every STEP and DIR signal starts at the MCP23017 (A4). The CYD only talks I2C to it: no CYD pin reaches a driver input.", 11.5, weight="bold", fill="#2b8a3e")

    rail_y, trunk_x = 150, 1730
    box(d, 30, 108, 140, 222, "J1", "", provisional=True)
    d.text(38, 145, "12 V DC jack", 11, weight="bold")
    d.text(38, 160, "centre +", 10, fill="#5a6675")
    pin(d, 140, rail_y, "R", "+", 0)
    pin(d, 140, 196, "R", "−", 0)
    d.wire("+12V_IN", [(140, rail_y), (178, rail_y)])
    d.add(f'<rect x="178" y="{rail_y - 7}" width="60" height="14" rx="7" fill="#fff" stroke="#33415c" stroke-width="1.6"/>'
          f'<line x1="178" y1="{rail_y}" x2="238" y2="{rail_y}" stroke="#33415c" stroke-width="1.2"/>', 3)
    d.text(208, rail_y - 14, "F1 T2A", 11, anchor="middle", weight="bold")
    d.wire("+12V_FUSED", [(238, rail_y), (272, rail_y)])
    d.add(f'<circle cx="276" cy="{rail_y}" r="3.5" fill="#33415c"/><circle cx="328" cy="{rail_y}" r="3.5" fill="#33415c"/>'
          f'<line x1="276" y1="{rail_y}" x2="322" y2="{rail_y - 18}" stroke="#33415c" stroke-width="2"/>', 3)
    d.text(302, rail_y - 26, "S1 power (hardware stop)", 11, anchor="middle", weight="bold")
    warn(d, 395, rail_y - 30)
    d.wire("+12V", [(328, rail_y), (trunk_x, rail_y)])
    d.text(560, rail_y - 10, "+12 V switched rail (TB1): motor power and the LM2596 only", 12, weight="bold", fill="#b00020")
    d.wire("GND", [(140, 196), (160, 196), (160, 206)])
    ground(d, 160, 206)

    box(d, 420, 240, 620, 352, "A5", "LM2596", "buck module, set 5.0 V")
    pin(d, 420, 290, "L", "IN+", 0)
    pin(d, 420, 325, "L", "IN−", 0)
    pin(d, 620, 290, "R", "OUT+", 0)
    pin(d, 620, 325, "R", "OUT−", 0)
    d.wire("+12V", [(380, rail_y), (380, 290), (420, 290)])
    d.dot(380, rail_y, "+12V")
    d.wire("GND", [(420, 325), (396, 325), (396, 334)])
    ground(d, 396, 334)
    d.wire("+5V_LM", [(620, 290), (664, 290)])
    d.add('<path d="M 668 280 L 668 300 L 690 290 Z" fill="#33415c"/><line x1="691" y1="279" x2="691" y2="301" stroke="#33415c" stroke-width="2.4"/>', 3)
    d.text(680, 272, "D1 1N5819", 10.5, anchor="middle", weight="bold")
    d.wire("+5V_CYD", [(691, 290), (740, 290), (740, 410), (790, 410)])
    d.text(746, 340, "+5 V", 11, weight="bold", fill="#e03131")
    d.text(746, 354, "(4.7 V", 9.5, fill="#e03131")
    d.text(746, 366, "after D1)", 9.5, fill="#e03131")
    d.wire("GND", [(620, 325), (646, 325), (646, 334)])
    ground(d, 646, 334)

    cx0, cx1, cy0, cy1 = 790, 1080, 330, 800
    box(d, cx0, cy0, cx1, cy1, "A1", "ESP32-2432S028R (CYD)", "resistive board, backlight on IO27")
    d.text(cx0 + 10, 392, "P1 power / serial", 10.5, weight="bold", fill="#5a6675")
    pin(d, cx0, 410, "L", "P1-1 VIN", 0)
    pin(d, cx0, 436, "L", "P1-4 GND", 0)
    d.wire("GND", [(cx0, 436), (764, 436), (764, 446)])
    ground(d, 764, 446)
    pin(d, cx0, 470, "L", "P1-2 TX", 18, nc=True)
    pin(d, cx0, 492, "L", "P1-3 RX", 18, nc=True)
    d.text(cx0 + 10, 520, "TX/RX: serial console, keep free", 9.5, fill="#868e96", italic=True)
    d.text(cx1 - 8, 384, "P3 extended IO", 10.5, anchor="end", weight="bold", fill="#5a6675")
    pin(d, cx1, 402, "R", "P3-1 IO21", 0)
    warn(d, cx1 - 96, 398)
    pin(d, cx1, 426, "R", "P3-2 IO22", 0)
    pin(d, cx1, 450, "R", "P3-3 IO35", 18, nc=True)
    pin(d, cx1, 474, "R", "P3-4 GND", 0)
    d.text(cx1 - 8, 494, "IO35: reserved (expander INTA), not wired", 9.5, anchor="end", fill="#868e96", italic=True)
    d.text(cx1 - 8, 542, "CN1", 10.5, anchor="end", weight="bold", fill="#5a6675")
    pin(d, cx1, 560, "R", "CN1-1 3V3", 0)
    pin(d, cx1, 584, "R", "CN1-2 IO27", 18, nc=True)
    pin(d, cx1, 608, "R", "CN1-3", 18, nc=True)
    pin(d, cx1, 632, "R", "CN1-4 GND", 18, nc=True)
    d.text(cx1 - 8, 656, "IO27 = backlight on this board: leave free", 9.5, anchor="end", fill="#868e96", italic=True)
    d.text(cx0 + 10, 590, "The computer: motion planning,", 11, weight="bold", fill="#2b8a3e")
    d.text(cx0 + 10, 605, "step timing, I2C writes.", 11, weight="bold", fill="#2b8a3e")
    d.text(cx0 + 10, 621, "Connectors only; no driver input.", 10.5, fill="#2b8a3e")
    d.text(cx0 + 10, 690, "On-board only, untouched by V3:", 10, weight="bold", fill="#5a6675")
    for i, s in enumerate(["RGB LED IO4 IO16 IO17 · speaker IO26", "display IO2 12 13 14 15, backlight IO27", "touch IO25 32 33 36 39",
                           "microSD IO5 18 19 23", "light sensor IO34, BOOT IO0, flash IO6-11"]):
        d.text(cx0 + 10, 706 + 15 * i, s, 9.5, fill="#5a6675", family="mono")
    d.wire("GND", [(cx1, 474), (1098, 474), (1098, 482)])
    ground(d, 1098, 482)
    d.wire("+3V3", [(cx1, 560), (1110, 560), (1110, 546)])
    port(d, 1110, 546, "+3V3 → TB3")

    mx0, mx1, my0, my1 = 1200, 1300, 190, 520
    # The title and the bus line are set by hand: at the box() sizes "MCP23017" and "I2C 0x20, 400 kHz" ran past the
    # box's right edge (REQ-CHAT-20261129-003). The box cannot widen: pins and wires sit close on both sides.
    box(d, mx0, my0, mx1, my1, "A4", "")
    d.text(mx0 + 30, my0 + 18, "MCP23017", 11, weight="bold")
    d.text(mx0 + 8, my0 + 33, f"I2C 0x{i2c_address():02X}", 10.5, fill="#5a6675")
    d.text(mx0 + 8, my0 + 46, "400 kHz", 10.5, fill="#5a6675")
    lp = {"VCC": 258, "GND": 280, "RESET": 310, "A0": 346, "A1": 362, "A2": 378, "SDA": 402, "SCL": 426, "INTA": 450, "INTB": 470}
    for name, y in lp.items():
        pin(d, mx0, y, "L", name, 0 if name not in ("INTA", "INTB") else 14, nc=name in ("INTA", "INTB"))
    d.wire("I2C_SDA", [(cx1, 402), (mx0, 402)])
    d.wire("I2C_SCL", [(cx1, 426), (mx0, 426)])
    d.text(1172, 398, "SDA", 10, weight="bold", fill="#1c64d6")
    d.text(1172, 422, "SCL", 10, weight="bold", fill="#1c64d6")
    resistor_v(d, 1118, 402, 350, "R1", "2.2k", "I2C_SDA", "+3V3")
    d.dot(1118, 402, "I2C_SDA")
    port(d, 1118, 350, "+3V3")
    # R2 sits wholly above the SDA line: its lead crosses SDA as a plain wire (drawn with a hop), and its value
    # label no longer lies on the SDA wire (REQ-CHAT-20261129-003)
    d.wire("I2C_SCL", [(1160, 426), (1160, 394)])
    resistor_v(d, 1160, 394, 350, "R2", "2.2k", "I2C_SCL", "+3V3")
    d.dot(1160, 426, "I2C_SCL")
    port(d, 1160, 350, "+3V3")
    d.wire("+3V3", [(mx0, 258), (1178, 258), (1178, 240)])
    port(d, 1178, 240, "+3V3")
    d.wire("+3V3", [(1192, 258), (1192, 265)])
    d.wire("GND", [(1192, 272), (1192, 280)])
    d.add('<line x1="1185" y1="265" x2="1199" y2="265" stroke="#33415c" stroke-width="2"/>'
          '<line x1="1185" y1="272" x2="1199" y2="272" stroke="#33415c" stroke-width="2"/>', 3)
    d.dot(1192, 258, "+3V3")
    d.dot(1192, 280, "GND")
    d.text(1197, 251, "C3", 9, anchor="end", fill="#33415c", weight="bold")
    d.wire("GND", [(mx0, 280), (1186, 280), (1186, 378), (mx0, 378)])
    d.wire("GND", [(mx0, 346), (1186, 346)])
    d.wire("GND", [(mx0, 362), (1186, 362)])
    d.dot(1186, 346, "GND")
    d.dot(1186, 362, "GND")
    d.wire("GND", [(1186, 280), (1170, 280)])
    d.dot(1186, 280, "GND")
    ground(d, 1170, 280)
    d.wire("EXP_RESET", [(mx0, 310), (1142, 310), (1142, 296)])
    resistor_v(d, 1142, 296, 236, "R4", "10k", "EXP_RESET", "+3V3")
    port(d, 1142, 236, "+3V3")
    rp = {}
    for i in range(8):
        rp[f"GPA{i}"] = 236 + 14 * i
        rp[f"GPB{i}"] = 358 + 14 * i
    io = {e["pin"]: e for e in EXPANDER_IO}
    for name, y in rp.items():
        nc = not io[name]["implemented"]
        pin(d, mx1, y, "R", name, 12 if nc else 0, nc=nc)
    for i, s in enumerate(["Expander A4: the I/O and motion-signal interface", "GPA0 STEP_X, GPA1 STEP_Y, GPA2 DIR_X, GPA3 DIR_Y: one OLATA write moves both STEPs",
                           "GPA4/5 ENABLE_X/Y · GPA6, GPA7, GPB0-GPB3 spare outputs, held low", "GPB4 X_LIMIT, GPB5 Y_LIMIT, GPB6 AUX_INPUT, GPB7 AUX_OUTPUT: reserved, not fitted",
                           "IOCON = SEQOP (byte mode, A/B toggle): a pulse is one write [GPIOA, rise, B, fall]", "A0-A2 to GND: 0x20 · C3 100 nF at the module · R4 10k RESET pull-up",
                           "R1, R2 2.2k for 400 kHz: total with the module's pull-ups >= 1.1k"]):
        d.text(770, 846 + 15 * i, s, 10, fill="#a37a00" if i == 6 else "#5a6675", weight="bold" if i == 0 else "normal", italic=i == 6)
    d.text(770, 960, "Safe without software: R3/R5 hold ENABLE high (drivers off), R6-R9 hold STEP/DIR low", 10.5, weight="bold", fill="#2b8a3e")
    d.text(770, 975, "whenever the expander's pins are inputs (power-up, its reset, a loose cable). S1 removes motor power.", 10.5, fill="#2b8a3e")

    d.wire("+12V", [(trunk_x, rail_y), (trunk_x, 750)])
    d.dot(trunk_x, rail_y, "+12V")

    def driver(ref, x0, y0, title, cap_ref, motor_ref):
        x1, y1 = x0 + 170, y0 + 280
        box(d, x0, y0, x1, y1, ref, "A4988", title)
        left = ["ENABLE", "MS1", "MS2", "MS3", "RESET", "SLEEP", "STEP", "DIR"]
        right = ["VMOT", "GND", "2B", "2A", "1A", "1B", "VDD", "GND"]
        ly = {n: y0 + 60 + 28 * i for i, n in enumerate(left)}
        ry = [y0 + 60 + 28 * i for i in range(8)]
        for n, y in ly.items():
            pin(d, x0, y, "L", n, 0)
        for i, n in enumerate(right):
            pin(d, x1, ry[i], "R", n, 0)
        tx = x0 - 14
        d.wire("+3V3", [(x0, ly["RESET"]), (tx, ly["RESET"]), (tx, ly["SLEEP"]), (x0, ly["SLEEP"])])
        mid = (ly["RESET"] + ly["SLEEP"]) / 2
        d.dot(tx, mid, "+3V3")
        port_left(d, tx, mid, "+3V3")
        # step size wired at the driver (REQ-CHAT-20261129-005): MS1 high, MS2 and MS3 low = half step
        d.wire("+3V3", [(x0, ly["MS1"]), (x0 - 4, ly["MS1"])])
        port_left(d, x0 - 4, ly["MS1"], "+3V3")
        for p in ("MS2", "MS3"):
            d.wire("GND", [(x0, ly[p]), (x0 - 10, ly[p])])
            ground(d, x0 - 10, ly[p])
        d.text(x0 + 8, ly["MS3"] + 15, "half step (wired)", 9, fill="#2b8a3e", italic=True)
        d.wire("+12V", [(trunk_x, ry[0]), (x1, ry[0])])
        if ref == "A2":
            d.dot(trunk_x, ry[0], "+12V")
        cx = x1 + 26
        d.dot(cx, ry[0], "+12V")
        d.wire("+12V", [(cx, ry[0]), (cx, ry[0] + 8)])
        d.add(f'<line x1="{cx - 9}" y1="{ry[0] + 8}" x2="{cx + 9}" y2="{ry[0] + 8}" stroke="#33415c" stroke-width="2"/>'
              f'<path d="M {cx - 9} {ry[1] - 5} Q {cx} {ry[1] - 10} {cx + 9} {ry[1] - 5}" fill="none" stroke="#33415c" stroke-width="2"/>', 3)
        d.text(cx + 12, ry[0] + 15, cap_ref, 10, weight="bold", fill="#33415c")
        d.wire("GND", [(x1, ry[1]), (cx + 16, ry[1]), (cx + 16, ry[1] + 3)])
        d.wire("GND", [(cx, ry[1]), (cx, ry[1] - 7)])
        d.dot(cx, ry[1], "GND")
        ground(d, cx + 16, ry[1] + 3)
        d.wire("+3V3", [(x1, ry[6]), (x1 + 16, ry[6])])
        d.add(f'<line x1="{x1 + 16}" y1="{ry[6] - 8}" x2="{x1 + 16}" y2="{ry[6] + 8}" stroke="#ff7b7b" stroke-width="3"/>', 3)
        d.text(x1 + 20, ry[6] + 4, "+3V3", 10.5, weight="bold", fill="#c92a2a")
        d.wire("GND", [(x1, ry[7]), (x1 + 14, ry[7]), (x1 + 14, ry[7] + 2)])
        ground(d, x1 + 14, ry[7] + 2)
        mxl = x1 + 110
        m0, m1 = ry[2] - 40, ry[5] + 40
        d.add(f'<rect x="{mxl}" y="{m0}" width="130" height="{m1 - m0}" rx="10" fill="#fdf7f0" stroke="#33415c" stroke-width="1.6"/>', 1)
        d.text(mxl + 8, m0 + 18, motor_ref, 13, weight="bold")
        d.text(mxl + 38, m0 + 18, "stepper", 12, weight="bold")
        d.text(mxl + 8, m1 - 10, "bipolar, 4 wires", 9.5, fill="#5a6675")
        warn(d, mxl + 116, m0 + 14)
        for (ya, yb, net_a, net_b, label) in ((ry[2], ry[3], f"{motor_ref}_COIL_B'", f"{motor_ref}_COIL_B", "coil B"),
                                              (ry[4], ry[5], f"{motor_ref}_COIL_A", f"{motor_ref}_COIL_A'", "coil A")):
            ex = mxl + 22
            d.wire(net_a, [(x1, ya), (ex, ya)])
            d.wire(net_b, [(x1, yb), (ex, yb)])
            r = (yb - ya) / 8
            d.add(f'<path d="M {ex} {ya} ' + " ".join(f"a {r} {r} 0 0 1 0 {2 * r}" for _ in range(4)) + '" fill="none" stroke="#33415c" stroke-width="2"/>', 3)
            d.text(ex + 18, (ya + yb) / 2 + 4, label, 10.5, fill="#33415c")
        return ly

    ly_x = driver("A2", 1500, 260, "#1 · motor 1 · X (left knob)", "C1", "M1")
    ly_y = driver("A3", 1500, 690, "#2 · motor 2 · Y (right knob)", "C2", "M2")

    # Expander outputs to the drivers: one vertical channel per net; Y nets
    # in the left channels, X nets in the right ones, nested to keep
    # crossings few (each crossing is drawn as a hop).
    y_nets = [("ENABLE_Y", "ENABLE"), ("STEP_Y", "STEP"), ("DIR_Y", "DIR")]
    x_nets = [("ENABLE_X", "ENABLE"), ("STEP_X", "STEP"), ("DIR_X", "DIR")]
    src = {e["signal"]: rp[e["pin"]] for e in EXPANDER_IO if e["implemented"]}
    for k, (net, pinname) in enumerate(y_nets):
        x = 1386 - 12 * k
        d.wire(net, [(mx1, src[net]), (x, src[net]), (x, ly_y[pinname]), (1500, ly_y[pinname])])
    for k, (net, pinname) in enumerate(x_nets):
        x = 1458 - 12 * k
        d.wire(net, [(mx1, src[net]), (x, src[net]), (x, ly_x[pinname]), (1500, ly_x[pinname])])
    # ENABLE pull-ups and STEP/DIR pull-downs at the drivers
    resistor_v(d, 1474, ly_x["ENABLE"], ly_x["ENABLE"] - 62, "R3", "4.7k", "ENABLE_X", "+3V3")
    d.dot(1474, ly_x["ENABLE"], "ENABLE_X")
    port(d, 1474, ly_x["ENABLE"] - 62, "+3V3")
    resistor_v(d, 1474, ly_y["ENABLE"], ly_y["ENABLE"] - 54, "R5", "4.7k", "ENABLE_Y", "+3V3")
    d.dot(1474, ly_y["ENABLE"], "ENABLE_Y")
    port(d, 1474, ly_y["ENABLE"] - 54, "+3V3")
    for ly, (step_net, dir_net), (rs, rd) in ((ly_x, ("STEP_X", "DIR_X"), ("R6", "R7")), (ly_y, ("STEP_Y", "DIR_Y"), ("R8", "R9"))):
        for x, net, pinname, ref, side in ((1466, step_net, "STEP", rs, -1), (1488, dir_net, "DIR", rd, 1)):
            top = ly[pinname]
            d.wire(net, [(x, top), (x, ly["DIR"] + 14)])
            resistor_v(d, x, ly["DIR"] + 74, ly["DIR"] + 14, "", "", "GND", net)
            d.text(x + 9 * side, ly["DIR"] + 46, ref, 10, anchor="start" if side > 0 else "end", weight="bold", fill="#33415c")
            d.text(x + 9 * side, ly["DIR"] + 58, "10k", 9, anchor="start" if side > 0 else "end", fill="#33415c")
            d.dot(x, top, net)
            ground(d, x, ly["DIR"] + 74)
    for (y, s, c) in ((ly_x["STEP"] - 4, "STEP_X", "#2b8a3e"), (ly_x["DIR"] - 4, "DIR_X", "#7048e8"), (ly_y["STEP"] - 4, "STEP_Y", "#2b8a3e"), (ly_y["DIR"] - 4, "DIR_Y", "#7048e8")):
        d.text(1404, y, s, 10, weight="bold", fill=c)
    return d


def legend_and_insets(d):
    x0, y0 = 30, 1110
    d.add(f'<rect x="{x0}" y="{y0}" width="560" height="270" rx="6" fill="#ffffff" stroke="#ced4da"/>', 1)
    d.text(x0 + 12, y0 + 22, "Legend", 13, weight="bold")
    rows = [("12V", "+12 V rail, 20-22 AWG"), ("5V", "+5 V to the CYD, 22 AWG"), ("3V3", "+3.3 V logic (all '+3V3' ports are one net)"),
            ("GND", "ground (all ground symbols are one net)"), ("I2C", "I2C at 400 kHz, keep under 30 cm"), ("EN", "ENABLE, active low, pulled up"),
            ("STEP", "STEP, from the MCP23017, pulled down"), ("DIR", "DIR, from the MCP23017, pulled down"),
            ("RST", "expander RESET, pulled up"), ("COILA", "motor coil A pair"), ("COILB", "motor coil B pair")]
    for i, (cls, text) in enumerate(rows):
        col, row = divmod(i, 6)
        x, y = x0 + 14 + col * 290, y0 + 44 + row * 22
        color, width, _ = CLASSES[cls]
        d.add(f'<line x1="{x}" y1="{y}" x2="{x + 34}" y2="{y}" stroke="{color}" stroke-width="{width}"/>', 3)
        d.text(x + 42, y + 4, text, 10.5)
    y = y0 + 186
    d.add(f'<circle cx="{x0 + 20}" cy="{y}" r="4.5" fill="#33415c"/>', 3)
    d.text(x0 + 30, y + 4, "junction", 10.5)
    d.add(f'<path d="M {x0 + 96} {y} L {x0 + 108} {y} A 5 5 0 0 1 {x0 + 118} {y} L {x0 + 130} {y}" fill="none" stroke="#33415c" stroke-width="2"/>'
          f'<line x1="{x0 + 113}" y1="{y - 10}" x2="{x0 + 113}" y2="{y + 10}" stroke="#33415c" stroke-width="2"/>', 3)
    d.text(x0 + 136, y + 4, "crossing, not connected", 10.5)
    ground(d, x0 + 312, y - 8)
    d.text(x0 + 326, y + 4, "ground", 10.5)
    warn(d, x0 + 400, y)
    d.text(x0 + 414, y + 4, "verify before power", 10.5)
    d.add(f'<path d="M {x0 + 16} {y + 22} l 8 8 M {x0 + 16} {y + 30} l 8 -8" stroke="#868e96" stroke-width="1.6"/>', 3)
    d.text(x0 + 30, y + 30, "pin left free (reason in connections.md)", 10.5)
    d.text(x0 + 300, y + 30, "C1, C2: 100 µF 35 V, at the module", 10.5)
    d.text(x0 + 14, y + 56, "R6-R9 10k pull-downs and R3/R5 pull-ups sit at the drivers / expander", 10.5)

    x0, y0 = 610, 1110
    d.add(f'<rect x="{x0}" y="{y0}" width="760" height="270" rx="6" fill="#ffffff" stroke="#ced4da"/>', 1)
    d.text(x0 + 12, y0 + 22, "Where the ground and 3.3 V wires land (same as the wire list)", 13, weight="bold")
    sx, sy = x0 + 215, y0 + 112
    d.add(f'<rect x="{sx - 38}" y="{sy - 22}" width="76" height="44" rx="5" fill="#f1f3f5" stroke="#111" stroke-width="1.6"/>', 2)
    d.text(sx, sy - 4, "TB2", 12, anchor="middle", weight="bold")
    d.text(sx, sy + 12, "GND star", 10, anchor="middle")
    left = ["J1 − (supply return)", "A5 IN−", "A5 OUT−", "A1 P1-4 GND (CYD)"]
    right = ["A2 GND (motor)", "A2 GND (logic)", "A3 GND (motor)", "A3 GND (logic)"]
    for i, label in enumerate(left):
        ey = sy - 54 + 36 * i
        d.add(f'<line x1="{sx - 38}" y1="{sy - 12 + 8 * i}" x2="{sx - 84}" y2="{ey}" stroke="#111" stroke-width="2.2"/>', 2)
        d.text(sx - 88, ey + 4, label, 10, anchor="end")
    for i, label in enumerate(right):
        ey = sy - 54 + 36 * i
        d.add(f'<line x1="{sx + 38}" y1="{sy - 12 + 8 * i}" x2="{sx + 84}" y2="{ey}" stroke="#111" stroke-width="{2.2 if i % 2 == 0 else 1.4}"/>', 2)
        d.text(sx + 88, ey + 4, label, 10)
    notes = ["The I2C cable carries its own ground: A4 GND to the CYD's P3-4. A0-A2 jumpered to A4 GND.",
             "R6-R9 land on their driver's GND (logic) pin. C1/C2 sit on their driver's VMOT and GND (motor), not here.",
             "Each driver's signal cable from A4: STEP, DIR, ENABLE (3 wires). MS1 jumpered to VDD, MS2/MS3 to GND (logic): half step."]
    for i, s in enumerate(notes):
        d.text(x0 + 12, y0 + 214 + 15 * i, s, 9.5, fill="#5a6675")
    tx, ty = x0 + 520, y0 + 104
    d.add(f'<rect x="{tx - 34}" y="{ty - 22}" width="68" height="44" rx="5" fill="#fff5f5" stroke="#ff7b7b" stroke-width="1.6"/>', 2)
    d.text(tx, ty - 4, "TB3", 12, anchor="middle", weight="bold")
    d.text(tx, ty + 12, "+3.3 V", 10, anchor="middle")
    d.add(f'<line x1="{tx - 34}" y1="{ty}" x2="{tx - 64}" y2="{ty}" stroke="#ff7b7b" stroke-width="2.4"/>', 2)
    d.text(tx - 68, ty + 4, "A1 CN1-1", 10, anchor="end")
    outs = ["A4 VCC (R1-R5, C3 on the module)", "A2 VDD", "A3 VDD", "A2 SLEEP (RESET jumpered)", "A3 SLEEP (RESET jumpered)"]
    for i, o in enumerate(outs):
        oy = ty - 52 + 26 * i
        d.add(f'<line x1="{tx + 34}" y1="{ty}" x2="{tx + 58}" y2="{oy}" stroke="#ff7b7b" stroke-width="2"/>', 2)
        d.text(tx + 62, oy + 4, o, 10)

    x0, y0 = 1390, 1110
    d.add(f'<rect x="{x0}" y="{y0}" width="540" height="270" rx="6" fill="#ffffff" stroke="#ced4da"/>', 1)
    d.text(x0 + 12, y0 + 22, "Sketch-O-Tron V3 · wiring", 13, weight="bold")
    lines = [REVISION,
             "! = check on your part before power:",
             "  J1 polarity · S1 DC rating · motor ratings (current limit)",
             "  IO21 free on your board (P3-1 to GND/3.3 V, i2cscan)",
             "  module pull-ups (total >= 1.1k) and C3 · ENABLE >= 2.5 V unpowered",
             "CYD: connectors only (P1, P3, CN1); LED and speaker untouched.",
             "All STEP/DIR from the MCP23017 (firmware: core/hal/mcp23017.h).",
             "Logic 3.3 V: A4988 VDD and MCP23017 on the CYD's +3V3.",
             "Never plug or unplug a motor while its driver is powered.",
             "V1, V2 for comparison: hardware/electrical/, .../v2/ (unchanged)."]
    for i, s in enumerate(lines):
        d.text(x0 + 12, y0 + 46 + 22 * i, s, 10.5, fill="#a37a00" if i == 1 else "#1b2430")


def schematic_svg():
    d = build_schematic()
    legend_and_insets(d)
    return d.svg()


# ---------------------------------------------------------------------------
# Layout (plan view; positions are suggestions, as in V1/V2)
# ---------------------------------------------------------------------------
def layout_svg():
    s, ox, oy = 4.4, 560, 92

    def X(x): return ox + x * s

    def Y(y): return oy - y * s
    out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1120 640" width="1120" height="640">',
           '<rect width="1120" height="640" fill="#ffffff"/>',
           '<text x="20" y="30" font-family="DejaVu Sans, Arial" font-size="18" font-weight="bold" fill="#1b2430">V3: suggested layout in the body (plan view, from above, CYD removed)</text>',
           '<text x="20" y="50" font-family="DejaVu Sans, Arial" font-size="11" fill="#5a6675">Centre section 142 x 56 mm inside, 34 mm high under the CYD. A4 sits under the CYD\'s P3 and CN1 connectors; one signal cable runs from A4 to each driver. "check" = not measured.</text>']

    def rect(x0, y0, x1, y1, fill, stroke, label="", sub="", dash=False):
        dd = ' stroke-dasharray="6 4"' if dash else ""
        out.append(f'<rect x="{X(x0)}" y="{Y(y1)}" width="{(x1 - x0) * s}" height="{(y1 - y0) * s}" rx="4" fill="{fill}" stroke="{stroke}" stroke-width="1.6"{dd}/>')
        if label:
            out.append(f'<text x="{X((x0 + x1) / 2)}" y="{Y((y0 + y1) / 2) - (2 if sub else -4)}" font-family="DejaVu Sans, Arial" font-size="11" font-weight="bold" text-anchor="middle" fill="#1b2430">{html.escape(label)}</text>')
        if sub:
            out.append(f'<text x="{X((x0 + x1) / 2)}" y="{Y((y0 + y1) / 2) + 12}" font-family="DejaVu Sans, Arial" font-size="9.5" text-anchor="middle" fill="#5a6675">{html.escape(sub)}</text>')

    def route(pts, color, w=3, dash=False):
        dd = ' stroke-dasharray="7 5"' if dash else ""
        pp = " ".join(f"{X(x)},{Y(y)}" for x, y in pts)
        out.append(f'<polyline points="{pp}" fill="none" stroke="{color}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round" opacity="0.9"{dd}/>')
    rect(-73.6, -61.4, 73.6, -1.0, "#f8f9fa", "#495057")
    rect(-71.2, -59.0, 71.2, -3.0, "#ffffff", "#adb5bd")
    rect(-118, -61.4, -73.6, -1.0, "#f1f3f5", "#495057", "left motor pocket", "M1 below the left knob")
    rect(73.6, -61.4, 118, -1.0, "#f1f3f5", "#495057", "right motor pocket", "M2 below the right knob")
    for sx in (-1, 1):
        x0 = 71.2 if sx > 0 else -73.6
        rect(x0, -58, x0 + 2.4, -48, "#ffe3e3", "#c92a2a")
    out.append(f'<text x="{X(0)}" y="{Y(-61.4) + 18}" font-family="DejaVu Sans, Arial" font-size="11" text-anchor="middle" fill="#495057">front wall (toward the user)</text>')
    out.append(f'<text x="{X(0)}" y="{Y(-1.0) - 6}" font-family="DejaVu Sans, Arial" font-size="11" text-anchor="middle" fill="#495057">rear wall (toward the toy: the Etch A Sketch is behind it)</text>')
    rect(-37, -59, -23, -34, "#e9ecef", "#495057", "S1", "switch")
    rect(23, -59, 37, -34, "#e9ecef", "#495057", "J1", "jack")
    rect(12, -34, 20, -29.5, "#fff5f5", "#b00020", "F1")
    rect(-4, -50, 14, -38, "#fff5f5", "#b00020", "TB1/TB2", "12 V · GND")
    rect(-67, -46, -51.8, -25.7, "#ebfbee", "#2b8a3e", "A2", "A4988 #1")
    rect(51.8, -46, 67, -25.7, "#ebfbee", "#2b8a3e", "A3", "A4988 #2")
    rect(6, -25, 49, -4, "#fff5f5", "#e03131", "A5 LM2596", "43 x 21 (check)")
    rect(41, -33, 50, -28.5, "#fff5f5", "#e03131", "D1")
    rect(-22, -50, -5, -35, "#e7f5ff", "#1c64d6", "A4", "size: check")
    rect(-36, -33, -26, -27.5, "#fff5f5", "#ff7b7b", "TB3")
    route([(30, -34), (30, -31.7), (20, -31.7)], "#b00020")
    route([(12, -31.7), (-30, -31.7), (-30, -34)], "#b00020")
    route([(-26, -34), (-26, -36), (0, -36), (0, -38)], "#b00020")
    route([(2, -38), (2, -27.5), (-51.8, -27.5)], "#b00020")
    route([(8, -38), (8, -27.5), (51.8, -27.5)], "#b00020")
    route([(10, -27.5), (10, -25)], "#b00020")
    route([(-67, -40), (-72.4, -40), (-72.4, -53)], "#c2255c")
    route([(67, -40), (72.4, -40), (72.4, -53)], "#c2255c")
    route([(45.5, -25), (45.5, -28.5)], "#e03131", 2.5)
    route([(41, -31.5), (39, -31.5), (39, -32)], "#e03131", 2.5)
    route([(-22, -54.5), (-22, -50)], "#1c64d6", 2.5)
    route([(-11, -54.5), (-11, -52), (-31, -52), (-31, -33)], "#ff7b7b", 2)
    route([(-31, -27.5), (-31, -26), (-18, -26), (-18, -35)], "#ff7b7b", 2)
    route([(-22, -42), (-44, -42), (-44, -24), (-58, -24), (-58, -25.7)], "#2b8a3e", 2.5)     # A4 -> A2: STEP, DIR, ENABLE
    route([(-5, -42), (-1, -42), (-1, -22), (60, -22), (60, -25.7)], "#2b8a3e", 2.5)       # A4 -> A3, along the rear under A5
    rect(-43, -59.6, 43, -9.6, "none", "#1c64d6", dash=True)
    rect(-26, -58.5, -18, -54.5, "#dbe4ff", "#1c64d6")
    rect(-15, -58.5, -7, -54.5, "#dbe4ff", "#1c64d6")
    rect(37, -40, 41, -32, "#dbe4ff", "#1c64d6")
    for (x, y, lab, anchor) in ((-22, -60.6, "P3", "middle"), (-11, -60.6, "CN1", "middle"), (42, -36, "P1", "start")):
        out.append(f'<text x="{X(x)}" y="{Y(y) + 4}" font-family="DejaVu Sans, Arial" font-size="9.5" font-weight="bold" text-anchor="{anchor}" fill="#1c64d6">{lab}</text>')
    lx, ly = 60, 420
    leg = [("#b00020", "12 V: low, on the base plate"), ("#e03131", "5 V: LM2596 to D1 and the CYD's P1"),
           ("#c2255c", "motor leads, through the cable ports (red)"), ("#1c64d6", "I2C cable P3 to A4: SDA, SCL, GND (keep short)"),
           ("#2b8a3e", "A4 to each driver: STEP, DIR, ENABLE (MS1-3 jumpered on the driver)"), ("#ff7b7b", "+3.3 V: CN1 to TB3, TB3 to A4 and the drivers' VDD"),
           ("#1c64d6", "the CYD above (dashed), USB end right"), ("#2b8a3e", "R6-R9 pull-downs on the driver board")]
    out.append(f'<rect x="{lx - 14}" y="{ly - 22}" width="1010" height="118" rx="6" fill="#fff" stroke="#ced4da"/>')
    for i, (c, t) in enumerate(leg):
        col, row = divmod(i, 4)
        x, y = lx + col * 500, ly + 22 * row
        out.append(f'<line x1="{x}" y1="{y}" x2="{x + 30}" y2="{y}" stroke="{c}" stroke-width="3"/>')
        out.append(f'<text x="{x + 38}" y="{y + 4}" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#1b2430">{html.escape(t)}</text>')
    out.append('<text x="20" y="560" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#5a6675">Power wires run low on the base plate, logic wires high just under the board: where they overlap in this plan they are 20-30 mm apart in height; cross at right angles.</text>')
    out.append('<text x="20" y="578" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#5a6675">Nothing runs to the RGB LED or the speaker: the CYD has three cables (P1 power, P3 I2C, CN1 3.3 V), all on its connectors.</text>')
    out.append('<text x="20" y="596" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#a37a00">Positions are a suggestion: check the size of A4\'s module against the CAD before building. No printed part changes with V3.</text>')
    out.append("</svg>")
    return "\n".join(out) + "\n"


# ---------------------------------------------------------------------------
# Tables
# ---------------------------------------------------------------------------
HUBNAME = {"TB1": "TB1 (+12 V)", "TB2": "TB2 (ground star)", "TB3": "TB3 (+3.3 V)"}


def peers(p, wires):
    n = net_of(p)
    if not n:
        return "—", "free: " + UNCONNECTED.get(p, "")
    ends = []
    for a, b, _, kind in wires:
        other = b if a == p else a if b == p else None
        if other:
            ends.append(HUBNAME.get(other, other.replace(".", " ")) + {"lead": " (its lead)", "jumper": " (jumper)"}.get(kind, ""))
    for a, b, _ in INTERNAL:
        if p in (a, b):
            ends.append(f"{(b if p == a else a).replace('.', ' ')} (on the board)")
    return n["name"], ", ".join(ends)


def connections_md():
    errors, _ = check(verbose=False)
    wires = wire_list()
    fw, fw_addr, _, _ = firmware_pins()
    bus = firmware_bus()
    L = ["# Sketch-O-Tron V3 — connection tables", "",
         "Generated by `python3 hardware/electrical/v3/wiring.py build` from the same data as `wiring_diagram.svg`; do not edit. "
         "The architecture, firmware, timing, procedures and safety notes are in `README.md`; the audit and the V1/V2/V3 comparison in `pin_allocation.md`. "
         "Status **provisional** = check on your part first.", "",
         f"Check: {len(NETS)} nets, every pin of every component connected or listed as free, the firmware's pin and bus definitions compared; {len(errors)} errors.", ""]
    L += ["## A. CYD (A1) connections", "", f"{cyd_wire_count()} wires, all on the board's connectors; 2 signal lines (I2C). No CYD pin reaches a driver input.", ""]
    purpose = {"P1-1 VIN": "5 V supply in (through D1)", "P1-4 GND": "supply return to the ground star", "P3-1 IO21": "I2C data (SDA), 400 kHz",
               "P3-2 IO22": "I2C clock (SCL)", "P3-4 GND": "ground of the I2C cable", "CN1-1 3V3": "3.3 V out: the logic rail of the expander and the drivers"}
    onboard = {"P3-1 IO21": "none expected: the backlight is on IO27 on this board; the V3 firmware no longer drives IO21 (check it is free)",
               "P1-1 VIN": "no: the board's own 5 V input", "CN1-1 3V3": "no: about 20 mA more from the board's 3.3 V regulator"}
    rows = []
    for p in COMPONENTS["A1"]["pins"]:
        net, to = peers(f"A1.{p}", wires)
        if net == "—":
            continue
        rows.append([p, to, net, purpose.get(p, ""), f"connector {p.split('-')[0]} (4-pin 1.25 mm cable)", onboard.get(p, "no")])
    L.append(md_table(["CYD pin", "Destination", "Signal", "Purpose", "Connection", "Uses an on-board function"], rows))
    L += ["", "GPIOs:", ""]
    L.append(md_table(["GPIO", "Where", "Signal", "Goes to", "Direction", "Firmware (board.h)", "Status"],
                      [[f"IO{g['gpio']}", g["where"], g["signal"], g["dest"], g["dir"], "SOT_MOTOR_SDA" if g["signal"] == "I2C_SDA" else "SOT_MOTOR_SCL",
                        g["status"] + (f": {g['prereq']}" if g["prereq"] else "")] for g in GPIO]))
    L += ["", "Left free on purpose:", ""] + [f"* {p.split('.', 1)[1]}: {r}" for p, r in UNCONNECTED.items() if p.startswith("A1.")]
    c = COMPONENTS["A4"]
    L += ["", "## B. A4: MCP23017 (I/O and motion-signal interface)", "", f"{c['part']}. {c['note']}", "",
          f"* **Address 0x{i2c_address():02X}** (A0 = A1 = A2 = GND); the firmware uses 0x{fw_addr:02X} (`core/hal/mcp23017.h` `mcp::kAddress`).",
          f"* **Bus**: IO{bus['sda']} SDA, IO{bus['scl']} SCL at {bus['hz'] // 1000} kHz (`board.h` `SOT_MOTOR_*`); 400 kHz is allowed at 3.3 V, the 1.7 MHz mode is not used.",
          "* **IOCON = 0x20 (SEQOP)**: byte mode; BANK stays 0 (register addresses of table 3-1), so the address pointer toggles between the A and B register of a pair (datasheet 3.2.1). A step pulse is one write [GPIOA, rise, OLATB value, fall]: OLATA, OLATB unchanged, OLATA (a GPIO write goes to the latch; after a chip reset to sequential mode the same latches, never IODIR). The high time is two bytes on the bus (45 us at 400 kHz, 180 us at 100 kHz; REQ-CHAT-20261202-004).",
          "* **OLATA/OLATB** are the authoritative outputs, written from shadow copies; no GPIO read-modify-write.",
          "* **Start-up**: probe, IOCON, the safe latches (both ENABLE high, STEP, DIR and the spare outputs low), a check of the A/B pointer on the chip (a read, then a step-shaped DIR-only write), then IODIR, then a read-back of every configured register. Only then can a driver be enabled.",
          "* **Ownership**: port A belongs to the motion executor (GPA6/GPA7 are spare and stay low); a non-motion caller can set only AUX_OUTPUT (GPB7).",
          f"* **Step size**: wired at each driver, MS1 to VDD and MS2/MS3 to GND (logic): half step (1/{FW_STEP_DIVISION[0]}, `kStepDivision`). GPA6, GPA7 and GPB0-GPB3, which drove MS1-MS3 before REQ-CHAT-20261129-005, are spare outputs held low.",
          "* **Decoupling** C3 100 nF at the module; **RESET** R4 10 kOhm; **INTA/INTB** not wired (inputs reserved, polled when fitted).",
          "* **GPA7 and GPB7 are outputs only** (datasheet revision D): SPARE_A7 and AUX_OUTPUT.", ""]
    L.append(md_table(["MCP pin", "Signal", "Direction", "Destination", "Active state", "Default state (pins are inputs after reset)", "Pull-up / pull-down", "Firmware function", "Firmware constant", "Fitted"],
                      [[e["pin"], e["signal"], e["dir"], e["dest"], e["active"], e["default"], e["pull"], e["fw"],
                        f"v3pins::{e['signal']} (GP{fw[e['signal']][0]}{fw[e['signal']][1]})" if e["signal"] in fw else "MISSING", "yes" if e["implemented"] else "reserved"] for e in EXPANDER_IO]))
    L += ["", "Every pin:", ""]
    L.append(md_table(["Pin", "Net", "Connects to"], [[p, *peers(f"A4.{p}", wires)] for p in c["pins"]]))
    for ref, axis in (("A2", "X"), ("A3", "Y")):
        c = COMPONENTS[ref]
        L += ["", f"## {'C' if ref == 'A2' else 'D'}. {ref}: {c['name']}", "", f"{c['part']}. {c['note']}", ""]
        src = {e["dest"].split()[1]: e for e in EXPANDER_IO if e["implemented"] and e["dest"].startswith(ref)}
        rows = []
        for i, p in enumerate(c["pins"]):
            net, to = peers(f"{ref}.{p}", wires)
            if p in src:
                e = src[p]
                row = [ref, p, f"A4 {e['pin']} (MCP23017)", e["signal"], "3.3 V logic", e["fw"] + "; " + e["pull"]]
            else:
                row = [ref, p] + {"MS1": ["jumper to VDD", net, "+3.3 V", "high: with MS2 and MS3 low, half step (A4988 table 1)"],
                                  "MS2": ["jumper to GND (logic)", net, "0 V", "low: half step"],
                                  "MS3": ["jumper to GND (logic)", net, "0 V", "low: half step"],
                                  "RESET": ["jumper to SLEEP", net, "+3.3 V", "high: normal operation (Pololu: RESET floats, link it to SLEEP)"],
                                  "SLEEP": ["TB3 (+3.3 V)", net, "+3.3 V", "high: awake"],
                                  "VMOT": ["TB1 (+12 V)", net, "12 V", f"motor supply; {'C1' if ref == 'A2' else 'C2'} 100 uF across VMOT and GND (motor) at the module"],
                                  "GND (motor)": ["TB2", net, "0 V", "motor supply return"],
                                  "VDD": ["TB3 (+3.3 V from the CYD)", net, "3.3 V", "logic supply: logic high >= 2.31 V"],
                                  "GND (logic)": ["TB2", net, "0 V", "logic return; R6-R9 pull-downs land here"]}.get(p, ["motor", net, "coil", "motor coil"])
            rows.append(row + [to or "—"])
        L.append(md_table(["Driver", "Pin", "Source", "Signal", "Level", "Purpose", "Connects to"], rows))
    L += ["", "## E. Power distribution", ""]
    L.append(md_table(["Source", "Destination", "Voltage", "Current (estimate)", "Wire gauge", "Protection"], [
        ["J1 centre pin (adapter)", "F1 → S1", "12 V", "up to about 1.5 A with both motors at 1 A/phase", "20 AWG (0.5 mm²)", "F1 T2A slow-blow; supply 12 V at least 2 A; S1 (the hardware stop) rated 2 A DC or more"],
        ["S1 → TB1", "A2 VMOT, A3 VMOT (C1, C2), A5 IN+", "12 V", "per driver about 0.3-0.7 A average; the LM2596 about 0.25 A", "20-22 AWG", "F1"],
        ["A5 OUT+ (set 5.0 V) → D1", "A1 P1-1 VIN", "about 4.7 V after D1", "CYD up to about 0.5 A (not measured)", "22 AWG", "D1 blocks back-feed from the CYD's USB"],
        ["A1 CN1-1 (the CYD's AMS1117)", "TB3 → A4 VCC (R1-R5, C3 on the module), A2/A3 VDD, A2/A3 SLEEP (RESET jumpered)", "3.3 V", "about 20 mA (A4988 IDD up to 8 mA each)", "24-26 AWG", "the CYD's regulator; nothing else feeds this rail"],
        ["J1 sleeve", "TB2 star: J1 −, A5 IN−/OUT−, A2/A3 GND (motor) and GND (logic), A1 P1-4; A4 GND through P3-4", "0 V", "returns of the above", "as the supply it returns", "—"],
        ["A2/A3 1A 1B 2A 2B", "M1, M2", "chopped 12 V", "up to the current limit per coil (VREF)", "22 AWG, twisted per coil pair", "current limit on each driver; never unplug while powered"],
    ]))
    L += ["", "Current figures are estimates: the motors' ratings are not known yet.", "",
          "## F. Wire list", "", "One row per wire to cut (and per part lead or jumper to place). Colours are a suggestion.", ""]
    colour = {"12VIN": "red", "12V": "red", "5V": "red/white", "3V3": "orange", "GND": "black", "I2C": "blue / blue-white",
              "STEP": "green", "DIR": "violet", "EN": "yellow", "COILA": "motor's own", "COILB": "motor's own", "RST": "orange"}
    heavy = {"12VIN": "20 AWG", "12V": "20-22 AWG", "5V": "22 AWG", "COILA": "22 AWG", "COILB": "22 AWG"}
    logic_gnd = {"A2.GND (logic)", "A3.GND (logic)", "A4.GND", "A4.A0", "A4.A1", "A4.A2"}
    rows = []
    for i, (a, b, name, kind) in enumerate(wires, 1):
        cls = net_of(a)["cls"]
        if kind == "lead":
            gauge, col = "the part's own lead", ""
        elif cls == "GND":
            gauge, col = ("24-26 AWG" if a in logic_gnd else "20-22 AWG"), "black"
        else:
            gauge, col = heavy.get(cls, "24-26 AWG"), colour.get(cls, "")
        rows.append([f"W{i:02d}", a.replace(".", " "), HUBNAME.get(b, b.replace(".", " ")), name, gauge, col, {"lead": "at the module", "jumper": "short jumper on the module"}.get(kind, "")])
    L.append(md_table(["Wire", "From", "To", "Net", "Gauge", "Colour", "Where"], rows))
    L += ["", "## G. Every component", ""]
    L.append(md_table(["Ref", "Part", "What", "Note", "Status"],
                      [[r, c["part"], c["name"], c["note"], "provisional" if c.get("provisional") else "confirmed"] for r, c in COMPONENTS.items()]))
    L.append("")
    return "\n".join(L)


def pin_allocation_md():
    v1 = load("sot_wiring_v1", ELEC / "wiring.py")
    v2 = load("sot_wiring_v2", ELEC / "v2/wiring.py")
    fw, _, _, _ = firmware_pins()
    L = ["# Sketch-O-Tron V3 — pin allocation and V1/V2/V3 comparison", "",
         "Generated by `python3 hardware/electrical/v3/wiring.py build` from the V3 data, the firmware's definitions (`core/hal/mcp23017.h`, "
         "`firmware/include/board.h`) and, for the comparison, V1 (`hardware/electrical/wiring.py`) and V2 (`hardware/electrical/v2/wiring.py`); do not edit. "
         "The audit of every CYD GPIO is V2's (`v2/pin_allocation.md` section 1): the board has not changed.", "",
         "## 1. CYD pins: V1, V2 and V3", ""]
    rows = []
    v1_unc = {p.split(".", 1)[1] for p in v1.UNCONNECTED if p.startswith("A1.")}
    for p in v1.COMPONENTS["A1"]["pins"]:
        n1 = v1.net_of(f"A1.{p}")
        n2 = v2.net_of(f"A1.{p}") if p in v2.COMPONENTS["A1"]["pins"] else None
        n3 = net_of(f"A1.{p}") if p in COMPONENTS["A1"]["pins"] else None
        a1 = n1["name"] if n1 else ("free" if p in v1_unc else "—")
        a2 = n2["name"] if n2 else ("free" if p in v2.COMPONENTS["A1"]["pins"] else "not used")
        a3 = n3["name"] if n3 else ("free" if p in COMPONENTS["A1"]["pins"] else "not used")
        why = {"IO4": "the RGB LED stays the LED: V3's STEP_X is MCP23017 GPA0", "IO16": "LED: DIR_X is GPA2", "IO17": "LED: STEP_Y is GPA1",
               "IO26": "speaker: DIR_Y is GPA3", "P3-3 IO35": "V1's expander interrupt dropped in V2 and V3 (inputs polled)",
               "P3-1 IO21": "I2C SDA in every revision (V3: the firmware frees it)", "P3-2 IO22": "I2C SCL in every revision"}.get(p, "unchanged")
        rows.append([p, "connector" if re.match(r"(P1|P3|CN1)-", p) else "soldered", a1, a2, a3, why])
    L.append(md_table(["CYD pin", "Connection", "V1", "V2", "V3", "Note"], rows))
    v1w = sum(1 for a, b, _, k in v1.wire_list() if a.startswith("A1.") or b.startswith("A1."))
    L += ["", f"**CYD external connections:** V1 {v1w} wires (7 signals, 4 soldered); V2 {v2.cyd_wire_count()} wires (2 signals); "
          f"V3 {cyd_wire_count()} wires (2 signals: the I2C bus), all on connectors.", "",
          "## 2. MCP23017 pins: V1, V2 and V3", ""]
    v1io = {e[0]: e[2] for e in v1.EXPANDER_IO}
    v2io = {e["pin"]: (e["signal"] if e["implemented"] else e["signal"].lower() + " (reserved)") for e in v2.EXPANDER_IO}
    L.append(md_table(["MCP pin", "V1", "V2", "V3", "V3 fitted"],
                      [[e["pin"], v1io.get(e["pin"], "—"), v2io.get(e["pin"], "—"), e["signal"], "yes" if e["implemented"] else "reserved"] for e in EXPANDER_IO]))
    L += ["", "## 3. Signals: V1, V2 and V3", ""]
    L.append(md_table(["Signal", "V1", "V2 (proposed, superseded)", "V3"], [
        ["STEP_X / STEP_Y", "CYD IO4 / IO17 (soldered to the RGB LED)", "motion controller A6 GP10 / GP12", "MCP23017 GPA0 / GPA1, one OLATA write for both"],
        ["DIR_X / DIR_Y", "CYD IO16 (LED) / IO26 (speaker)", "A6 GP11 / GP13", "MCP23017 GPA2 / GPA3, own write before the pulse"],
        ["ENABLE", "one line, GPA0, 10 k pull-up", "per driver GPA0 / GPA4, 4.7 k", "per driver GPA4 / GPA5, 4.7 k"],
        ["MS1-MS3", "shared GPA1-GPA3", "X GPA1-3, Y GPA5-7", "wired at each driver: MS1 to VDD, MS2/MS3 to GND: half step (REQ-CHAT-20261129-005)"],
        ["Inputs and spares", "GPB0-GPB3 reserved", "GPB0-GPB3 reserved", "GPB4-GPB6 reserved (limits, aux), GPB7 aux output; GPA6, GPA7, GPB0-GPB3 spare outputs"],
        ["Stray-step protection", "ENABLE pull-up", "ENABLE pull-ups", "ENABLE pull-ups and STEP/DIR pull-downs (R6-R9)"],
        ["I2C", "100 kHz class, 4.7 k", "100 kHz, 4.7 k", "400 kHz, 2.2 k"],
        ["Extra parts", "—", "A6 Raspberry Pi Pico, D2", "R6-R9 (4 x 10 k)"],
    ]))
    L += ["", "## 4. MCP23017 assignment and the firmware", ""]
    L.append(md_table(["Pin", "Signal", "Direction", "Default", "Firmware constant", "Agrees"],
                      [[e["pin"], e["signal"], e["dir"], e["default"], f"v3pins::{e['signal']}", "yes" if fw.get(e["signal"]) == (e["pin"][2], int(e["pin"][3])) else "NO"] for e in EXPANDER_IO]))
    L += ["", "The four motion signals share port A: one OLATA byte holds STEP_X, STEP_Y, DIR_X and DIR_Y, so simultaneous steps are one write.", ""]
    return "\n".join(L)


GENERATED = {"wiring_diagram.svg": schematic_svg, "layout.svg": layout_svg, "connections.md": connections_md, "pin_allocation.md": pin_allocation_md}


def generated_errors():
    errs = []
    for name, fn in GENERATED.items():
        f = HERE / name
        if not f.exists():
            errs.append(f"{name} is missing: run build")
        elif f.read_text() != fn():
            errs.append(f"{name} is out of date with wiring.py or the firmware: run build")
    for png in ("wiring_diagram.png", "layout.png"):
        if not (HERE / png).exists():
            errs.append(f"{png} is missing: run build (needs a headless browser)")
    return errs


def _net(name):
    return next(n for n in NETS if n["name"] == name)


MUTATIONS = [
    ("STEP_X from a CYD pin", lambda: (COMPONENTS["A1"]["pins"].append("IO4"), _net("STEP_X")["members"].append("A1.IO4"))),
    ("DIR_Y moved to port B", lambda: (_net("DIR_Y")["members"].remove("A4.GPA3"), _net("DIR_Y")["members"].append("A4.GPB4"), UNCONNECTED.pop("A4.GPB4"),
                                       UNCONNECTED.__setitem__("A4.GPA3", "x"), next(e for e in EXPANDER_IO if e["pin"] == "GPA3").__setitem__("implemented", False))),
    ("no pull-down on STEP_Y", lambda: (_net("STEP_Y")["members"].remove("R8.2"), _net("GND")["members"].append("R8.2"), OWN_WIRES.__setitem__("STEP_Y", [("A4.GPA1", "A3.STEP")]))),
    ("no pull-up on ENABLE_X", lambda: (_net("ENABLE_X")["members"].remove("R3.2"), _net("+3V3")["members"].append("R3.2"), OWN_WIRES.__setitem__("ENABLE_X", [("A4.GPA4", "A2.ENABLE")]))),
    ("GPB7 used as an input", lambda: next(e for e in EXPANDER_IO if e["pin"] == "GPB7").__setitem__("dir", "in")),
    ("schematic disagrees with the firmware", lambda: next(e for e in EXPANDER_IO if e["pin"] == "GPA0").__setitem__("signal", "STEP_Y")),
    ("4.7 k I2C pull-ups at 400 kHz", lambda: COMPONENTS["R1"].__setitem__("part", "4.7 kOhm")),
    ("C3 away from the expander", lambda: LANDING.__setitem__("C3.1", None)),
    ("a wire missing", lambda: OWN_WIRES.__setitem__("DIR_X", [("A4.GPA2", "A2.DIR")])),
    ("MS1 left low (full step) while the firmware assumes half step", lambda: (_net("+3V3")["members"].remove("A2.MS1"), _net("GND")["members"].append("A2.MS1"),
                                                                              LANDING.__setitem__("A2.MS1", "A2.GND (logic)"))),
]


def selftest():
    names = ("COMPONENTS", "NETS", "UNCONNECTED", "LANDING", "OWN_WIRES", "GPIO", "EXPANDER_IO")
    failures = []
    for label, mutate in MUTATIONS:
        saved = {n: copy.deepcopy(globals()[n]) for n in names}
        try:
            mutate()
            errs, _ = check(verbose=False)
        except Exception as e:
            errs = None
            failures.append(f"{label}: check() raised {e!r}")
        finally:
            for n in names:
                g = globals()[n]
                if isinstance(g, dict):
                    g.clear()
                    g.update(saved[n])
                else:
                    g[:] = saved[n]
        if errs is not None and not errs:
            failures.append(f"{label}: check() accepted it")
    return failures


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("check", "build"):
        sys.exit(__doc__)
    errors, prov = check()
    if errors:
        sys.exit(1)
    for p in prov:
        print("PROVISIONAL", p)
    if sys.argv[1] == "build":
        for name, fn in GENERATED.items():
            (HERE / name).write_text(fn())
        print("wrote hardware/electrical/v3/" + ", ".join(GENERATED))
        lib.render_png(HERE / "wiring_diagram.svg", HERE / "wiring_diagram.png", 1960, 1400)
        lib.render_png(HERE / "layout.svg", HERE / "layout.png", 1120, 640)
    else:
        gen = generated_errors()
        for e in gen:
            print("ERROR", e)
        print(f"generated files: {len(GENERATED) + 2 - len(gen)} of {len(GENERATED) + 2} current")
        st = selftest()
        for e in st:
            print("ERROR self-test:", e)
        print(f"self-test: {len(MUTATIONS) - len(st)} of {len(MUTATIONS)} broken designs rejected")
        if gen or st:
            sys.exit(1)


if __name__ == "__main__":
    main()
