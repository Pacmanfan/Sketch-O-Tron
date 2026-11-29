#!/usr/bin/env python3
"""Sketch-O-Tron V2 electrical architecture (REQ-CHAT-20261129-001, SOT-ELEC-008..012, ADR-000208).

V2 makes the MCP23017 the machine's I/O hub and uses only the CYD's
connectors. STEP and DIR come from a small motion controller on the same
I2C bus (A6), because the CYD has no output pin left for them once the
I2C bus is on its two free connector pins (see the audit in
pin_allocation.md). A6 is a PROPOSAL: nothing of it is bought or built
until the owner approves it (README.md).

One data model holds every component, pin and connection of V2. The
schematic (wiring_diagram.svg), the layout (layout.svg), the connection
tables (connections.md) and the pin allocation and V1/V2 comparison
(pin_allocation.md) are generated from it. The drawing primitives, the wire
list and its connectivity proof are shared with V1 (../wirelib.py). V1
(../wiring.py) is kept unchanged for comparison.

    python3 hardware/electrical/v2/wiring.py check   # rules + generated files current; exit 1 on any error
    python3 hardware/electrical/v2/wiring.py build   # rules, then write the SVGs, the Markdown (and PNGs with a headless browser)

Standard library only.
"""
import html
import importlib.util
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ELEC = HERE.parent
ROOT = ELEC.parent.parent
BOARD_H = ROOT / "firmware/include/board.h"
sys.path.insert(0, str(ELEC))
import wirelib as lib  # noqa: E402
from wirelib import box, warn, pin, ground, port, port_left, resistor_v, md_table  # noqa: E402


def load_v1():
    """V1's data, read only (the module file is named wiring.py too)."""
    spec = importlib.util.spec_from_file_location("sot_wiring_v1", ELEC / "wiring.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


REVISION = "Revision 2 (draft, proposed) · 2026-11-29 · not built or powered"
A6_ADDRESS = 0x30          # the motion controller's I2C target address (its own firmware; outside 0x20-0x27)
LEAD_REFS = "CRD"          # capacitors, resistors and diodes are wired by their own leads

# Raspberry Pi Pico pin-out (Raspberry Pi Pico datasheet): physical pin, name.
PICO = [(1, "GP0"), (2, "GP1"), (3, "GND"), (4, "GP2"), (5, "GP3"), (6, "GP4"), (7, "GP5"), (8, "GND"), (9, "GP6"), (10, "GP7"),
        (11, "GP8"), (12, "GP9"), (13, "GND"), (14, "GP10"), (15, "GP11"), (16, "GP12"), (17, "GP13"), (18, "GND"), (19, "GP14"), (20, "GP15"),
        (21, "GP16"), (22, "GP17"), (23, "GND"), (24, "GP18"), (25, "GP19"), (26, "GP20"), (27, "GP21"), (28, "GND"), (29, "GP22"), (30, "RUN"),
        (31, "GP26"), (32, "GP27"), (33, "AGND"), (34, "GP28"), (35, "ADC_VREF"), (36, "3V3(OUT)"), (37, "3V3_EN"), (38, "GND"), (39, "VSYS"), (40, "VBUS")]


def pico(name):
    """'A6.<pin> <name>' for a Pico pin name such as GP4 or VSYS (first match)."""
    n = next(p for p, nm in PICO if nm == name)
    return f"A6.{n} {name}"


# ---------------------------------------------------------------------------
# Components. Pins in the module's own order. provisional = check on the
# actual part first (see note); A6 is also not yet approved.
# ---------------------------------------------------------------------------
COMPONENTS = {
    "J1": dict(name="12 V DC barrel jack", part="panel jack, 11 mm hole (owner)", pins=["+", "-"],
               note="Centre pin = +12 V is assumed (the usual 'centre positive' adapter). Check the symbol on the power supply and measure before connecting anything.", provisional=True),
    "F1": dict(name="Input fuse", part="T2A slow-blow, 5 x 20 mm in an inline holder", pins=["1", "2"],
               note="Protects the wiring; sized for about 1.5 A of load (estimate, see the power table)."),
    "S1": dict(name="Master power switch", part="push-on/push-off, 12.5 mm hole (owner)", pins=["1", "2"],
               note="Switches +12 V after the fuse. Its DC current rating is not known: it must be rated for at least 2 A at 12 V DC.", provisional=True),
    "A5": dict(name="LM2596 buck converter module", part="LM2596 adjustable module", pins=["IN+", "IN-", "OUT+", "OUT-"],
               note="Input up to 40 V, 3 A (TI LM2596 datasheet). Set the output to 5.0 V with nothing connected to it."),
    "D1": dict(name="CYD back-feed diode", part="1N5819 Schottky, 1 A 40 V", pins=["A", "K"],
               note="Stops the CYD's USB 5 V from feeding back into the LM2596 when USB is plugged in with the 12 V switched off."),
    "D2": dict(name="Motion-controller supply diode", part="1N5819 Schottky, 1 A 40 V", pins=["A", "K"],
               note="Feeds A6's VSYS from the CYD's 5 V input. The Pico datasheet asks for a Schottky in series with an external supply on VSYS, so that the Pico's own USB can never feed the rest of the machine."),
    "A1": dict(name="ESP32-2432S028R (CYD)", part="resistive-touch CYD, development board (backlight on IO27)",
               pins=["P1-1 VIN", "P1-2 TX", "P1-3 RX", "P1-4 GND", "P3-1 IO21", "P3-2 IO22", "P3-3 IO35", "P3-4 GND",
                     "CN1-1 3V3", "CN1-2 IO27", "CN1-3", "CN1-4 GND"],
               note="Only the board's own connectors are used (P1 power/serial, P3 'extended IO', CN1). Nothing is soldered to the board: the RGB LED (IO4, IO16, IO17), the speaker (IO26), the microSD slot, the display and the touch controller keep their functions."),
    "A2": dict(name="A4988 driver #1 (motor 1, X, left knob)", part="A4988 carrier (Pololu pin-out)",
               pins=["ENABLE", "MS1", "MS2", "MS3", "RESET", "SLEEP", "STEP", "DIR", "VMOT", "GND (motor)", "2B", "2A", "1A", "1B", "VDD", "GND (logic)"],
               note="Pin order of the Pololu carrier and the common clones; check the silkscreen of your modules."),
    "A3": dict(name="A4988 driver #2 (motor 2, Y, right knob)", part="A4988 carrier (Pololu pin-out)",
               pins=["ENABLE", "MS1", "MS2", "MS3", "RESET", "SLEEP", "STEP", "DIR", "VMOT", "GND (motor)", "2B", "2A", "1A", "1B", "VDD", "GND (logic)"],
               note="As A2."),
    "A4": dict(name="MCP23017 I2C expander module (the I/O hub)", part="MCP23017 breakout",
               pins=["VCC", "GND", "SCL", "SDA", "RESET", "A0", "A1", "A2", "INTA", "INTB"] + [f"GPA{i}" for i in range(8)] + [f"GPB{i}" for i in range(8)],
               note="Breakout boards differ: some have pull-ups on SDA/SCL and RESET, a decoupling capacitor or address jumpers. Check yours (see the MCP23017 table)."),
    "A6": dict(name="Motion controller (PROPOSED: needs the owner's approval)", part="Raspberry Pi Pico (RP2040), 3.3 V logic",
               pins=[f"{n} {nm}" for n, nm in PICO],
               note="Not bought yet. A step-timing co-processor on the I2C bus: it receives the step events the CYD's motion engine computes and outputs them as STEP/DIR pulses with exact timing. Pin-out from the Raspberry Pi Pico datasheet; check the board's silkscreen.", provisional=True),
    "M1": dict(name="Stepper motor 1 (X)", part="bipolar stepper, 4 wires (owner)", pins=["coil A", "coil A'", "coil B", "coil B'"],
               note="Rated current and coil resistance are not known yet: read the label or datasheet; they set the current limit.", provisional=True),
    "M2": dict(name="Stepper motor 2 (Y)", part="bipolar stepper, 4 wires (owner)", pins=["coil A", "coil A'", "coil B", "coil B'"],
               note="As M1.", provisional=True),
    "C1": dict(name="VMOT bulk capacitor, driver #1", part="100 uF 35 V electrolytic", pins=["+", "-"],
               note="Pololu: at least 47 uF across VMOT and GND, close to the board; the Allegro application circuit shows 100 uF."),
    "C2": dict(name="VMOT bulk capacitor, driver #2", part="100 uF 35 V electrolytic", pins=["+", "-"], note="As C1."),
    "C3": dict(name="MCP23017 decoupling capacitor", part="100 nF ceramic", pins=["1", "2"],
               note="The datasheet asks for a bypass capacitor from VDD to VSS. Solder it across the module's VCC and GND pins; leave it out only if the module already has one next to the chip.", provisional=True),
    "R1": dict(name="I2C SDA pull-up", part="4.7 kOhm", pins=["1", "2"], note="Fit only if the MCP23017 module has no SDA pull-up.", provisional=True),
    "R2": dict(name="I2C SCL pull-up", part="4.7 kOhm", pins=["1", "2"], note="Fit only if the MCP23017 module has no SCL pull-up.", provisional=True),
    "R3": dict(name="X ENABLE pull-up (driver #1 off until the firmware enables it)", part="4.7 kOhm", pins=["1", "2"],
               note="Holds A2's ENABLE high (outputs off) while the expander's pins are still inputs. 4.7 k rather than V1's 10 k because the carrier's own ENABLE pull-down is of unknown value (check: ENABLE must read at least 2.5 V before the firmware runs)."),
    "R4": dict(name="MCP23017 RESET pull-up", part="10 kOhm", pins=["1", "2"], note="The datasheet: RESET must be externally biased. Not needed if the module already pulls it up."),
    "R5": dict(name="Y ENABLE pull-up (driver #2 off until the firmware enables it)", part="4.7 kOhm", pins=["1", "2"], note="As R3, for A3."),
    "TB1": dict(name="+12 V distribution", part="terminal strip or lever connectors", pins=["IN", "OUT1", "OUT2", "OUT3"], note=""),
    "TB2": dict(name="Ground star point", part="ground bus: 8-way terminal strip, or two linked 5-way lever connectors", pins=["1", "2", "3", "4", "5", "6", "7", "8"], note="The one point where the power returns meet."),
    "TB3": dict(name="+3.3 V distribution", part="small terminal strip next to A4", pins=["IN", "1", "2", "3", "4", "5", "6"], note="Fed from the CYD's CN1-1 (its 3.3 V regulator)."),
}

# Rails and signal classes: colour (SVG), width, description.
CLASSES = {
    "12V": ("#b00020", 4.0, "+12 V (motor and input power)"),
    "12VIN": ("#b00020", 4.0, "+12 V before the switch"),
    "5V": ("#e03131", 3.0, "+5 V (CYD and motion-controller supply)"),
    "3V3": ("#ff7b7b", 2.4, "+3.3 V (logic supply)"),
    "GND": ("#111111", 2.4, "ground"),
    "I2C": ("#1c64d6", 2.0, "I2C (SDA, SCL)"),
    "STEP": ("#2b8a3e", 2.0, "STEP"),
    "DIR": ("#7048e8", 2.0, "DIR"),
    "EN": ("#e67700", 2.0, "ENABLE (active low)"),
    "MS": ("#8d5524", 2.0, "MS1-MS3 (step size)"),
    "COILA": ("#c2255c", 2.6, "motor coil A pair"),
    "COILB": ("#5c7c0d", 2.6, "motor coil B pair"),
    "RST": ("#ff7b7b", 2.0, "expander RESET (pulled up)"),
}

# Rails: nominal voltage of each power net.
RAILS = {"+12V": 12.0, "+12V_IN": 12.0, "+12V_FUSED": 12.0, "+5V_LM": 5.0, "+5V_CYD": 4.7, "+5V_MC": 4.3, "+3V3": 3.3, "EXP_RESET": 3.3}

# ---------------------------------------------------------------------------
# Nets: every connection. A pin is "REF.PIN".
# ---------------------------------------------------------------------------
NETS = [
    dict(name="+12V_IN", cls="12VIN", members=["J1.+", "F1.1"], note="jack centre pin to fuse"),
    dict(name="+12V_FUSED", cls="12VIN", members=["F1.2", "S1.1"], note="fuse to switch"),
    dict(name="+12V", cls="12V", members=["S1.2", "TB1.IN", "TB1.OUT1", "TB1.OUT2", "TB1.OUT3", "A2.VMOT", "A3.VMOT", "C1.+", "C2.+", "A5.IN+"],
         note="switched 12 V rail: the two VMOT pins and the LM2596 only"),
    dict(name="+5V_LM", cls="5V", members=["A5.OUT+", "D1.A"], note="LM2596 output, set to 5.0 V"),
    dict(name="+5V_CYD", cls="5V", members=["D1.K", "A1.P1-1 VIN", "D2.A"],
         note="about 4.7 V after the Schottky, the same as the CYD gets from USB through its own Schottky"),
    dict(name="+5V_MC", cls="5V", members=["D2.K", pico("VSYS")], note="about 4.3 V after the second Schottky; VSYS accepts 1.8-5.5 V (Pico datasheet)"),
    dict(name="+3V3", cls="3V3", members=["A1.CN1-1 3V3", "TB3.IN", "TB3.1", "TB3.2", "TB3.3", "TB3.4", "TB3.5", "TB3.6",
                                          "A4.VCC", "A2.VDD", "A3.VDD", "A2.RESET", "A2.SLEEP", "A3.RESET", "A3.SLEEP",
                                          "R1.1", "R2.1", "R3.1", "R4.1", "R5.1", "C3.1"],
         note="from the CYD's 3.3 V regulator (CN1-1); the logic rail of the expander and both drivers. Also holds each driver's RESET and SLEEP high (RESET linked to SLEEP on the module): normal operation"),
    dict(name="GND", cls="GND", members=["J1.-", "TB2.1", "TB2.2", "TB2.3", "TB2.4", "TB2.5", "TB2.6", "TB2.7", "TB2.8", "A5.IN-", "A5.OUT-",
                                         "A2.GND (motor)", "A3.GND (motor)", "C1.-", "C2.-", "A1.P1-4 GND", "A1.P3-4 GND",
                                         "A4.GND", "A2.GND (logic)", "A3.GND (logic)", "A4.A0", "A4.A1", "A4.A2", "C3.2", "A6.8 GND"],
         note="one ground; the power returns meet at TB2, the logic grounds ride in the I2C cable"),
    dict(name="I2C_SDA", cls="I2C", members=["A1.P3-1 IO21", "A4.SDA", "R1.2", pico("GP4")], note="the CYD, the expander and the motion controller"),
    dict(name="I2C_SCL", cls="I2C", members=["A1.P3-2 IO22", "A4.SCL", "R2.2", pico("GP5")], note=""),
    dict(name="EXP_RESET", cls="RST", members=["A4.RESET", "R4.2"], note="pulled up to +3.3 V"),
    dict(name="X_EN", cls="EN", members=["A4.GPA0", "A2.ENABLE", "R3.2"], note="driver #1 ENABLE (active low), pulled up by R3: outputs off until the firmware drives GPA0 low"),
    dict(name="X_MS1", cls="MS", members=["A4.GPA1", "A2.MS1"], note="driver #1 step size"),
    dict(name="X_MS2", cls="MS", members=["A4.GPA2", "A2.MS2"], note=""),
    dict(name="X_MS3", cls="MS", members=["A4.GPA3", "A2.MS3"], note=""),
    dict(name="Y_EN", cls="EN", members=["A4.GPA4", "A3.ENABLE", "R5.2"], note="driver #2 ENABLE (active low), pulled up by R5"),
    dict(name="Y_MS1", cls="MS", members=["A4.GPA5", "A3.MS1"], note="driver #2 step size"),
    dict(name="Y_MS2", cls="MS", members=["A4.GPA6", "A3.MS2"], note=""),
    dict(name="Y_MS3", cls="MS", members=["A4.GPA7", "A3.MS3"], note="GPA7 is an output-only pin (datasheet): used as an output"),
    dict(name="STEP_X", cls="STEP", members=[pico("GP10"), "A2.STEP"], note="from the motion controller"),
    dict(name="DIR_X", cls="DIR", members=[pico("GP11"), "A2.DIR"], note=""),
    dict(name="STEP_Y", cls="STEP", members=[pico("GP12"), "A3.STEP"], note=""),
    dict(name="DIR_Y", cls="DIR", members=[pico("GP13"), "A3.DIR"], note=""),
    dict(name="M1_COIL_A", cls="COILA", members=["A2.1A", "M1.coil A"], note=""),
    dict(name="M1_COIL_A'", cls="COILA", members=["A2.1B", "M1.coil A'"], note=""),
    dict(name="M1_COIL_B", cls="COILB", members=["A2.2A", "M1.coil B"], note=""),
    dict(name="M1_COIL_B'", cls="COILB", members=["A2.2B", "M1.coil B'"], note=""),
    dict(name="M2_COIL_A", cls="COILA", members=["A3.1A", "M2.coil A"], note=""),
    dict(name="M2_COIL_A'", cls="COILA", members=["A3.1B", "M2.coil A'"], note=""),
    dict(name="M2_COIL_B", cls="COILB", members=["A3.2A", "M2.coil B"], note=""),
    dict(name="M2_COIL_B'", cls="COILB", members=["A3.2B", "M2.coil B'"], note=""),
]

# The expander's 16 GPIOs: what each does (the MCP23017 table). implemented
# = hardware that exists in V2; the others are reserved capacity, unconnected.
EXPANDER_IO = []
for axis, base, drv, rref in (("X", 0, "A2", "R3"), ("Y", 4, "A3", "R5")):
    EXPANDER_IO.append(dict(pin=f"GPA{base}", dir="out", signal=f"{axis}_EN", dest=f"{drv} ENABLE", active="low = outputs on",
                            pull=f"{rref} 4.7 kOhm to +3.3 V", reset=f"input (high impedance): {rref} holds ENABLE high, outputs off",
                            fw=f"enable/disable the {axis} driver (IStepperDriver::enable/disable)", implemented=True))
    for k, pd in ((1, "100 kOhm"), (2, "50 kOhm"), (3, "100 kOhm")):
        EXPANDER_IO.append(dict(pin=f"GPA{base + k}", dir="out", signal=f"{axis}_MS{k}", dest=f"{drv} MS{k}", active="high",
                                pull=f"A4988 internal pull-down ({pd})", reset="input (high impedance): pulled low, full step",
                                fw=f"{axis} step size (MS1-MS3 table of the A4988)", implemented=True))
for i, (sig, dest, fw) in enumerate((("X_LIMIT", "X limit / home switch", "homing and travel limit"),
                                     ("Y_LIMIT", "Y limit / home switch", "homing and travel limit"),
                                     ("STOP", "STOP push-button", "stop request"),
                                     ("AUX", "auxiliary push-button", "user input"))):
    EXPANDER_IO.append(dict(pin=f"GPB{i}", dir="in", signal=sig, dest=f"{dest} (not fitted in V2)", active="low (switch to GND)",
                            pull="internal 100 kOhm (GPPU) once fitted; add 10 kOhm to +3.3 V and 100 nF to GND at the switch",
                            reset="input (high impedance)", fw=f"reserved: {fw}, polled over I2C", implemented=False))
for i in (4, 5, 6):
    EXPANDER_IO.append(dict(pin=f"GPB{i}", dir="in", signal="spare", dest="—", active="—", pull="—", reset="input (high impedance)",
                            fw="spare input", implemented=False))
EXPANDER_IO.append(dict(pin="GPB7", dir="out", signal="spare", dest="—", active="—", pull="—",
                        reset="input (high impedance); never configure it as an input", fw="spare output (the datasheet allows GPB7 only as an output)", implemented=False))
OUTPUT_ONLY = {"GPA7", "GPB7"}     # MCP23017 datasheet DS20001952 revision D onward

# The motion controller's pins with a function.
A6_IO = [
    dict(pin=pico("GP4"), signal="I2C_SDA", dir="open-drain", fw=f"I2C0 target at 0x{A6_ADDRESS:02X}; internal pull-up off (R1 / the module's pull-up)"),
    dict(pin=pico("GP5"), signal="I2C_SCL", dir="open-drain", fw="I2C0"),
    dict(pin=pico("GP10"), signal="STEP_X", dir="output", fw="step pulses, motor 1 (PIO: at least 2 us high and 2 us low)"),
    dict(pin=pico("GP11"), signal="DIR_X", dir="output", fw="direction, motor 1 (set at least 1 us before the next step edge)"),
    dict(pin=pico("GP12"), signal="STEP_Y", dir="output", fw="step pulses, motor 2"),
    dict(pin=pico("GP13"), signal="DIR_Y", dir="output", fw="direction, motor 2"),
]


def _unconnected():
    u = {
        "A1.P1-2 TX": "serial console and programming (UART0, IO1): keep free",
        "A1.P1-3 RX": "serial console and programming (UART0, IO3): keep free",
        "A1.P3-3 IO35": "input only, no pull-up: reserved for the expander's INTA if fitted inputs ever need an interrupt; V2 polls, so no wire",
        "A1.CN1-2 IO27": "the backlight on this board (verified: the picture appears with IO27 high): do not connect",
        "A1.CN1-3": "IO22 per the community pin table, unconnected on the manufacturer's schematic; IO22 is already used on P3: leave free",
        "A1.CN1-4 GND": "ground; the CYD is already grounded through P1-4 (to TB2) and P3-4 (the I2C cable): a third ground wire would only make a loop",
        "A4.INTA": "not wired: no input is fitted in V2 and inputs are polled; reserved for P3-3 IO35",
        "A4.INTB": "not needed: IOCON.MIRROR = 1 would put both ports on INTA",
    }
    for e in EXPANDER_IO:
        if not e["implemented"]:
            what = e["dest"] if e["signal"] != "spare" else e["fw"]
            u[f"A4.{e['pin']}"] = ("reserved input: " if e["dir"] == "in" and e["signal"] != "spare" else "") + what
    used = {m for n in NETS for m in n["members"] if m.startswith("A6.")}
    for n, nm in PICO:
        p = f"A6.{n} {nm}"
        if p in used:
            continue
        if nm in ("GND", "AGND"):
            u[p] = "ground, joined to pin 8 on the board" if nm == "GND" else "analogue ground: not used"
        elif nm == "RUN":
            u[p] = "the RP2040's reset input, pulled up on the board: leave free"
        elif nm == "3V3(OUT)":
            u[p] = "the Pico's own 3.3 V regulator output: never join it to the CYD's +3V3 (two regulators in parallel)"
        elif nm == "3V3_EN":
            u[p] = "regulator enable, pulled up on the board: leave free"
        elif nm == "VBUS":
            u[p] = "the Pico's USB 5 V: for programming over USB only, leave free"
        elif nm == "ADC_VREF":
            u[p] = "ADC reference: not used"
        else:
            u[p] = "spare GPIO of the motion controller"
    return u


UNCONNECTED = _unconnected()

# Physical wiring (the wire list), as in V1 (wirelib.wire_list).
LANDING = {
    "C1.+": "A2.VMOT", "C1.-": "A2.GND (motor)",          # bulk capacitor right at its driver (Pololu)
    "C2.+": "A3.VMOT", "C2.-": "A3.GND (motor)",
    "A2.RESET": "A2.SLEEP", "A3.RESET": "A3.SLEEP",       # RESET linked to SLEEP on the module (Pololu)
    "R1.1": "A4.VCC", "R2.1": "A4.VCC", "R3.1": "A4.VCC", "R4.1": "A4.VCC", "R5.1": "A4.VCC",   # pull-ups sit on the expander
    "C3.1": "A4.VCC", "C3.2": "A4.GND",                    # decoupling right at the expander
    "A4.GND": "A1.P3-4 GND", "A1.P3-4 GND": None,          # expander ground rides in the P3 cable
    "A6.8 GND": "A4.GND",                                  # motion-controller ground rides in the I2C cable from the expander
    "A4.A0": "A4.GND", "A4.A1": "A4.GND", "A4.A2": "A4.GND",                  # address pins jumpered to GND
}
OWN_WIRES = {
    "I2C_SDA": [("A1.P3-1 IO21", "A4.SDA"), ("R1.2", "A4.SDA"), ("A4.SDA", pico("GP4"))],
    "I2C_SCL": [("A1.P3-2 IO22", "A4.SCL"), ("R2.2", "A4.SCL"), ("A4.SCL", pico("GP5"))],
    "EXP_RESET": [("R4.2", "A4.RESET")],
    "X_EN": [("A4.GPA0", "A2.ENABLE"), ("R3.2", "A4.GPA0")],
    "Y_EN": [("A4.GPA4", "A3.ENABLE"), ("R5.2", "A4.GPA4")],
    "+5V_CYD": [("A1.P1-1 VIN", "D1.K"), ("D2.A", "D1.K", "lead")],
    "+5V_MC": [(pico("VSYS"), "D2.K")],
}
INTERNAL = [("A1.P1-4 GND", "A1.P3-4 GND", "both are the CYD's ground (manufacturer schematic)")]

# The ESP32 GPIOs V2 uses: connector pins only.
GPIO = [
    dict(gpio=21, where="P3-1 (connector)", signal="I2C_SDA", dest="A4 SDA, A6 GP4", dir="open-drain", status="provisional",
         prereq="IO21 is the backlight on the manufacturer's schematic revision; on this board the backlight is IO27, so IO21 should be free, but that is not checked. The firmware drives IO21 as a second backlight pin today (board.h SOT_TFT_BACKLIGHT): it must stop before anything is connected. Check: with the board unpowered, IO21 (P3-1) must show no low resistance to GND or 3.3 V."),
    dict(gpio=22, where="P3-2 (connector)", signal="I2C_SCL", dest="A4 SCL, A6 GP5", dir="open-drain", status="confirmed", prereq=""),
]

# ---------------------------------------------------------------------------
# The audit: every GPIO of the ESP32-WROOM-32 on this board (docs/CYD_CONFIGURATION.md,
# the manufacturer's schematic, firmware/include/board.h). flags: strap, flash,
# uart, input (input only), led, speaker, display, touch, sd, backlight, button.
# ---------------------------------------------------------------------------
CYD_AUDIT = [
    dict(gpio=0, board="BOOT button", reach="button only", flags={"strap", "button"}),
    dict(gpio=1, board="UART0 TX to the CH340 (serial console, programming)", reach="P1-2", flags={"uart"}, boot="sends the boot log"),
    dict(gpio=2, board="display DC", reach="—", flags={"strap", "display"}),
    dict(gpio=3, board="UART0 RX, driven by the CH340", reach="P1-3", flags={"uart"}, boot="receives programming data"),
    dict(gpio=4, board="RGB LED, red", reach="solder only", flags={"led"}),
    dict(gpio=5, board="microSD CS", reach="—", flags={"strap", "sd"}),
    dict(gpio=6, board="module flash (IO6-IO11)", reach="—", flags={"flash"}),
    dict(gpio=12, board="display MISO", reach="—", flags={"strap", "display"}),
    dict(gpio=13, board="display MOSI", reach="—", flags={"display"}),
    dict(gpio=14, board="display SCK", reach="—", flags={"display"}),
    dict(gpio=15, board="display CS", reach="—", flags={"strap", "display"}),
    dict(gpio=16, board="RGB LED, green", reach="solder only", flags={"led"}),
    dict(gpio=17, board="RGB LED, blue", reach="solder only", flags={"led"}),
    dict(gpio=18, board="microSD SCK", reach="—", flags={"sd"}),
    dict(gpio=19, board="microSD MISO", reach="—", flags={"sd"}),
    dict(gpio=21, board="backlight on the manufacturer's revision; expected free on this board (not checked); capacitive variant: touch interrupt", reach="P3-1", flags=set()),
    dict(gpio=22, board="free", reach="P3-2 (and CN1-3 on some revisions)", flags=set()),
    dict(gpio=23, board="microSD MOSI", reach="—", flags={"sd"}),
    dict(gpio=25, board="touch CLK (XPT2046)", reach="—", flags={"touch"}),
    dict(gpio=26, board="speaker amplifier input", reach="P4 speaker connector (amplified); solder at R4", flags={"speaker"}),
    dict(gpio=27, board="backlight on this board (verified)", reach="CN1-2", flags={"backlight"}),
    dict(gpio=32, board="touch MOSI", reach="—", flags={"touch"}),
    dict(gpio=33, board="touch CS", reach="—", flags={"touch"}),
    dict(gpio=34, board="light sensor (LDR)", reach="—", flags={"input"}),
    dict(gpio=35, board="free", reach="P3-3", flags={"input"}),
    dict(gpio=36, board="touch IRQ", reach="—", flags={"input", "touch"}),
    dict(gpio=39, board="touch MISO", reach="—", flags={"input", "touch"}),
]
ESP32_GPIOS = [0, 1, 2, 3, 4, 5, 6, 12, 13, 14, 15, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33, 34, 35, 36, 39]   # 6 stands for IO6-IO11
LED_PINS, SPEAKER_PINS = {4, 16, 17}, {26}
STRAPPING, FLASH, INPUT_ONLY, UART0 = {0, 2, 5, 12, 15}, {6, 7, 8, 9, 10, 11}, {34, 35, 36, 39}, {1, 3}
FLAG_TEXT = {"strap": "strapping pin", "flash": "module flash", "uart": "serial console", "input": "input only", "led": "on-board RGB LED",
             "speaker": "on-board speaker", "display": "display", "touch": "touch controller", "sd": "microSD", "backlight": "backlight",
             "button": "BOOT button"}

# Electrical facts used by the checks (sources in README.md).
A4988 = dict(vmot=(8, 35), vdd=(3.0, 5.5), vih_frac=0.7, vil_frac=0.3, bulk_min_uf=47)
MCP = dict(vdd=(1.8, 5.5), addr_base=0x20)
PICO_VSYS = (1.8, 5.5)
LOGIC_3V3_PARTS = ("A4", "A6")      # every I2C device runs its I/O at 3.3 V


def net_of(p):
    return lib.net_of(p, NETS)


def wire_list():
    return lib.wire_list(NETS, LANDING, OWN_WIRES, LEAD_REFS)


def i2c_address():
    bits = {a: 0 if net_of(f"A4.{a}")["name"] == "GND" else 1 for a in ("A0", "A1", "A2")}
    return MCP["addr_base"] | (bits["A2"] << 2) | (bits["A1"] << 1) | bits["A0"]


def audit_verdict(row):
    """Can this CYD GPIO take external wiring in V2, and why (not)."""
    fl = row["flags"]
    if fl - {"input"}:
        return False, "no: " + ", ".join(FLAG_TEXT[f] for f in sorted(fl - {"input"}))
    if "input" in fl:
        return True, "input only"
    return True, "yes"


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

    # ---- the CYD: connectors only, no on-board peripheral pin (SOT-ELEC-009)
    for p in COMPONENTS["A1"]["pins"]:
        if not re.match(r"(P1|P3|CN1)-\d", p):
            errors.append(f"A1.{p}: V2 uses only the CYD's connectors, not a soldered tap")
    audit = {r["gpio"]: r for r in CYD_AUDIT}
    if sorted(audit) != ESP32_GPIOS:
        errors.append("the CYD audit must list every GPIO of the module exactly once")
    used = lib.board_used_pins(BOARD_H)
    for g, names in used.items():
        row = audit.get(g)
        if row is None:
            errors.append(f"board.h uses IO{g} ({', '.join(names)}), which the audit does not list")
            continue
        free, _ = audit_verdict(row)
        if free and not any(x["gpio"] == g and x["status"] == "provisional" and "SOT_TFT_BACKLIGHT" in x["prereq"] for x in GPIO):
            errors.append(f"audit: IO{g} is marked free but board.h uses it for {', '.join(names)}")
    for n, row in audit.items():
        fl = row["flags"]
        if (n in LED_PINS) != ("led" in fl) or (n in SPEAKER_PINS) != ("speaker" in fl) or (n in STRAPPING) != ("strap" in fl) \
                or (n in INPUT_ONLY) != ("input" in fl) or (n in UART0) != ("uart" in fl) or (n == 6) != ("flash" in fl):
            errors.append(f"audit: the flags of IO{n} disagree with the module's pin classes")
    a1_signal_pins = {m: n["name"] for n in NETS for m in n["members"] if m.startswith("A1.") and re.search(r"\bIO\d+\b", m)}
    for g in GPIO:
        n, label = g["gpio"], f"IO{g['gpio']} ({g['signal']})"
        p = next((m for m in a1_signal_pins if re.search(rf"\bIO{n}\b", m)), None)
        if p is None or a1_signal_pins[p] != g["signal"]:
            errors.append(f"{label}: the GPIO table and the nets disagree")
        row = audit.get(n)
        free, why = audit_verdict(row) if row else (False, "not in the audit")
        if not free:
            errors.append(f"{label}: the audit says {why}")
        if n in LED_PINS:
            errors.append(f"{label}: IO{n} is the on-board RGB LED")
        if n in SPEAKER_PINS:
            errors.append(f"{label}: IO{n} is the on-board speaker")
        if n in FLASH or n in STRAPPING or n in UART0 or n == 27:
            errors.append(f"{label}: IO{n} is reserved by the board")
        if n in INPUT_ONLY and g["dir"] != "input":
            errors.append(f"{label}: IO{n} is input only but is used as {g['dir']}")
        if n in used and not (g["status"] == "provisional" and g["prereq"]):
            errors.append(f"{label}: board.h uses IO{n} for {', '.join(used[n])}")
        if g["status"] == "provisional":
            provisional.append(f"IO{n} {g['signal']}: {g['prereq']}")
    if len(a1_signal_pins) != len(GPIO):
        errors.append("every CYD GPIO in a net must be in the GPIO table")
    # the premise of A6: no output-capable CYD pin is left over for STEP/DIR
    spare = [r["gpio"] for r in CYD_AUDIT if audit_verdict(r)[1] == "yes" and r["gpio"] not in {g["gpio"] for g in GPIO}]
    if spare:
        errors.append(f"audit: IO{spare} would be free outputs: direct STEP/DIR from the CYD must be reconsidered before A6")

    # ---- motion signals: deterministic, never through the expander or the CYD (SOT-ELEC-011)
    for sig in ("STEP_X", "DIR_X", "STEP_Y", "DIR_Y"):
        ms = next(n for n in NETS if n["name"] == sig)["members"]
        if any(m.startswith(("A4.", "A1.")) for m in ms) or sum(m.startswith("A6.") for m in ms) != 1:
            errors.append(f"{sig} must come from one motion-controller pin, not from the expander or a CYD GPIO")
        if not any(e["signal"] == sig and e["pin"] in ms for e in A6_IO):
            errors.append(f"{sig}: the motion-controller table and the nets disagree")

    # ---- the motion controller A6
    if net_of(pico("VSYS"))["name"] != "+5V_MC" or net_of("D2.K")["name"] != "+5V_MC" or net_of("D2.A")["name"] != "+5V_CYD":
        errors.append("A6: VSYS must be fed from the CYD's 5 V input through D2")
    if not PICO_VSYS[0] <= RAILS["+5V_MC"] <= PICO_VSYS[1]:
        errors.append(f"A6: VSYS {RAILS['+5V_MC']} V outside {PICO_VSYS}")
    for nm in ("3V3(OUT)", "VBUS"):
        if net_of(pico(nm)) is not None:
            errors.append(f"A6.{nm} must stay unconnected")
    for e in A6_IO:
        n = net_of(e["pin"])
        if n is None or n["name"] != e["signal"]:
            errors.append(f"A6 {e['pin']}: the motion-controller table and the nets disagree")
    if not any(m.startswith("A6.") for m in next(n for n in NETS if n["name"] == "GND")["members"]):
        errors.append("A6 must be grounded")

    # ---- I2C bus
    for name, pull in (("I2C_SDA", "R1"), ("I2C_SCL", "R2")):
        ms = next(n for n in NETS if n["name"] == name)["members"]
        if not (any(m.startswith("A1.") for m in ms) and any(m.startswith("A4.") for m in ms) and any(m.startswith("A6.") for m in ms)):
            errors.append(f"{name}: the CYD, the expander and the motion controller must all be on the bus")
        if f"{pull}.2" not in ms or net_of(f"{pull}.1")["name"] != "+3V3":
            errors.append(f"{name}: needs its pull-up to +3.3 V")
    if net_of("A4.VCC")["name"] != "+3V3":
        errors.append("A4: VCC must be on the CYD's +3.3 V (the pull-ups then never exceed 3.3 V)")
    if not (0x08 <= A6_ADDRESS <= 0x77) or (A6_ADDRESS & 0x78) == 0x20 or A6_ADDRESS == i2c_address():
        errors.append(f"A6 address 0x{A6_ADDRESS:02X} collides with the expander's range or is reserved")
    rail3 = next(n for n in NETS if n["name"] == "+3V3")["members"]
    sources = [m for m in rail3 if m in ("A1.CN1-1 3V3", pico("3V3(OUT)"), "A5.OUT+")]
    if sources != ["A1.CN1-1 3V3"]:
        errors.append("+3V3 must have exactly one source, the CYD's regulator")

    # ---- A4988 drivers (SOT-ELEC-003)
    for ref, cap, axis, rref in (("A2", "C1", "X", "R3"), ("A3", "C2", "Y", "R5")):
        if not A4988["vmot"][0] <= RAILS["+12V"] <= A4988["vmot"][1] or net_of(f"{ref}.VMOT")["name"] != "+12V":
            errors.append(f"{ref}: VMOT must be on the 12 V rail, within {A4988['vmot']} V")
        vdd = RAILS.get(net_of(f"{ref}.VDD")["name"], 0)
        if not A4988["vdd"][0] <= vdd <= A4988["vdd"][1]:
            errors.append(f"{ref}: VDD {vdd} V outside {A4988['vdd']}")
        if A4988["vih_frac"] * vdd > 3.3 * 0.9:
            errors.append(f"{ref}: with VDD {vdd} V the logic high threshold is above what a 3.3 V output gives")
        tie = net_of(f"{ref}.RESET")
        if tie is None or f"{ref}.SLEEP" not in tie["members"] or RAILS.get(tie["name"]) != 3.3:
            errors.append(f"{ref}: RESET and SLEEP must be tied together to the logic supply")
        if net_of(f"{cap}.+")["name"] != "+12V" or net_of(f"{cap}.-")["name"] != "GND":
            errors.append(f"{cap}: bulk capacitor must sit across +12 V and GND")
        if int(re.match(r"(\d+)", COMPONENTS[cap]["part"]).group(1)) < A4988["bulk_min_uf"]:
            errors.append(f"{cap}: less than {A4988['bulk_min_uf']} uF")
        if LANDING.get(f"{cap}.+") != f"{ref}.VMOT" or LANDING.get(f"{cap}.-") != f"{ref}.GND (motor)":
            errors.append(f"{cap} must be wired across {ref}'s own VMOT and GND pins")
        for g in ("GND (motor)", "GND (logic)"):
            if net_of(f"{ref}.{g}")["name"] != "GND":
                errors.append(f"{ref}.{g} not on GND")
        en = net_of(f"{ref}.ENABLE")
        if en["name"] != f"{axis}_EN" or f"{rref}.2" not in en["members"] or net_of(f"{rref}.1")["name"] != "+3V3":
            errors.append(f"{ref}: ENABLE needs its own pull-up to +3.3 V that keeps the outputs off at power-up")
        for p in ("ENABLE", "MS1", "MS2", "MS3"):
            ms = net_of(f"{ref}.{p}")["members"]
            if not any(m.startswith("A4.GP") for m in ms) or any(m.startswith(("A2.", "A3.")) and not m.startswith(ref + ".") for m in ms):
                errors.append(f"{ref}.{p} must be driven by the expander, for this driver alone")

    # ---- MCP23017 (SOT-ELEC-010)
    vcc = RAILS.get(net_of("A4.VCC")["name"], 0)
    if not MCP["vdd"][0] <= vcc <= MCP["vdd"][1] or vcc > 3.3:
        errors.append(f"A4: VCC {vcc} V must be 3.3 V")
    for a in ("A0", "A1", "A2", "RESET"):
        if net_of(f"A4.{a}") is None:
            errors.append(f"A4.{a} must be biased (datasheet)")
    if net_of("C3.1")["name"] != "+3V3" or net_of("C3.2")["name"] != "GND" or LANDING.get("C3.1") != "A4.VCC" or LANDING.get("C3.2") != "A4.GND":
        errors.append("C3 must decouple the expander at its own VCC and GND pins")
    pins16 = [f"GPA{i}" for i in range(8)] + [f"GPB{i}" for i in range(8)]
    if [e["pin"] for e in EXPANDER_IO] != pins16:
        errors.append("the expander table must list GPA0-GPA7 and GPB0-GPB7 in order")
    for e in EXPANDER_IO:
        p = f"A4.{e['pin']}"
        if e["pin"] in OUTPUT_ONLY and e["dir"] != "out":
            errors.append(f"{p}: output only (datasheet), but listed as {e['dir']}")
        n = net_of(p)
        if e["implemented"] and (n is None or n["name"] != e["signal"]):
            errors.append(f"{p}: implemented in the table but its net is {n['name'] if n else 'missing'}")
        if not e["implemented"] and n is not None:
            errors.append(f"{p}: reserved in the table but connected to {n['name']}")
        for k in ("dir", "active", "pull", "reset", "fw", "dest"):
            if not e.get(k):
                errors.append(f"{p}: the table has no {k}")

    # ---- power: 12 V and 5 V reach no logic part (SOT-ELEC-012)
    for n in NETS:
        v = RAILS.get(n["name"], 0)
        for m in n["members"]:
            ref = m.split(".")[0]
            if v > 5.5 and (ref in ("A1", "A4", "A6") or m.endswith(".VDD")):
                errors.append(f"{m}: 12 V would reach a logic part")
            if 3.6 < v <= 5.5 and (ref == "A4" or m.endswith(".VDD")):
                errors.append(f"{m}: 5 V would reach a 3.3 V logic input")

    # ---- the firmware assigns no CYD STEP/DIR pin (SOT-ELEC-007). V2 is
    # superseded by V3 (ADR-000209), whose motor bus (SOT_MOTOR_*) board.h now
    # defines; only a STEP/DIR GPIO on the CYD would contradict this plan.
    bh = BOARD_H.read_text()
    if re.search(r"#define\s+SOT_\w*(STEP|DIR)\w*\s", bh):
        errors.append("board.h defines a STEP/DIR pin on the CYD: update this check and the plan together")

    # ---- the wire list joins every net
    errors += lib.wiring_errors(NETS, LANDING, OWN_WIRES, INTERNAL, LEAD_REFS)

    # ---- V1 is preserved and still valid
    v1_errors, _ = load_v1().check(verbose=False)
    errors += [f"V1: {e}" for e in v1_errors]

    if verbose:
        for e in errors:
            print("ERROR", e)
        print(f"V2 wiring check: {len(NETS)} nets, {len(idx)} pins ({len(UNCONNECTED)} deliberately free), "
              f"{len(GPIO)} CYD GPIOs ({len(provisional)} provisional), {cyd_wire_count()} wires at the CYD, "
              f"I2C 0x{i2c_address():02X} + 0x{A6_ADDRESS:02X}; {len(errors)} errors")
    return errors, provisional


def cyd_wire_count():
    return sum(1 for a, b, _, k in wire_list() if a.startswith("A1.") or b.startswith("A1."))


# ---------------------------------------------------------------------------
# Schematic
# ---------------------------------------------------------------------------
class Drawing(lib.Drawing):
    def __init__(self, w, h):
        super().__init__(w, h, NETS, CLASSES)


def diode_h(d, x, y, label):
    """Diode pointing right, anode at x, cathode bar at x + 23."""
    d.add(f'<path d="M {x + 4} {y - 10} L {x + 4} {y + 10} L {x + 26} {y} Z" fill="#33415c"/>'
          f'<line x1="{x + 27}" y1="{y - 11}" x2="{x + 27}" y2="{y + 11}" stroke="#33415c" stroke-width="2.4"/>', 3)
    d.text(x + 16, y - 18, label, 10.5, anchor="middle", weight="bold")


def build_schematic():
    W, H = 1960, 1400
    d = Drawing(W, H)
    d.text(30, 40, "Sketch-O-Tron V2 — electrical wiring diagram (proposed)", 22, weight="bold")
    d.text(30, 62, "REQ-CHAT-20261129-001 · generated from hardware/electrical/v2/wiring.py · connections.md and pin_allocation.md come from the same data", 11.5, fill="#5a6675")
    d.text(30, 82, "The CYD is the computer, the MCP23017 (A4) the I/O hub, the motion controller (A6) times STEP/DIR. A6 needs the owner's approval before anything is bought or wired.",
           11.5, weight="bold", fill="#a37a00")

    rail_y = 150
    trunk_x = 1730
    # --- power input: J1 -> F1 -> S1 -> +12 V rail -------------------------------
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
    d.text(302, rail_y - 26, "S1 power", 11, anchor="middle", weight="bold")
    warn(d, 345, rail_y - 30)
    d.wire("+12V", [(328, rail_y), (trunk_x, rail_y)])
    d.text(560, rail_y - 10, "+12 V switched rail (TB1): motor power and the LM2596 only", 12, weight="bold", fill="#b00020")
    d.wire("GND", [(140, 196), (160, 196), (160, 206)])
    ground(d, 160, 206)

    # --- LM2596 + D1 -> CYD, D2 -> A6 ----------------------------------------------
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
    diode_h(d, 664, 290, "D1 1N5819")
    d.wire("+5V_CYD", [(691, 290), (740, 290), (740, 410), (790, 410)])
    d.wire("+5V_CYD", [(740, 410), (740, 1040), (900, 1040)])
    d.dot(740, 410, "+5V_CYD")
    d.text(746, 340, "+5 V", 11, weight="bold", fill="#e03131")
    d.text(746, 354, "(4.7 V", 9.5, fill="#e03131")
    d.text(746, 366, "after D1)", 9.5, fill="#e03131")
    d.wire("GND", [(620, 325), (646, 325), (646, 334)])
    ground(d, 646, 334)
    diode_h(d, 900, 1040, "D2 1N5819")
    d.wire("+5V_MC", [(927, 1040), (1150, 1040), (1150, 940), (1170, 940)])
    d.text(960, 1060, "+5 V to A6 VSYS (about 4.3 V)", 10, fill="#e03131", weight="bold")

    # --- CYD ------------------------------------------------------------------------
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
    d.text(cx0 + 10, 600, "Connectors only.", 12, weight="bold", fill="#2b8a3e")
    d.text(cx0 + 10, 616, "Nothing is soldered to the board.", 10.5, fill="#2b8a3e")
    d.text(cx0 + 10, 690, "On-board only, untouched by V2:", 10, weight="bold", fill="#5a6675")
    for i, s in enumerate(["RGB LED IO4 IO16 IO17 · speaker IO26", "display IO2 12 13 14 15, backlight IO27", "touch IO25 32 33 36 39",
                           "microSD IO5 18 19 23", "light sensor IO34, BOOT IO0, flash IO6-11"]):
        d.text(cx0 + 10, 706 + 15 * i, s, 9.5, fill="#5a6675", family="mono")
    d.wire("GND", [(cx1, 474), (1098, 474), (1098, 482)])
    ground(d, 1098, 482)
    d.wire("+3V3", [(cx1, 560), (1110, 560), (1110, 546)])
    port(d, 1110, 546, "+3V3 → TB3")

    # --- MCP23017 ---------------------------------------------------------------------
    mx0, mx1, my0, my1 = 1200, 1300, 190, 520
    box(d, mx0, my0, mx1, my1, "A4", "MCP23017", f"I2C 0x{i2c_address():02X}")
    lp = {"VCC": 258, "GND": 280, "RESET": 310, "A0": 346, "A1": 362, "A2": 378, "SDA": 402, "SCL": 426, "INTA": 450, "INTB": 470}
    for name, y in lp.items():
        pin(d, mx0, y, "L", name, 0 if name not in ("INTA", "INTB") else 14, nc=name in ("INTA", "INTB"))
    d.wire("I2C_SDA", [(cx1, 402), (mx0, 402)])
    d.wire("I2C_SCL", [(cx1, 426), (mx0, 426)])
    d.text(1172, 398, "SDA", 10, weight="bold", fill="#1c64d6")
    d.text(1172, 422, "SCL", 10, weight="bold", fill="#1c64d6")
    resistor_v(d, 1118, 402, 350, "R1", "", "I2C_SDA", "+3V3")
    d.dot(1118, 402, "I2C_SDA")
    port(d, 1118, 350, "+3V3")
    resistor_v(d, 1160, 426, 350, "R2", "", "I2C_SCL", "+3V3")
    d.dot(1160, 426, "I2C_SCL")
    port(d, 1160, 350, "+3V3")
    # VCC (with C3), GND, RESET, address pins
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
    for name, y in rp.items():
        nc = name.startswith("GPB")
        pin(d, mx1, y, "R", name, 12 if nc else 0, nc=nc)
    for i, s in enumerate(["Expander A4 (the I/O hub):", "GPA0 X ENABLE, GPA1-3 X MS1-3 · GPA4 Y ENABLE, GPA5-7 Y MS1-3",
                           "GPB0-3 reserved inputs: X / Y limit, STOP, aux button (none fitted in V2)", "GPB4-6 spare inputs, GPB7 spare output (output only)",
                           "A0-A2 to GND: I2C address 0x20 · INTA/INTB not wired: inputs are polled", "C3 100 nF at the module · R4 10k RESET pull-up",
                           "R1, R2 4.7k: fit only without pull-ups on the module"]):
        d.text(770, 846 + 15 * i, s, 10, fill="#a37a00" if i == 6 else "#5a6675", weight="bold" if i == 0 else "normal", italic=i == 6)

    # --- the motion controller A6 ---------------------------------------------------
    ax0, ax1, ay0, ay1 = 1170, 1300, 806, 1012
    box(d, ax0, ay0, ax1, ay1, "A6", "Pico", "motion controller", provisional=True)
    for name, y in (("6 GP4", 850), ("7 GP5", 874), ("8 GND", 898), ("39 VSYS", 940)):
        pin(d, ax0, y, "L", name, 0)
    for name, y in (("GP10 14", 862), ("GP11 15", 890), ("GP12 16", 918), ("GP13 17", 946)):
        pin(d, ax1, y, "R", name, 0)
    d.text(ax0 + 8, ay1 - 40, f"I2C target 0x{A6_ADDRESS:02X}", 10, fill="#5a6675")
    d.text(ax0 + 8, ay1 - 25, "PROPOSED", 10, weight="bold", fill="#a37a00")
    d.text(ax0 + 8, ay1 - 11, "other pins: free", 9.5, fill="#5a6675")
    d.wire("I2C_SDA", [(1146, 402), (1146, 850), (ax0, 850)])
    d.dot(1146, 402, "I2C_SDA")
    d.wire("I2C_SCL", [(1132, 426), (1132, 874), (ax0, 874)])
    d.dot(1132, 426, "I2C_SCL")
    d.wire("GND", [(ax0, 898), (1156, 898), (1156, 904)])
    ground(d, 1156, 904)

    # --- A4988 drivers -------------------------------------------------------------------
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

    # expander port A: X nibble to A2, Y nibble to A3 (nested, no crossings between them)
    for i, (net, pinname) in enumerate((("X_EN", "ENABLE"), ("X_MS1", "MS1"), ("X_MS2", "MS2"), ("X_MS3", "MS3"))):
        x = 1434 - 14 * i
        d.wire(net, [(mx1, rp[f"GPA{i}"]), (x, rp[f"GPA{i}"]), (x, ly_x[pinname]), (1500, ly_x[pinname])])
    for i, (net, pinname) in enumerate((("Y_EN", "ENABLE"), ("Y_MS1", "MS1"), ("Y_MS2", "MS2"), ("Y_MS3", "MS3"))):
        x = 1378 - 14 * i
        d.wire(net, [(mx1, rp[f"GPA{i + 4}"]), (x, rp[f"GPA{i + 4}"]), (x, ly_y[pinname]), (1500, ly_y[pinname])])
    resistor_v(d, 1470, ly_x["ENABLE"], ly_x["ENABLE"] - 62, "R3", "4.7k", "X_EN", "+3V3")
    d.dot(1470, ly_x["ENABLE"], "X_EN")
    port(d, 1470, ly_x["ENABLE"] - 62, "+3V3")
    resistor_v(d, 1470, ly_y["ENABLE"], ly_y["ENABLE"] - 54, "R5", "4.7k", "Y_EN", "+3V3")
    d.dot(1470, ly_y["ENABLE"], "Y_EN")
    port(d, 1470, ly_y["ENABLE"] - 54, "+3V3")
    # motion controller: STEP/DIR to both drivers
    d.wire("STEP_X", [(ax1, 862), (1310, 862), (1310, ly_x["STEP"]), (1500, ly_x["STEP"])])
    d.wire("DIR_X", [(ax1, 890), (1322, 890), (1322, ly_x["DIR"]), (1500, ly_x["DIR"])])
    d.wire("STEP_Y", [(ax1, 918), (1500, 918)])
    d.wire("DIR_Y", [(ax1, 946), (1500, 946)])
    for (x, y, s, c) in ((1390, ly_x["STEP"] - 4, "STEP_X", "#2b8a3e"), (1390, ly_x["DIR"] - 4, "DIR_X", "#7048e8"),
                         (1390, 914, "STEP_Y", "#2b8a3e"), (1390, 942, "DIR_Y", "#7048e8")):
        d.text(x, y, s, 10, weight="bold", fill=c)
    return d


def legend_and_insets(d):
    x0, y0 = 30, 1110
    d.add(f'<rect x="{x0}" y="{y0}" width="560" height="270" rx="6" fill="#ffffff" stroke="#ced4da"/>', 1)
    d.text(x0 + 12, y0 + 22, "Legend", 13, weight="bold")
    rows = [("12V", "+12 V rail, 20-22 AWG"), ("5V", "+5 V to the CYD and A6, 22 AWG"), ("3V3", "+3.3 V logic (all '+3V3' ports are one net)"),
            ("GND", "ground (all ground symbols are one net)"), ("I2C", "I2C SDA / SCL, keep under 30 cm in all"), ("EN", "ENABLE, active low, pulled up"),
            ("STEP", "STEP (motion controller A6)"), ("DIR", "DIR (motion controller A6)"), ("MS", "MS1-MS3 step size (expander)"),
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
    d.text(x0 + 14, y + 56, "C3: 100 nF across the expander's VCC and GND, at the module", 10.5)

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
    notes = ["The I2C cable carries its own ground: A4 GND to the CYD's P3-4, A6 GND (pin 8) to A4 GND.",
             "A0-A2 jumpered to A4 GND. C1/C2 sit on their own driver's VMOT and GND (motor) pins, not here.",
             "A6 is powered from the CYD's 5 V input through D2; its own 3V3 pin stays unconnected."]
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
    d.text(x0 + 12, y0 + 22, "Sketch-O-Tron V2 · wiring", 13, weight="bold")
    lines = [REVISION,
             "Needs the owner's approval: A6, the motion controller (one more part).",
             "! = check on your part before power:",
             "  J1 polarity · S1 DC rating · motor ratings (current limit)",
             "  IO21: free it in the firmware first (it drives a 2nd backlight)",
             "  module pull-ups and C3 · ENABLE reads high before the firmware runs",
             "CYD: connectors only (P1, P3, CN1); LED and speaker untouched.",
             "Logic 3.3 V: A4988 VDD and MCP23017 on the CYD's +3V3.",
             "Never plug or unplug a motor while its driver is powered.",
             "V1 for comparison: hardware/electrical/ (unchanged)."]
    for i, s in enumerate(lines):
        d.text(x0 + 12, y0 + 46 + 22 * i, s, 10.5, fill="#a37a00" if i in (1, 2) else "#1b2430")


def schematic_svg():
    d = build_schematic()
    legend_and_insets(d)
    return d.svg()


# ---------------------------------------------------------------------------
# Physical layout (plan view of the body's centre section, from the CAD values; as V1)
# ---------------------------------------------------------------------------
def layout_svg():
    # CAD (hardware/cad/config.scad, clearance report): centre section 142.4 x 56 mm inside, 34.7 mm under the board;
    # front wall inside at Y -59, rear wall inside at Y -3; jack X +30, switch X -30; cable ports in each pocket wall.
    s = 4.4
    ox, oy = 560, 92

    def X(x): return ox + x * s

    def Y(y): return oy - y * s
    out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1120 640" width="1120" height="640">',
           '<rect width="1120" height="640" fill="#ffffff"/>',
           '<text x="20" y="30" font-family="DejaVu Sans, Arial" font-size="18" font-weight="bold" fill="#1b2430">V2: suggested layout in the body (plan view, from above, CYD removed)</text>',
           '<text x="20" y="50" font-family="DejaVu Sans, Arial" font-size="11" fill="#5a6675">Centre section 142 x 56 mm inside, 34 mm high under the CYD. A4 sits under the CYD\'s P3 and CN1 connectors, A6 along the rear wall. "check" = not measured.</text>']

    def rect(x0, y0, x1, y1, fill, stroke, label="", sub="", dash=False):
        dd = ' stroke-dasharray="6 4"' if dash else ""
        out.append(f'<rect x="{X(x0)}" y="{Y(y1)}" width="{(x1 - x0) * s}" height="{(y1 - y0) * s}" rx="4" fill="{fill}" stroke="{stroke}" stroke-width="1.6"{dd}/>')
        if label:
            out.append(f'<text x="{X((x0 + x1) / 2)}" y="{Y((y0 + y1) / 2) - (2 if sub else -4)}" font-family="DejaVu Sans, Arial" font-size="11" font-weight="bold" text-anchor="middle" fill="#1b2430">{html.escape(label)}</text>')
        if sub:
            out.append(f'<text x="{X((x0 + x1) / 2)}" y="{Y((y0 + y1) / 2) + 12}" font-family="DejaVu Sans, Arial" font-size="9.5" text-anchor="middle" fill="#5a6675">{html.escape(sub)}</text>')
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
    rect(41, -33, 50, -28.5, "#fff5f5", "#e03131", "D1 D2")
    # A4 under the CYD's P3/CN1 connectors (short I2C and 3.3 V), A6 flat along the rear wall
    rect(-22, -50, -5, -35, "#e7f5ff", "#1c64d6", "A4", "size: check")
    rect(-36, -33, -26, -27.5, "#fff5f5", "#ff7b7b", "TB3")
    rect(-49, -24, 2, -3, "#f3f0ff", "#7048e8", "A6 Pico (proposed)", "51 x 21, flat")

    def route(pts, color, w=3, dash=False):
        dd = ' stroke-dasharray="7 5"' if dash else ""
        pp = " ".join(f"{X(x)},{Y(y)}" for x, y in pts)
        out.append(f'<polyline points="{pp}" fill="none" stroke="{color}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round" opacity="0.9"{dd}/>')
    route([(30, -34), (30, -31.7), (20, -31.7)], "#b00020")                    # J1 -> F1
    route([(12, -31.7), (-30, -31.7), (-30, -34)], "#b00020")                  # F1 -> S1
    route([(-26, -34), (-26, -36), (0, -36), (0, -38)], "#b00020")             # S1 -> TB1
    route([(2, -38), (2, -27.5), (-51.8, -27.5)], "#b00020")                   # TB1 -> A2 VMOT
    route([(8, -38), (8, -27.5), (51.8, -27.5)], "#b00020")                    # TB1 -> A3 VMOT
    route([(10, -27.5), (10, -25)], "#b00020")                                 # TB1 -> A5 IN
    route([(-67, -40), (-72.4, -40), (-72.4, -53)], "#c2255c")                 # motor 1 leads -> port
    route([(67, -40), (72.4, -40), (72.4, -53)], "#c2255c")                    # motor 2 leads -> port
    route([(45.5, -25), (45.5, -28.5)], "#e03131", 2.5)                        # A5 -> D1/D2
    route([(41, -31.5), (39, -31.5), (39, -32)], "#e03131", 2.5)               # D1 -> P1 (on the CYD above)
    route([(41, -29.5), (38, -29.5), (38, -28.8), (4, -28.8), (4, -14), (2, -14)], "#e03131", 2, True)   # D2 -> A6 VSYS
    route([(-22, -54.5), (-22, -50)], "#1c64d6", 2.5)                          # P3 -> A4 (I2C + GND)
    route([(-13.5, -35), (-13.5, -24)], "#1c64d6", 2.5)                        # A4 -> A6 (I2C + GND)
    route([(-11, -54.5), (-11, -52), (-31, -52), (-31, -33)], "#ff7b7b", 2)    # CN1 -> TB3
    route([(-31, -27.5), (-31, -26), (-18, -26), (-18, -35)], "#ff7b7b", 2)    # TB3 -> A4 VCC (and the drivers' VDD)
    route([(-49, -14), (-58, -14), (-58, -25.7)], "#2b8a3e", 2)                # A6 -> A2 STEP/DIR + GND
    route([(2, -20), (5, -20), (5, -24.6), (58, -24.6), (58, -25.7)], "#2b8a3e", 2)   # A6 -> A3 STEP/DIR + GND
    route([(-22, -42), (-40, -42), (-40, -25.2), (-62, -25.2), (-62, -25.7)], "#e67700", 2)   # A4 -> A2 EN, MS
    route([(-5, -42), (-2, -42), (-2, -26), (63, -26), (63, -25.7)], "#e67700", 2)            # A4 -> A3 EN, MS
    rect(-43, -59.6, 43, -9.6, "none", "#1c64d6", dash=True)
    rect(-26, -58.5, -18, -54.5, "#dbe4ff", "#1c64d6")
    rect(-15, -58.5, -7, -54.5, "#dbe4ff", "#1c64d6")
    rect(37, -40, 41, -32, "#dbe4ff", "#1c64d6")
    for (x, y, lab, anchor) in ((-22, -60.6, "P3", "middle"), (-11, -60.6, "CN1", "middle"), (42, -36, "P1", "start")):
        out.append(f'<text x="{X(x)}" y="{Y(y) + 4}" font-family="DejaVu Sans, Arial" font-size="9.5" font-weight="bold" text-anchor="{anchor}" fill="#1c64d6">{lab}</text>')
    lx, ly = 60, 420
    leg = [("#b00020", "12 V: low, on the base plate"), ("#e03131", "5 V: LM2596 to D1 (CYD P1) and D2 (A6 VSYS, dashed)"),
           ("#c2255c", "motor leads, through the cable ports (red)"), ("#1c64d6", "I2C: P3 to A4, A4 to A6 (SDA, SCL, GND together)"),
           ("#2b8a3e", "STEP/DIR + GND, A6 to each driver"), ("#e67700", "ENABLE, MS1-3, A4 to each driver"),
           ("#ff7b7b", "+3.3 V: CN1 to TB3, TB3 to A4 and the drivers' VDD"), ("#7048e8", "A6 Pico, 51 x 21 mm, flat along the rear wall")]
    out.append(f'<rect x="{lx - 14}" y="{ly - 22}" width="1010" height="118" rx="6" fill="#fff" stroke="#ced4da"/>')
    for i, (c, t) in enumerate(leg):
        col, row = divmod(i, 4)
        x, y = lx + col * 500, ly + 22 * row
        out.append(f'<line x1="{x}" y1="{y}" x2="{x + 30}" y2="{y}" stroke="{c}" stroke-width="3"/>')
        out.append(f'<text x="{x + 38}" y="{y + 4}" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#1b2430">{html.escape(t)}</text>')
    out.append('<text x="20" y="560" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#5a6675">Power wires run low on the base plate, logic wires high just under the board: where they overlap in this plan they are 20-30 mm apart in height; cross at right angles.</text>')
    out.append('<text x="20" y="578" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#5a6675">Unlike V1 nothing runs to the RGB LED or the speaker: the CYD has three cables (P1 power, P3 I2C, CN1 3.3 V), all on its connectors.</text>')
    out.append('<text x="20" y="596" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#a37a00">Positions are a suggestion: check the size of A4\'s module and the place of the Pico against the CAD before building. No printed part changes with V2.</text>')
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
            s = HUBNAME.get(other, other.replace(".", " "))
            ends.append(s + {"lead": " (its lead)", "jumper": " (jumper)"}.get(kind, ""))
    for a, b, _ in INTERNAL:
        if p in (a, b):
            ends.append(f"{(b if p == a else a).replace('.', ' ')} (on the board)")
    return n["name"], ", ".join(ends)


def connections_md():
    errors, _ = check(verbose=False)
    wires = wire_list()
    L = ["# Sketch-O-Tron V2 — connection tables (proposed)", "",
         "Generated by `python3 hardware/electrical/v2/wiring.py build` from the same data as `wiring_diagram.svg`; do not edit. "
         "The architecture, procedures and safety notes are in `README.md`, the pin audit and the V1/V2 comparison in `pin_allocation.md`. "
         "Status **provisional** = check on your part first. A6 (the motion controller) is a proposal that needs the owner's approval.", "",
         f"Check: {len(NETS)} nets, every pin of every component connected or listed as free; {len(errors)} errors.", ""]
    # ---- CYD
    L += ["## A. CYD (A1) connections", "",
          f"{cyd_wire_count()} wires, all on the board's connectors; 2 signal lines (I2C). Nothing is soldered to the board.", ""]
    purpose = {"P1-1 VIN": "5 V supply in (through D1)", "P1-4 GND": "supply return to the ground star", "P3-1 IO21": "I2C data",
               "P3-2 IO22": "I2C clock", "P3-4 GND": "ground of the I2C cable", "CN1-1 3V3": "3.3 V out: the logic rail of the expander and the drivers"}
    rows = []
    for p in COMPONENTS["A1"]["pins"]:
        net, to = peers(f"A1.{p}", wires)
        if net == "—":
            continue
        conn = p.split("-")[0]
        affected = {"P3-1 IO21": "none expected: the backlight is on IO27 on this board, IO21 is not checked yet, and the firmware must stop driving it (provisional)",
                    "P1-1 VIN": "no: the board's own 5 V input", "CN1-1 3V3": "no: about 20 mA more from the board's 3.3 V regulator"}.get(p, "no")
        rows.append([p, to, net, purpose.get(p, ""), f"connector {conn} (4-pin 1.25 mm cable)", affected])
    L.append(md_table(["CYD pin", "Goes to", "Net", "Purpose", "Connection", "On-board hardware affected"], rows))
    L += ["", "GPIOs:", ""]
    L.append(md_table(["GPIO", "Where", "Signal", "Goes to", "Direction", "Status"],
                      [[f"IO{g['gpio']}", g["where"], g["signal"], g["dest"], g["dir"], g["status"] + (f": {g['prereq']}" if g["prereq"] else "")] for g in GPIO]))
    L += ["", "Left free on purpose:", ""]
    L += [f"* {p.split('.', 1)[1]}: {r}" for p, r in UNCONNECTED.items() if p.startswith("A1.")]
    # ---- MCP23017
    c = COMPONENTS["A4"]
    L += ["", "## B. A4: MCP23017 expander (the I/O hub)", "", f"{c['part']}. {c['note']}", "",
          f"* **I2C address 0x{i2c_address():02X}**: address bits 0100 A2 A1 A0 (datasheet), A0 = A1 = A2 = GND.",
          "* **Supply 3.3 V** (VCC from TB3, the CYD's regulator): the bus pull-ups then go to 3.3 V, which every device on the bus tolerates.",
          "* **Decoupling**: C3 100 nF across VCC and GND at the module (datasheet), unless the module already has one next to the chip.",
          "* **Pull-ups**: SDA and SCL need one pull-up each to 3.3 V. If the module has them (measure SDA-VCC and SCL-VCC on the unpowered module: a few kOhm), leave R1/R2 out; if not, fit 4.7 kOhm. The ESP32's and the Pico's internal pull-ups are not relied on.",
          "* **RESET** is biased by R4 10 kOhm to 3.3 V (datasheet). It is not driven: a CYD restart does not reset the expander, so the firmware sets the drivers off first after every start.",
          "* **INTA / INTB** are not wired: no input is fitted in V2 and fitted inputs would be polled. P3-3 (IO35, input only) stays reserved for INTA.",
          "* **GPA7 and GPB7 are outputs only** (datasheet revision D onward): GPA7 drives Y MS3, GPB7 is a spare output.",
          "* **At power-on** every pin is an input (IODIR = 0xFF, GPPU = 0, OLAT = 0): R3 and R5 hold both ENABLE lines high (outputs off) and the A4988's pull-downs give full step.",
          "* **Firmware start sequence**: write OLATA with both ENABLE bits high (and the step size), then IODIRA = 0x00, then IODIRB = 0x7F (GPB7 output). Never set IODIRA first: OLAT = 0 would switch both drivers on.", ""]
    L.append(md_table(["GPIO", "Direction", "Signal", "Destination", "Active", "Pull-up / pull-down", "State at reset", "Firmware function", "Fitted"],
                      [[e["pin"], e["dir"], e["signal"], e["dest"], e["active"], e["pull"], e["reset"], e["fw"], "yes" if e["implemented"] else "reserved"] for e in EXPANDER_IO]))
    L += ["", "Every pin:", ""]
    rows = []
    for p in c["pins"]:
        net, to = peers(f"A4.{p}", wires)
        rows.append([p, net, to or "—"])
    L.append(md_table(["Pin", "Net", "Connects to"], rows))
    # ---- A6
    c = COMPONENTS["A6"]
    L += ["", "## C. A6: motion controller (proposed)", "", f"{c['part']}. {c['note']}", "",
          f"* **I2C target at 0x{A6_ADDRESS:02X}** on GP4 (SDA) and GP5 (SCL), the RP2040's I2C0; outside the expander's 0x20-0x27.",
          "* **Supply**: VSYS (pin 39) from the CYD's 5 V input through D2, about 4.3 V (VSYS takes 1.8-5.5 V). Its 3V3 output (pin 36) is never joined to the CYD's +3V3.",
          "* **Ground**: pin 8, in the I2C cable to the expander's GND.",
          "* **Outputs** at 3.3 V into the A4988 inputs (VDD 3.3 V: high threshold 2.31 V). At reset the RP2040's pins are inputs; the drivers are off then anyway (ENABLE high).",
          "* **Program it over its own USB with the machine switched off**, or with the I2C cable unplugged.", ""]
    L.append(md_table(["Pin", "Signal", "Direction", "Goes to", "Firmware function"],
                      [[e["pin"], e["signal"], e["dir"], peers(e["pin"], wires)[1], e["fw"]] for e in A6_IO]
                      + [[pico("VSYS"), "+5V_MC", "power in", peers(pico("VSYS"), wires)[1], "supply"],
                         ["A6.8 GND", "GND", "—", peers("A6.8 GND", wires)[1], "ground"]]))
    L += ["", "The other pins are free:", ""]
    L += [f"* {p.split('.', 1)[1]}: {r}" for p, r in UNCONNECTED.items() if p.startswith("A6.")]
    # ---- drivers
    for ref, cap, axis, rref, gp in (("A2", "C1", "X", "R3", ("GPA0", "GPA1", "GPA2", "GPA3")), ("A3", "C2", "Y", "R5", ("GPA4", "GPA5", "GPA6", "GPA7"))):
        c = COMPONENTS[ref]
        L += ["", f"## {'D' if ref == 'A2' else 'E'}. {ref}: {c['name']}", "", f"{c['part']}. {c['note']}", ""]
        st = next(e["pin"] for e in A6_IO if e["signal"] == f"STEP_{axis}")
        dr = next(e["pin"] for e in A6_IO if e["signal"] == f"DIR_{axis}")
        src = {"ENABLE": (f"A4 {gp[0]} (expander)", "3.3 V logic, active low", f"low = outputs on; {rref} pulls it high (off) until the firmware enables"),
               "MS1": (f"A4 {gp[1]}", "3.3 V logic", "step size (internal 100 kOhm pull-down: full step)"),
               "MS2": (f"A4 {gp[2]}", "3.3 V logic", "step size (internal 50 kOhm pull-down)"),
               "MS3": (f"A4 {gp[3]}", "3.3 V logic", "step size (internal 100 kOhm pull-down)"),
               "RESET": ("jumper to SLEEP", "+3.3 V", "high: normal operation (Pololu: RESET floats, link it to SLEEP)"),
               "SLEEP": ("TB3 (+3.3 V)", "+3.3 V", "high: awake"),
               "STEP": (f"A6 {st.split('.', 1)[1]} (motion controller)", "3.3 V logic", "one microstep per rising edge (at least 1 us high and 1 us low, datasheet)"),
               "DIR": (f"A6 {dr.split('.', 1)[1]}", "3.3 V logic", "direction (set at least 200 ns before the step edge, datasheet)"),
               "VMOT": ("TB1 (+12 V)", "12 V", f"motor supply; {cap} (100 uF) across VMOT and GND (motor) at the module"),
               "GND (motor)": ("TB2", "0 V", f"motor supply return; {cap} − here"),
               "2B": ("motor", "coil", ""), "2A": ("motor", "coil", ""), "1A": ("motor", "coil", ""), "1B": ("motor", "coil", ""),
               "VDD": ("TB3 (+3.3 V from the CYD)", "3.3 V", "logic supply: sets the logic levels to 3.3 V"),
               "GND (logic)": ("TB2", "0 V", "logic return")}
        rows = []
        for i, p in enumerate(c["pins"]):
            net, to = peers(f"{ref}.{p}", wires)
            s, lvl, why = src[p]
            rows.append([i + 1 if i < 8 else 16 - (i - 8), p, s, net, lvl, to or "—", why])
        L.append(md_table(["Pin", "Name", "Signal source", "Net", "Level", "Connects to", "Purpose"], rows))
    L += ["", "Pin numbers: 1-8 down the signal side (ENABLE ... DIR), 16-9 down the power side (VMOT ... GND), as on the Pololu carrier.", ""]
    # ---- power
    L += ["## F. Power distribution", ""]
    L.append(md_table(["Rail", "Source", "Destination", "Voltage", "Current (estimate)", "Wire", "Protection"], [
        ["+12 V in", "J1 centre pin (adapter)", "F1 → S1", "12 V", "up to about 1.5 A with both motors at 1 A/phase", "20 AWG (0.5 mm²)", "F1 T2A slow-blow; supply at least 2 A"],
        ["+12 V switched", "S1 → TB1", "A2 VMOT, A3 VMOT (C1, C2), A5 IN+", "12 V", "per driver about 0.3-0.7 A average at 1 A/phase; the LM2596 about 0.3 A", "20-22 AWG", "F1; S1 rated 2 A DC or more"],
        ["+5 V (CYD)", "A5 OUT+ (set 5.0 V) → D1", "A1 P1-1 VIN", "about 4.7 V after D1", "CYD up to about 0.5 A (backlight, Wi-Fi peaks; not measured)", "22 AWG", "D1 blocks back-feed from the CYD's USB; F1 upstream"],
        ["+5 V (A6)", "+5 V (CYD) → D2", "A6 VSYS", "about 4.3 V after D2", "tens of mA (estimate)", "24-26 AWG", "D2 blocks back-feed from the Pico's USB"],
        ["+3.3 V", "A1 CN1-1 (the CYD's AMS1117)", "TB3 → A4 VCC (R1-R5, C3 on the module), A2/A3 VDD, A2/A3 SLEEP (RESET jumpered)", "3.3 V", "about 20 mA (A4988 IDD up to 8 mA each, datasheet)", "24-26 AWG", "the CYD's regulator; nothing else feeds this rail"],
        ["GND", "J1 sleeve", "TB2 star: J1 −, A5 IN− and OUT−, A2/A3 GND (motor) and GND (logic), A1 P1-4; A4 GND through P3-4 in the I2C cable, A6 GND to A4 GND", "0 V", "returns of the above", "as the supply it returns", "—"],
        ["Motor coils", "A2/A3 1A 1B 2A 2B", "M1, M2", "chopped 12 V", "up to the current limit per coil (set with VREF)", "22 AWG, twisted per coil pair", "current limit on each driver; never unplug while powered"],
    ]))
    L += ["", "Current figures are estimates: the motors' ratings are not known yet. Size the supply for 12 V, at least 2 A.", "",
          "## G. Wire list", "", "One row per wire to cut (and per part lead or jumper to place). Colours are a suggestion. Twist each motor coil pair, and the 12 V wires with their ground returns.", ""]
    colour = {"12VIN": "red", "12V": "red", "5V": "red/white", "3V3": "orange", "GND": "black", "I2C": "blue / blue-white",
              "STEP": "green", "DIR": "violet", "EN": "yellow", "MS": "brown", "COILA": "motor's own", "COILB": "motor's own", "RST": "orange"}
    heavy = {"12VIN": "20 AWG", "12V": "20-22 AWG", "5V": "22 AWG", "COILA": "22 AWG", "COILB": "22 AWG"}
    logic_gnd = {"A2.GND (logic)", "A3.GND (logic)", "A4.GND", "A4.A0", "A4.A1", "A4.A2", "A6.8 GND"}
    rows = []
    for i, (a, b, name, kind) in enumerate(wires, 1):
        cls = net_of(a)["cls"]
        if kind == "lead":
            gauge, col = "the part's own lead", ""
        elif cls == "GND":
            gauge, col = ("24-26 AWG" if a in logic_gnd else "20-22 AWG"), "black"
        elif name == "+5V_MC":
            gauge, col = "24-26 AWG", "red/white"
        else:
            gauge, col = heavy.get(cls, "24-26 AWG"), colour.get(cls, "")
        where = {"lead": "at the module", "jumper": "short jumper on the module"}.get(kind, "")
        rows.append([f"W{i:02d}", a.replace(".", " "), HUBNAME.get(b, b.replace(".", " ")), name, gauge, col, where])
    L.append(md_table(["Wire", "From", "To", "Net", "Gauge", "Colour", "Where"], rows))
    L += ["", "## H. Every component", ""]
    L.append(md_table(["Ref", "Part", "What", "Note", "Status"],
                      [[r, c["part"], c["name"], c["note"], "provisional" if c.get("provisional") else "confirmed"] for r, c in COMPONENTS.items()]))
    L.append("")
    return "\n".join(L)


def pin_allocation_md():
    v1 = load_v1()
    used = lib.board_used_pins(BOARD_H)
    v1_gpio = {g["gpio"]: g["signal"] for g in v1.GPIO}
    v2_gpio = {g["gpio"]: g["signal"] for g in GPIO}
    L = ["# Sketch-O-Tron V2 — pin allocation, audit and V1/V2 comparison", "",
         "Generated by `python3 hardware/electrical/v2/wiring.py build` from the V2 data and, for the comparison, the V1 data in "
         "`hardware/electrical/wiring.py`; do not edit. The firmware column is read from `firmware/include/board.h`.", "",
         "## 1. Audit: every GPIO of the CYD", "",
         "Sources: the manufacturer's schematic and specification (`hardware/reference/esp32-2432s028/`), `docs/CYD_CONFIGURATION.md` "
         "(what was verified on the owner's board) and the ESP32 datasheet (strapping, flash and input-only pins).", ""]
    rows = []
    for r in CYD_AUDIT:
        n = r["gpio"]
        name = "IO6-IO11" if n == 6 else f"IO{n}"
        free, why = audit_verdict(r)
        fw = ", ".join(used.get(n, [])) or "—"
        boot = "strapping: level at reset selects the boot mode" if "strap" in r["flags"] else ("flash" if n == 6 else r.get("boot", "safe"))
        step = "no" if (not free or why == "input only" or n in v2_gpio) else "yes"
        if n in v2_gpio:
            step = "no: used by the I2C bus"
        rows.append([name, r["board"], r["reach"], "yes" if "input" in r["flags"] else "no", boot, fw,
                     v1_gpio.get(n, "—"), v2_gpio.get(n, "—"), why, step])
    L.append(md_table(["GPIO", "On the board", "Reachable at", "Input only", "Boot / reset", "Firmware (board.h)", "V1", "V2", "External wiring", "Free for STEP/DIR"], rows))
    L += ["", "**Result.** The connectors reach IO21, IO22 and IO35 (P3) and IO27 and IO22 (CN1). IO35 is input only and IO27 is this board's "
          "backlight, so the only pins able to drive an output are **IO21 and IO22**, and the I2C bus needs both. **No CYD pin is left for STEP or DIR** "
          "without using the RGB LED, the speaker, the microSD slot or the serial console (`wiring.py check` fails if the audit ever shows a spare output). "
          "V2 therefore takes STEP and DIR from a motion controller on the same I2C bus (A6, proposed; `README.md` section 3).", "",
          "## 2. CYD pins: V1 against V2", ""]
    v1_unc = {p.split(".", 1)[1]: r for p, r in v1.UNCONNECTED.items() if p.startswith("A1.")}
    v2_unc = {p.split(".", 1)[1]: r for p, r in UNCONNECTED.items() if p.startswith("A1.")}
    rows = []
    for p in v1.COMPONENTS["A1"]["pins"]:
        n1 = v1.net_of(f"A1.{p}")
        a1 = n1["name"] if n1 else "free"
        n2 = net_of(f"A1.{p}") if p in COMPONENTS["A1"]["pins"] else None
        a2 = n2["name"] if n2 else ("free" if p in v2_unc else "not used: no wire to this pin")
        reason = {
            "P1-1 VIN": "unchanged: 5 V in through D1",
            "P1-4 GND": "unchanged: supply return to the star",
            "P3-1 IO21": "unchanged: I2C data (still provisional: the firmware must stop driving it as a backlight)",
            "P3-2 IO22": "unchanged: I2C clock",
            "P3-3 IO35": "V1 wired the expander's interrupt; V2 has no fitted input and polls, so the wire is dropped (kept in reserve)",
            "P3-4 GND": "unchanged: ground of the I2C cable",
            "CN1-1 3V3": "unchanged: the logic rail",
            "IO4": "V2 keeps the RGB LED: STEP_X moves to the motion controller (A6 GP10)",
            "IO16": "V2 keeps the RGB LED: DIR_X moves to A6 GP11",
            "IO17": "V2 keeps the RGB LED: STEP_Y moves to A6 GP12",
            "IO26": "V2 keeps the speaker: DIR_Y moves to A6 GP13",
        }.get(p, "unchanged: " + v2_unc.get(p, v1_unc.get(p, "")))
        where = "connector" if re.match(r"(P1|P3|CN1)-", p) else "soldered to the board"
        rows.append([p, where, a1, a2, reason])
    L.append(md_table(["CYD pin", "Connection", "V1", "V2", "Reason"], rows))
    v1_wires = sum(1 for a, b, _, k in v1.wire_list() if a.startswith("A1.") or b.startswith("A1."))
    v1_sig = len(v1.GPIO)
    L += ["", f"**CYD external connections:** V1 {v1_wires} wires ({v1_sig} signal lines, 4 of them soldered to the LED and speaker); "
          f"V2 {cyd_wire_count()} wires ({len(GPIO)} signal lines, the I2C bus), all on connectors, none soldered.", "",
          "## 3. Signals: V1 against V2", ""]
    rows = [
        ["STEP_X / DIR_X", "CYD IO4 / IO16 (soldered to the RGB LED)", "A6 GP10 / GP11 (motion controller)", "the CYD has no free output; the expander is too slow and jittery for steps"],
        ["STEP_Y / DIR_Y", "CYD IO17 (LED) / IO26 (speaker)", "A6 GP12 / GP13", "as above"],
        ["ENABLE", "one line for both drivers: expander GPA0, R3 10 k", "one per driver: GPA0 (X, R3 4.7 k), GPA4 (Y, R5 4.7 k)",
         "one axis can be released alone (turn a knob by hand) and a faulty driver can be switched off alone; the expander has the pins; 4.7 k because the carrier's ENABLE pull-down is not known"],
        ["MS1-MS3", "shared: GPA1-GPA3 to both drivers", "per driver: X GPA1-3, Y GPA5-7", "the firmware has separate steps-per-unit for X and Y; per-driver lines cost no extra wire (6 point-to-point wires instead of 3 lines with 3 jumpers) and keep the two drivers independent"],
        ["Expander interrupt", "INTA to CYD IO35", "not wired (inputs polled)", "no input is fitted; a CYD connection needs a reason"],
        ["Reserved inputs", "GPB0-GPB3 (limits, STOP, aux), GPB4-GPB7 spare", "GPB0-GPB3 (same), GPB4-GPB6 spare inputs, GPB7 spare output",
         "the current MCP23017 datasheet (revision D) allows GPA7 and GPB7 only as outputs; V1 listed GPB7 as a spare input"],
        ["Expander decoupling", "not drawn", "C3 100 nF at the module", "datasheet bypass capacitor"],
        ["Logic and motor supplies", "unchanged", "unchanged, plus D2 to A6 VSYS", "A6 needs 5 V; D2 keeps its USB from feeding the machine"],
    ]
    L.append(md_table(["Signal", "V1", "V2", "Why"], rows))
    L += ["", "## 4. MCP23017 GPIO assignment", ""]
    L.append(md_table(["GPIO", "Direction", "Active", "Pull-up / pull-down", "State at reset", "Connected to", "Firmware function", "Fitted"],
                      [[e["pin"], e["dir"], e["active"], e["pull"], e["reset"], e["dest"], e["fw"], "yes" if e["implemented"] else "reserved"] for e in EXPANDER_IO]))
    L += ["", "## 5. Motion controller (A6) pins", ""]
    L.append(md_table(["Pin", "Signal", "Direction", "Firmware function"], [[e["pin"].split(".", 1)[1], e["signal"], e["dir"], e["fw"]] for e in A6_IO]))
    L += ["", "## 6. Firmware agreement", "",
          "* `firmware/include/board.h` assigns the display, touch, microSD and backlight pins listed in section 1 and **no motor, expander or I2C pin**: "
          "the firmware drives nothing of this plan yet (SOT-ELEC-007). `wiring.py check` fails if board.h gains such a pin without this plan.",
          "* The only overlap is **IO21**: on the resistive board the firmware drives it as a second backlight (`SOT_TFT_BACKLIGHT`). "
          "It must stop before IO21 is wired as SDA (follow-up REQ-AUTO-20261128-001).",
          "* No motor-driver or MCP23017 code exists in the firmware; `core/hal/hal.h` `IStepperDriver` is the interface a V2 driver implements "
          "(README section 6).", ""]
    return "\n".join(L)


def _net(name):
    return next(n for n in NETS if n["name"] == name)


def _move(pin_name, src, dst):
    _net(src)["members"].remove(pin_name)
    _net(dst)["members"].append(pin_name)


# Each mutation breaks one rule of the architecture; check() must reject every one.
MUTATIONS = [
    ("STEP through the expander", lambda: (_net("STEP_X")["members"].remove(pico("GP10")), _net("STEP_X")["members"].append("A4.GPB0"),
                                           UNCONNECTED.pop("A4.GPB0"), UNCONNECTED.__setitem__(pico("GP10"), "spare"))),
    ("a soldered LED tap on the CYD", lambda: (COMPONENTS["A1"]["pins"].append("IO4"), _net("DIR_X")["members"].append("A1.IO4"))),
    ("GPB7 used as an input", lambda: next(e for e in EXPANDER_IO if e["pin"] == "GPB7").__setitem__("dir", "in")),
    ("the Pico's 3V3 output on the logic rail", lambda: (_net("+3V3")["members"].append(pico("3V3(OUT)")), UNCONNECTED.pop(pico("3V3(OUT)")))),
    ("Y ENABLE without its pull-up", lambda: (_net("Y_EN")["members"].remove("R5.2"), _net("+3V3")["members"].append("R5.2"),
                                              OWN_WIRES.__setitem__("Y_EN", [("A4.GPA4", "A3.ENABLE")]))),
    ("C3 away from the expander", lambda: LANDING.__setitem__("C3.1", None)),
    ("the backlight pin marked free", lambda: next(r for r in CYD_AUDIT if r["gpio"] == 27).__setitem__("flags", set())),
    ("A6 inside the expander's address range", lambda: globals().__setitem__("A6_ADDRESS", 0x21)),
    ("one ENABLE line for both drivers", lambda: (_move("A3.ENABLE", "Y_EN", "X_EN"))),
    ("a wire missing from the wire list", lambda: OWN_WIRES.__setitem__("I2C_SDA", [("A1.P3-1 IO21", "A4.SDA"), ("R1.2", "A4.SDA")])),
]


def selftest():
    """Apply each mutation to a copy of the data and require check() to fail; restore afterwards."""
    import copy
    names = ("COMPONENTS", "NETS", "UNCONNECTED", "LANDING", "OWN_WIRES", "GPIO", "EXPANDER_IO", "CYD_AUDIT", "A6_IO", "A6_ADDRESS")
    failures = []
    for label, mutate in MUTATIONS:
        saved = {n: copy.deepcopy(globals()[n]) for n in names}
        try:
            mutate()
            errs, _ = check(verbose=False)
        except Exception as e:      # a rule that crashes instead of reporting also fails the self-test
            errs = None
            failures.append(f"{label}: check() raised {e!r}")
        finally:
            g = globals()
            for n in names:
                if isinstance(g[n], dict):
                    g[n].clear()
                    g[n].update(saved[n])
                elif isinstance(g[n], list):
                    g[n][:] = saved[n]
                else:
                    g[n] = saved[n]
        if errs is not None and not errs:
            failures.append(f"{label}: check() accepted it")
    return failures


GENERATED = {"wiring_diagram.svg": schematic_svg, "layout.svg": layout_svg, "connections.md": connections_md, "pin_allocation.md": pin_allocation_md}


def generated_errors():
    """The committed outputs must be exactly what the source generates."""
    errs = []
    for name, fn in GENERATED.items():
        f = HERE / name
        if not f.exists():
            errs.append(f"{name} is missing: run build")
        elif f.read_text() != fn():
            errs.append(f"{name} is out of date with wiring.py: run build")
    for png in ("wiring_diagram.png", "layout.png"):
        if not (HERE / png).exists():
            errs.append(f"{png} is missing: run build (needs a headless browser)")
    return errs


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
        print("wrote hardware/electrical/v2/" + ", ".join(GENERATED))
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
        if gen or st or check(verbose=False)[0]:
            sys.exit(1)


if __name__ == "__main__":
    main()
