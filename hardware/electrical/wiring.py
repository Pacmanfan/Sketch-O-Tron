#!/usr/bin/env python3
"""Sketch-O-Tron V1 electrical wiring reference (REQ-CHAT-20261128-002, SOT-ELEC-001..006).

One data model holds every component, pin and connection. The schematic
(wiring_diagram.svg), the connection tables (connections.md) and the
physical layout (layout.svg) are generated from it, so they cannot disagree,
and `check` validates it against the board's own wiring in
firmware/include/board.h and against the datasheet rules.

    python3 hardware/electrical/wiring.py check   # validate; exit 1 on any error
    python3 hardware/electrical/wiring.py build   # check, then write the SVGs, connections.md (and PNGs with a headless browser)

Standard library only.
"""
import html
import re
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
BOARD_H = ROOT / "firmware/include/board.h"

# ---------------------------------------------------------------------------
# Components. Pins are listed in the module's own order.
# status: confirmed (from the owner's inventory and a datasheet or the board
# schematic) or provisional (must be checked on the actual part, see note).
# ---------------------------------------------------------------------------
COMPONENTS = {
    "J1": dict(name="12 V DC barrel jack", part="panel jack, 11 mm hole (owner)", pins=["+", "-"],
               note="Centre pin = +12 V is assumed (the usual 'centre positive' adapter). Check the symbol on the power supply and measure before connecting anything.", provisional=True),
    "F1": dict(name="Input fuse", part="T2A slow-blow, 5 x 20 mm in an inline holder", pins=["1", "2"],
               note="Protects the wiring; sized for about 1.5 A of load (estimate, see power table)."),
    "S1": dict(name="Master power switch", part="push-on/push-off, 12.5 mm hole (owner)", pins=["1", "2"],
               note="Switches +12 V after the fuse. Its DC current rating is not known: it must be rated for at least 2 A at 12 V DC.", provisional=True),
    "A5": dict(name="LM2596 buck converter module", part="LM2596 adjustable module", pins=["IN+", "IN-", "OUT+", "OUT-"],
               note="Input up to 40 V, 3 A (TI LM2596 datasheet). Set the output to 5.0 V with nothing connected to it."),
    "D1": dict(name="Back-feed diode", part="1N5819 Schottky, 1 A 40 V", pins=["A", "K"],
               note="Stops the CYD's USB 5 V from feeding back into the LM2596 when USB is plugged in with the 12 V switched off."),
    "A1": dict(name="ESP32-2432S028R (CYD)", part="resistive-touch CYD, development board (backlight on IO27)",
               pins=["P1-1 VIN", "P1-2 TX", "P1-3 RX", "P1-4 GND", "P3-1 IO21", "P3-2 IO22", "P3-3 IO35", "P3-4 GND",
                     "CN1-1 3V3", "CN1-2 IO27", "CN1-3", "CN1-4 GND", "IO4", "IO16", "IO17", "IO26"],
               note="Connectors per the manufacturer's schematic (P1 power/serial, P3 'extended IO', CN1). IO4, IO16, IO17 and IO26 are not on a connector: a wire is soldered to each (see GPIO table)."),
    "A2": dict(name="A4988 driver #1 (motor 1, X, left knob)", part="A4988 carrier (Pololu pin-out)",
               pins=["ENABLE", "MS1", "MS2", "MS3", "RESET", "SLEEP", "STEP", "DIR", "VMOT", "GND (motor)", "2B", "2A", "1A", "1B", "VDD", "GND (logic)"],
               note="Pin order of the Pololu carrier and the common clones; check the silkscreen of your modules."),
    "A3": dict(name="A4988 driver #2 (motor 2, Y, right knob)", part="A4988 carrier (Pololu pin-out)",
               pins=["ENABLE", "MS1", "MS2", "MS3", "RESET", "SLEEP", "STEP", "DIR", "VMOT", "GND (motor)", "2B", "2A", "1A", "1B", "VDD", "GND (logic)"],
               note="As A2."),
    "A4": dict(name="MCP23017 I2C expander module", part="MCP23017 breakout",
               pins=["VCC", "GND", "SCL", "SDA", "RESET", "A0", "A1", "A2", "INTA", "INTB"] + [f"GPA{i}" for i in range(8)] + [f"GPB{i}" for i in range(8)],
               note="Breakout boards differ: some have pull-ups on SDA/SCL and RESET, some have address jumpers. Check yours (see the MCP23017 table)."),
    "M1": dict(name="Stepper motor 1 (X)", part="bipolar stepper, 4 wires (owner)", pins=["coil A", "coil A'", "coil B", "coil B'"],
               note="Rated current and coil resistance are not known yet: read the label or datasheet; they set the current limit.", provisional=True),
    "M2": dict(name="Stepper motor 2 (Y)", part="bipolar stepper, 4 wires (owner)", pins=["coil A", "coil A'", "coil B", "coil B'"],
               note="As M1.", provisional=True),
    "C1": dict(name="VMOT bulk capacitor, driver #1", part="100 uF 35 V electrolytic", pins=["+", "-"],
               note="Pololu: at least 47 uF across VMOT and GND, close to the board; the Allegro application circuit shows 100 uF."),
    "C2": dict(name="VMOT bulk capacitor, driver #2", part="100 uF 35 V electrolytic", pins=["+", "-"], note="As C1."),
    "R1": dict(name="I2C SDA pull-up", part="4.7 kOhm", pins=["1", "2"], note="Fit only if the MCP23017 module has no SDA pull-up.", provisional=True),
    "R2": dict(name="I2C SCL pull-up", part="4.7 kOhm", pins=["1", "2"], note="Fit only if the MCP23017 module has no SCL pull-up.", provisional=True),
    "R3": dict(name="ENABLE pull-up (drivers off until the firmware enables them)", part="10 kOhm", pins=["1", "2"],
               note="Holds both ENABLE inputs high (outputs off) while the CYD boots and before the expander is set up."),
    "R4": dict(name="MCP23017 RESET pull-up", part="10 kOhm", pins=["1", "2"], note="The datasheet: RESET must be externally biased. Not needed if the module already pulls it up."),
    "TB1": dict(name="+12 V distribution", part="terminal strip or lever connectors", pins=["IN", "OUT1", "OUT2", "OUT3"], note=""),
    "TB2": dict(name="Ground star point", part="ground bus: 8-way terminal strip, or two linked 5-way lever connectors", pins=["1", "2", "3", "4", "5", "6", "7", "8"], note="The one point where the ground returns meet."),
    "TB3": dict(name="+3.3 V distribution", part="small terminal strip or a soldered bus on perfboard", pins=["IN", "1", "2", "3", "4", "5", "6"], note="Fed from the CYD's CN1-1 (its 3.3 V regulator)."),
}

# Rails and signal classes: colour (SVG), width, description.
CLASSES = {
    "12V": ("#b00020", 4.0, "+12 V (motor and input power)"),
    "12VIN": ("#b00020", 4.0, "+12 V before the switch"),
    "5V": ("#e03131", 3.0, "+5 V (CYD supply)"),
    "3V3": ("#ff7b7b", 2.4, "+3.3 V (logic supply)"),
    "GND": ("#111111", 2.4, "ground"),
    "I2C": ("#1c64d6", 2.0, "I2C (SDA, SCL)"),
    "INT": ("#0b8f8f", 2.0, "expander interrupt"),
    "STEP": ("#2b8a3e", 2.0, "STEP"),
    "DIR": ("#7048e8", 2.0, "DIR"),
    "EN": ("#e67700", 2.0, "ENABLE (active low)"),
    "MS": ("#8d5524", 2.0, "MS1-MS3 (step size)"),
    "TIE": ("#ff7b7b", 2.0, "RESET-SLEEP tie (+3.3 V)"),
    "COILA": ("#c2255c", 2.6, "motor coil A pair"),
    "COILB": ("#5c7c0d", 2.6, "motor coil B pair"),
    "RST": ("#ff7b7b", 2.0, "expander RESET (pulled up)"),
}

# ---------------------------------------------------------------------------
# Nets: every connection. A pin is "REF.PIN".
# ---------------------------------------------------------------------------
NETS = [
    dict(name="+12V_IN", cls="12VIN", members=["J1.+", "F1.1"], note="jack centre pin to fuse"),
    dict(name="+12V_FUSED", cls="12VIN", members=["F1.2", "S1.1"], note="fuse to switch"),
    dict(name="+12V", cls="12V", members=["S1.2", "TB1.IN", "TB1.OUT1", "TB1.OUT2", "TB1.OUT3", "A2.VMOT", "A3.VMOT", "C1.+", "C2.+", "A5.IN+"],
         note="switched 12 V rail"),
    dict(name="+5V_LM", cls="5V", members=["A5.OUT+", "D1.A"], note="LM2596 output, set to 5.0 V"),
    dict(name="+5V_CYD", cls="5V", members=["D1.K", "A1.P1-1 VIN"], note="about 4.7 V after the Schottky, the same as the CYD gets from USB through its own Schottky"),
    dict(name="+3V3", cls="3V3", members=["A1.CN1-1 3V3", "TB3.IN", "TB3.1", "TB3.2", "TB3.3", "TB3.4", "TB3.5", "TB3.6",
                                          "A4.VCC", "A2.VDD", "A3.VDD", "A2.RESET", "A2.SLEEP", "A3.RESET", "A3.SLEEP",
                                          "R1.1", "R2.1", "R3.1", "R4.1"],
         note="from the CYD's 3.3 V regulator (CN1-1); also holds each driver's RESET and SLEEP high (RESET linked to SLEEP on the module): normal operation"),
    dict(name="GND", cls="GND", members=["J1.-", "TB2.1", "TB2.2", "TB2.3", "TB2.4", "TB2.5", "TB2.6", "TB2.7", "TB2.8", "A5.IN-", "A5.OUT-",
                                         "A2.GND (motor)", "A3.GND (motor)", "C1.-", "C2.-", "A1.P1-4 GND", "A1.P3-4 GND",
                                         "A4.GND", "A2.GND (logic)", "A3.GND (logic)", "A4.A0", "A4.A1", "A4.A2"],
         note="one ground; returns meet at TB2"),
    dict(name="I2C_SDA", cls="I2C", members=["A1.P3-1 IO21", "A4.SDA", "R1.2"], note=""),
    dict(name="I2C_SCL", cls="I2C", members=["A1.P3-2 IO22", "A4.SCL", "R2.2"], note=""),
    dict(name="EXP_INT", cls="INT", members=["A4.INTA", "A1.P3-3 IO35"], note="INTA, push-pull active low, ports mirrored"),
    dict(name="EXP_RESET", cls="RST", members=["A4.RESET", "R4.2"], note="pulled up to +3.3 V"),
    dict(name="STEP_X", cls="STEP", members=["A1.IO4", "A2.STEP"], note=""),
    dict(name="DIR_X", cls="DIR", members=["A1.IO16", "A2.DIR"], note=""),
    dict(name="STEP_Y", cls="STEP", members=["A1.IO17", "A3.STEP"], note=""),
    dict(name="DIR_Y", cls="DIR", members=["A1.IO26", "A3.DIR"], note=""),
    dict(name="ENABLE", cls="EN", members=["A4.GPA0", "A2.ENABLE", "A3.ENABLE", "R3.2"],
         note="both drivers' ENABLE on one line (active low), pulled up by R3: outputs off until the firmware drives GPA0 low"),
    dict(name="MS1", cls="MS", members=["A4.GPA1", "A2.MS1", "A3.MS1"], note="shared by both drivers"),
    dict(name="MS2", cls="MS", members=["A4.GPA2", "A2.MS2", "A3.MS2"], note="shared"),
    dict(name="MS3", cls="MS", members=["A4.GPA3", "A2.MS3", "A3.MS3"], note="shared"),
    dict(name="M1_COIL_A", cls="COILA", members=["A2.1A", "M1.coil A"], note=""),
    dict(name="M1_COIL_A'", cls="COILA", members=["A2.1B", "M1.coil A'"], note=""),
    dict(name="M1_COIL_B", cls="COILB", members=["A2.2A", "M1.coil B"], note=""),
    dict(name="M1_COIL_B'", cls="COILB", members=["A2.2B", "M1.coil B'"], note=""),
    dict(name="M2_COIL_A", cls="COILA", members=["A3.1A", "M2.coil A"], note=""),
    dict(name="M2_COIL_A'", cls="COILA", members=["A3.1B", "M2.coil A'"], note=""),
    dict(name="M2_COIL_B", cls="COILB", members=["A3.2A", "M2.coil B"], note=""),
    dict(name="M2_COIL_B'", cls="COILB", members=["A3.2B", "M2.coil B'"], note=""),
]

# Pins deliberately left free, and why. Everything else must be in a net.
UNCONNECTED = {
    "A1.P1-2 TX": "serial console and programming (UART0, IO1): keep free",
    "A1.P1-3 RX": "serial console and programming (UART0, IO3): keep free",
    "A1.CN1-2 IO27": "the backlight on this board (verified: the picture appears with IO27 high): do not connect",
    "A1.CN1-3": "IO22 per the community pin table, unconnected on the manufacturer's schematic; IO22 is already used on P3: leave free",
    "A1.CN1-4 GND": "ground; the CYD is already grounded through P1-4 (to TB2) and P3-4 (to the expander): a third ground wire would only make a loop",
    "A4.INTB": "not needed: IOCON.MIRROR = 1 puts both ports' interrupts on INTA",
    "A4.GPA4": "spare output (future: status LED, buzzer)",
    "A4.GPA5": "spare output",
    "A4.GPA6": "spare output",
    "A4.GPA7": "spare output",
    "A4.GPB0": "reserved input: X end-stop / limit switch (not fitted in V1); switch to GND, internal pull-up",
    "A4.GPB1": "reserved input: Y end-stop / limit switch (not fitted in V1)",
    "A4.GPB2": "reserved input: STOP push-button (not fitted in V1)",
    "A4.GPB3": "reserved input: auxiliary push-button (not fitted in V1)",
    "A4.GPB4": "spare input",
    "A4.GPB5": "spare input",
    "A4.GPB6": "spare input",
    "A4.GPB7": "spare input",
}

# ---------------------------------------------------------------------------
# Physical wiring (the wire list). A net with a terminal block (TBn) is wired
# as a star: one wire from each pin to the block, except the pins in LANDING,
# whose wire goes to the pin named there (at the module itself), and the pins
# mapped to None, which are only the far end of another wire. Nets without a
# block are wired as listed in OWN_WIRES, else pin to pin in member order.
# check() proves that the wires of each net join all of its pins.
# ---------------------------------------------------------------------------
LANDING = {
    "C1.+": "A2.VMOT", "C1.-": "A2.GND (motor)",          # bulk capacitor right at its driver (Pololu)
    "C2.+": "A3.VMOT", "C2.-": "A3.GND (motor)",
    "A2.RESET": "A2.SLEEP", "A3.RESET": "A3.SLEEP",       # RESET linked to SLEEP on the module (Pololu)
    "R1.1": "A4.VCC", "R2.1": "A4.VCC", "R3.1": "A4.VCC", "R4.1": "A4.VCC",   # pull-ups sit on the expander
    "A4.GND": "A1.P3-4 GND", "A1.P3-4 GND": None,          # expander ground rides in the P3 cable
    "A4.A0": "A4.GND", "A4.A1": "A4.GND", "A4.A2": "A4.GND",                  # address pins jumpered to GND
}
OWN_WIRES = {
    "I2C_SDA": [("A1.P3-1 IO21", "A4.SDA"), ("R1.2", "A4.SDA")],
    "I2C_SCL": [("A1.P3-2 IO22", "A4.SCL"), ("R2.2", "A4.SCL")],
    "EXP_RESET": [("R4.2", "A4.RESET")],
    "ENABLE": [("A4.GPA0", "A2.ENABLE"), ("A2.ENABLE", "A3.ENABLE"), ("R3.2", "A4.GPA0")],
}
# Connections made inside a board, which the wire list relies on.
INTERNAL = [("A1.P1-4 GND", "A1.P3-4 GND", "both are the CYD's ground (manufacturer schematic)")]


def wire_list():
    """[(from, to, net, kind)]: kind 'wire', 'lead' (a part's own lead, at the module) or 'jumper' (on one module)."""
    out = []
    for net in NETS:
        ms = net["members"]
        hub = next((m.split(".")[0] for m in ms if m.startswith("TB")), None)
        if hub:
            for m in ms:
                if m.startswith(hub + "."):
                    continue
                dest = LANDING.get(m, hub)
                if dest is None:
                    continue
                kind = "lead" if m[0] in "CR" and m[1].isdigit() else ("jumper" if dest != hub and dest.split(".")[0] == m.split(".")[0] else "wire")
                out.append((m, dest, net["name"], kind))
        else:
            pairs = OWN_WIRES.get(net["name"]) or list(zip(ms, ms[1:]))
            for a, b in pairs:
                kind = "lead" if a[0] in "CR" and a[1].isdigit() else "wire"
                out.append((a, b, net["name"], kind))
    return out


def wiring_errors():
    errors = []
    wires = wire_list()
    for net in NETS:
        ms = set(net["members"])
        hub = next((m.split(".")[0] for m in ms if m.startswith("TB")), None)
        nodes = {hub if (hub and m.startswith(hub + ".")) else m for m in ms}
        parent = {n: n for n in nodes}
        def find(x):
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x
        for a, b, name, _ in wires:
            if name != net["name"]:
                continue
            for e in (a, b):
                if e not in nodes:
                    errors.append(f"wire {a} - {b}: {e} is not a pin of net {name}")
            if a in nodes and b in nodes:
                parent[find(a)] = find(b)
        for a, b, _ in INTERNAL:
            if a in nodes and b in nodes:
                parent[find(a)] = find(b)
        roots = {find(n) for n in nodes}
        if len(roots) > 1:
            errors.append(f"net {net['name']}: its wires leave {len(roots)} separate groups")
    for p in list(LANDING) + [p for ws in OWN_WIRES.values() for w in ws for p in w]:
        if net_of(p) is None:
            errors.append(f"wiring data names {p}, which is in no net")
    return errors


# The expander pins with a function (the table in connections.md).
EXPANDER_IO = [
    ("GPA0", "out", "ENABLE, both drivers (active low)", "low = outputs on; R3 keeps them off until the firmware sets GPA0 low"),
    ("GPA1", "out", "MS1, both drivers", "step size (power-on: input, the A4988 pull-down gives full step)"),
    ("GPA2", "out", "MS2, both drivers", "step size"),
    ("GPA3", "out", "MS3, both drivers", "step size"),
    ("GPA4", "out", "spare", "future: status LED, buzzer"),
    ("GPA5", "out", "spare", ""),
    ("GPA6", "out", "spare", ""),
    ("GPA7", "out", "spare", ""),
    ("GPB0", "in", "X end-stop (reserved)", "not fitted in V1; switch to GND, internal pull-up, interrupt on change"),
    ("GPB1", "in", "Y end-stop (reserved)", "not fitted in V1"),
    ("GPB2", "in", "STOP button (reserved)", "not fitted in V1"),
    ("GPB3", "in", "auxiliary button (reserved)", "not fitted in V1"),
    ("GPB4", "in", "spare", ""), ("GPB5", "in", "spare", ""), ("GPB6", "in", "spare", ""), ("GPB7", "in", "spare", ""),
]

# The ESP32 GPIOs this wiring uses.
GPIO = [
    dict(gpio=21, where="P3-1 (connector)", signal="I2C_SDA", dest="A4 SDA", dir="open-drain", status="provisional",
         prereq="IO21 is the backlight on the manufacturer's schematic revision; on this board the backlight is IO27, so IO21 should be free, but that is not checked. The firmware drives IO21 as a second backlight pin today (board.h SOT_TFT_BACKLIGHT): it must stop before anything is connected. Check: with the board unpowered, IO21 (P3-1) must show no low resistance to GND or 3.3 V."),
    dict(gpio=22, where="P3-2 (connector)", signal="I2C_SCL", dest="A4 SCL", dir="open-drain", status="confirmed", prereq=""),
    dict(gpio=35, where="P3-3 (connector)", signal="EXP_INT", dest="A4 INTA", dir="input", status="confirmed",
         prereq="input only, no internal pull-up: the INTA output must stay push-pull (IOCON.ODR = 0, the power-on default)"),
    dict(gpio=4, where="solder: cathode of the RGB LED's red element (or WROOM pin 26)", signal="STEP_X", dest="A2 STEP", dir="output", status="provisional",
         prereq="not on a connector. The LED (anode to 3.3 V through 1 kOhm) may stay: it glows on step pulses. Check continuity to the module pin before soldering"),
    dict(gpio=16, where="solder: cathode of the RGB LED's green element (or WROOM pin 27)", signal="DIR_X", dest="A2 DIR", dir="output", status="provisional",
         prereq="as IO4"),
    dict(gpio=17, where="solder: cathode of the RGB LED's blue element (or WROOM pin 28)", signal="STEP_Y", dest="A3 STEP", dir="output", status="provisional",
         prereq="as IO4"),
    dict(gpio=26, where="solder: ESP32 side of R4 (4.7 kOhm) at the speaker amplifier (or WROOM pin 11)", signal="DIR_Y", dest="A3 DIR", dir="output", status="provisional",
         prereq="not on a connector. Behind R4 the speaker filter is AC-coupled (no DC load); the amplifier will hum on direction changes only if a speaker is fitted. Check continuity to the module pin"),
]

# The board's own facts that are not in board.h (docs/CYD_CONFIGURATION.md, manufacturer schematic).
BOARD_FIXED = {
    0: "BOOT button (strapping)", 1: "UART0 TX (serial console)", 3: "UART0 RX (serial console)",
    2: "TFT DC (strapping)", 5: "SD CS (strapping)", 12: "TFT MISO (strapping)", 15: "TFT CS (strapping)",
    26: "speaker amplifier input (unused by the firmware)", 34: "light sensor (input only)",
    4: "RGB LED red (unused by the firmware)", 16: "RGB LED green (unused)", 17: "RGB LED blue (unused)",
    27: "backlight on this board (verified)",
}
STRAPPING = {0, 2, 5, 12, 15}
FLASH = {6, 7, 8, 9, 10, 11}
INPUT_ONLY = {34, 35, 36, 39}
UART0 = {1, 3}
SOLDER_TAP = {4, 16, 17, 26}     # board peripherals reached by soldering; must be provisional

# Electrical facts used by the checks (sources in README.md).
A4988 = dict(vmot=(8, 35), vdd=(3.0, 5.5), vih_frac=0.7, vil_frac=0.3, bulk_min_uf=47)
MCP = dict(vdd=(1.8, 5.5), addr_base=0x20, i2c_400k_min_vdd=2.7)
RAILS = {"+12V": 12.0, "+12V_IN": 12.0, "+12V_FUSED": 12.0, "+5V_LM": 5.0, "+5V_CYD": 4.7, "+3V3": 3.3, "EXP_RESET": 3.3}


def pin_index():
    idx = {}
    for ref, c in COMPONENTS.items():
        for p in c["pins"]:
            idx[f"{ref}.{p}"] = None
    return idx


def board_used_pins():
    """GPIOs the firmware's board.h assigns to the board's own functions."""
    used = {}
    for m in re.finditer(r"#define\s+(SOT_\w+)\s+(-?\d+)\b", BOARD_H.read_text()):
        name, val = m.group(1), int(m.group(2))
        if 0 <= val <= 39 and re.search(r"TFT_(SCK|MOSI|MISO|CS|DC|BACKLIGHT2?)|TOUCH_(SCK|MOSI|MISO|CS|IRQ|SDA|SCL|RST|INT)|SD_(CS|SCK|MISO|MOSI)|CAP_TFT_BACKLIGHT", name):
            used.setdefault(val, []).append(name)
    return used


def net_of(pin):
    for n in NETS:
        if pin in n["members"]:
            return n
    return None


def check(verbose=True):
    errors, provisional = [], []
    idx = pin_index()
    # every net member is a real pin, and in one net only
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
    # every pin accounted for
    for p in idx:
        if p not in seen and p not in UNCONNECTED:
            errors.append(f"pin {p} is neither connected nor listed as deliberately free")
    # GPIO assignments against the board
    used = board_used_pins()
    for g in GPIO:
        n, label = g["gpio"], f"IO{g['gpio']} ({g['signal']})"
        pin = next((m for net in NETS for m in net["members"] if m.startswith("A1.") and re.search(rf"\bIO{n}\b", m)), None)
        if pin is None or net_of(pin)["name"] != g["signal"]:
            errors.append(f"{label}: the GPIO table and the nets disagree")
        if n in FLASH:
            errors.append(f"{label}: IO{n} is connected to the module's flash")
        if n in STRAPPING:
            errors.append(f"{label}: IO{n} is a strapping pin")
        if n in UART0:
            errors.append(f"{label}: IO{n} is the serial console")
        if n in INPUT_ONLY and g["dir"] != "input":
            errors.append(f"{label}: IO{n} is input only but is used as {g['dir']}")
        if n == 27:
            errors.append(f"{label}: IO27 is this board's backlight")
        if n in used and not (g["status"] == "provisional" and g["prereq"]):
            errors.append(f"{label}: board.h uses IO{n} for {', '.join(used[n])}")
        if n in SOLDER_TAP and g["status"] != "provisional":
            errors.append(f"{label}: IO{n} is reached by soldering to the board and must be marked provisional")
        if g["status"] == "provisional":
            provisional.append(f"IO{n} {g['signal']}: {g['prereq']}")
    assigned = [g["gpio"] for g in GPIO]
    if len(assigned) != len(set(assigned)):
        errors.append("a GPIO is assigned twice")
    # STEP pulses come from ESP32 pins, never from the expander
    for sig in ("STEP_X", "STEP_Y", "DIR_X", "DIR_Y"):
        members = next(n for n in NETS if n["name"] == sig)["members"]
        if not any(m.startswith("A1.") for m in members) or any(m.startswith("A4.") for m in members):
            errors.append(f"{sig} must come from an ESP32 GPIO, not from the expander")
    # A4988 rules
    for ref, cap in (("A2", "C1"), ("A3", "C2")):
        if not A4988["vmot"][0] <= RAILS["+12V"] <= A4988["vmot"][1] or net_of(f"{ref}.VMOT")["name"] != "+12V":
            errors.append(f"{ref}: VMOT must be on the 12 V rail, within {A4988['vmot']} V")
        vdd_net = net_of(f"{ref}.VDD")["name"]
        vdd = RAILS.get(vdd_net, 0)
        if not A4988["vdd"][0] <= vdd <= A4988["vdd"][1]:
            errors.append(f"{ref}: VDD {vdd} V outside {A4988['vdd']}")
        if A4988["vih_frac"] * vdd > 3.3 * 0.9:
            errors.append(f"{ref}: with VDD {vdd} V the logic high threshold {A4988['vih_frac'] * vdd:.2f} V is above what a 3.3 V GPIO gives")
        tie = net_of(f"{ref}.RESET")
        if tie is None or f"{ref}.SLEEP" not in tie["members"] or RAILS.get(tie["name"]) != 3.3:
            errors.append(f"{ref}: RESET and SLEEP must be tied together to the logic supply")
        if net_of(f"{cap}.+")["name"] != "+12V" or net_of(f"{cap}.-")["name"] != "GND":
            errors.append(f"{cap}: bulk capacitor must sit across +12 V and GND")
        if int(re.match(r"(\d+)", COMPONENTS[cap]["part"]).group(1)) < A4988["bulk_min_uf"]:
            errors.append(f"{cap}: less than {A4988['bulk_min_uf']} uF")
        for g in ("GND (motor)", "GND (logic)"):
            if net_of(f"{ref}.{g}")["name"] != "GND":
                errors.append(f"{ref}.{g} not on GND")
        en = net_of(f"{ref}.ENABLE")
        if not any(m.startswith("R3.") for m in en["members"]):
            errors.append(f"{ref}: ENABLE needs the pull-up that keeps the outputs off at power-up")
        if not any(m.startswith("A4.") for m in en["members"]):
            errors.append(f"{ref}: ENABLE must be driven by the expander")
    # MCP23017 rules
    vcc = RAILS.get(net_of("A4.VCC")["name"], 0)
    if not MCP["vdd"][0] <= vcc <= MCP["vdd"][1]:
        errors.append(f"A4: VCC {vcc} V outside {MCP['vdd']}")
    if vcc > 3.3:
        errors.append("A4: VCC above 3.3 V would put more than 3.3 V on the ESP32's I2C pins through the pull-ups")
    for a in ("A0", "A1", "A2"):
        if net_of(f"A4.{a}") is None:
            errors.append(f"A4.{a} must be biased (datasheet)")
    if net_of("A4.RESET") is None:
        errors.append("A4.RESET must be biased (datasheet)")
    # the wire list joins every net, and each bulk capacitor sits at its own driver
    errors += wiring_errors()
    for ref, cap in (("A2", "C1"), ("A3", "C2")):
        if LANDING.get(f"{cap}.+") != f"{ref}.VMOT" or LANDING.get(f"{cap}.-") != f"{ref}.GND (motor)":
            errors.append(f"{cap} must be wired across {ref}'s own VMOT and GND pins, not at a terminal block")
    # nothing above 5 V on logic parts
    for n in NETS:
        if RAILS.get(n["name"], 0) > 5.5:
            for m in n["members"]:
                ref = m.split(".")[0]
                if ref in ("A1", "A4") or m.endswith(".VDD"):
                    errors.append(f"{m}: 12 V would reach a logic part")
    if verbose:
        for e in errors:
            print("ERROR", e)
        print(f"wiring check: {len(NETS)} nets, {len(idx)} pins ({len(UNCONNECTED)} deliberately free), "
              f"{len(GPIO)} GPIOs ({len(provisional)} provisional), I2C address 0x{i2c_address():02X}; "
              f"{len(errors)} errors")
    return errors, provisional


def i2c_address():
    bits = {a: 0 if net_of(f"A4.{a}")["name"] == "GND" else 1 for a in ("A0", "A1", "A2")}
    return MCP["addr_base"] | (bits["A2"] << 2) | (bits["A1"] << 1) | bits["A0"]


# ---------------------------------------------------------------------------
# Schematic drawing
# ---------------------------------------------------------------------------
class Drawing:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.items = []          # (z, svg)
        self.wires = []          # (net, cls, [(x, y), ...])
        self.dots = []
        self.labels = []

    def add(self, s, z=1):
        self.items.append((z, s))

    def text(self, x, y, s, size=12, anchor="start", weight="normal", fill="#1b2430", family="sans", z=5, italic=False):
        fam = "'DejaVu Sans Mono', monospace" if family == "mono" else "'DejaVu Sans', Arial, sans-serif"
        st = ' font-style="italic"' if italic else ""
        self.add(f'<text x="{x}" y="{y}" font-family="{fam}" font-size="{size}" text-anchor="{anchor}" font-weight="{weight}" fill="{fill}"{st}>{html.escape(s)}</text>', z)

    def wire(self, net, pts):
        cls = next(n["cls"] for n in NETS if n["name"] == net)
        self.wires.append((net, cls, pts))

    def dot(self, x, y, net):
        cls = next(n["cls"] for n in NETS if n["name"] == net)
        self.dots.append((x, y, CLASSES[cls][0]))

    def render_wires(self):
        segs = []
        for wi, (net, cls, pts) in enumerate(self.wires):
            for a, b in zip(pts, pts[1:]):
                segs.append((wi, net, a, b))
        for wi, (net, cls, pts) in enumerate(self.wires):
            color, width, _ = CLASSES[cls]
            d = f"M {pts[0][0]} {pts[0][1]}"
            for a, b in zip(pts, pts[1:]):
                if a[1] == b[1] and a[0] != b[0]:            # horizontal: hop over other nets' verticals
                    y = a[1]
                    lo, hi = sorted((a[0], b[0]))
                    xs = sorted({s[2][0] for s in segs if s[1] != net and s[2][0] == s[3][0] and lo + 6 < s[2][0] < hi - 6
                                 and min(s[2][1], s[3][1]) < y < max(s[2][1], s[3][1])}, reverse=a[0] > b[0])
                    for x in xs:
                        r = 5
                        if b[0] > a[0]:
                            d += f" L {x - r} {y} A {r} {r} 0 0 1 {x + r} {y}"
                        else:
                            d += f" L {x + r} {y} A {r} {r} 0 0 0 {x - r} {y}"
                d += f" L {b[0]} {b[1]}"
            self.add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round"/>', 2)
        for x, y, color in self.dots:
            self.add(f'<circle cx="{x}" cy="{y}" r="4.5" fill="{color}" stroke="#ffffff" stroke-width="1"/>', 3)

    def svg(self):
        self.render_wires()
        body = "\n".join(s for _, s in sorted(self.items, key=lambda t: t[0]))
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.w} {self.h}" width="{self.w}" height="{self.h}">\n'
                f'<rect x="0" y="0" width="{self.w}" height="{self.h}" fill="#ffffff"/>\n{body}\n</svg>\n')


def box(d, x0, y0, x1, y1, ref, title, sub="", provisional=False):
    d.add(f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="{y1 - y0}" rx="6" fill="#f6f8fb" stroke="#33415c" stroke-width="1.6"/>', 1)
    d.text(x0 + 8, y0 + 18, ref, 13, weight="bold")
    d.text(x0 + 16 + 10 * len(ref), y0 + 18, title, 12, weight="bold")
    if sub:
        d.text(x0 + 8, y0 + 33, sub, 10.5, fill="#5a6675")
    if provisional:
        warn(d, x1 - 16, y0 + 14)


def warn(d, x, y):
    d.add(f'<path d="M {x} {y - 9} L {x + 9} {y + 6} L {x - 9} {y + 6} Z" fill="#ffd43b" stroke="#a37a00" stroke-width="1.2"/>', 6)
    d.text(x, y + 4, "!", 10, anchor="middle", weight="bold", fill="#5c4400", z=7)


def pin(d, x, y, side, label, length=18, num=None, nc=False):
    """A pin stub at (x, y) on the box edge; returns the stub's outer end."""
    dx = -length if side == "L" else length
    d.add(f'<line x1="{x}" y1="{y}" x2="{x + dx}" y2="{y}" stroke="#33415c" stroke-width="1.4"/>', 1)
    tx = x + 6 if side == "L" else x - 6
    d.text(tx, y + 4, label, 11, anchor="start" if side == "L" else "end", family="mono")
    if nc:
        e = x + dx
        d.add(f'<path d="M {e - 4} {y - 4} L {e + 4} {y + 4} M {e - 4} {y + 4} L {e + 4} {y - 4}" stroke="#868e96" stroke-width="1.6"/>', 4)
    return (x + dx, y)


def ground(d, x, y):
    """Ground symbol hanging below (x, y)."""
    d.add(f'<line x1="{x}" y1="{y}" x2="{x}" y2="{y + 10}" stroke="#111" stroke-width="2.4"/>'
          f'<line x1="{x - 9}" y1="{y + 10}" x2="{x + 9}" y2="{y + 10}" stroke="#111" stroke-width="2.4"/>'
          f'<line x1="{x - 6}" y1="{y + 14}" x2="{x + 6}" y2="{y + 14}" stroke="#111" stroke-width="2.2"/>'
          f'<line x1="{x - 3}" y1="{y + 18}" x2="{x + 3}" y2="{y + 18}" stroke="#111" stroke-width="2"/>', 3)


def port(d, x, y, label, cls="3V3", up=True):
    """Power port: a short stub ending in a bar with the rail's name (all ports of one name are one net)."""
    color = CLASSES[cls][0]
    y2 = y - 14 if up else y + 14
    d.add(f'<line x1="{x}" y1="{y}" x2="{x}" y2="{y2}" stroke="{color}" stroke-width="2.4"/>'
          f'<line x1="{x - 8}" y1="{y2}" x2="{x + 8}" y2="{y2}" stroke="{color}" stroke-width="3"/>', 3)
    d.text(x, y2 - 5 if up else y2 + 13, label, 10.5, anchor="middle", weight="bold", fill="#c92a2a")


def port_left(d, x, y, label, cls="3V3"):
    """Power port drawn to the left of (x, y)."""
    color = CLASSES[cls][0]
    d.add(f'<line x1="{x}" y1="{y}" x2="{x - 12}" y2="{y}" stroke="{color}" stroke-width="2.4"/>'
          f'<line x1="{x - 12}" y1="{y - 8}" x2="{x - 12}" y2="{y + 8}" stroke="{color}" stroke-width="3"/>', 3)
    d.text(x - 16, y + 4, label, 10.5, anchor="end", weight="bold", fill="#c92a2a")


def resistor_v(d, x, y0, y1, ref, val, net_lo, net_hi):
    """Vertical resistor between y0 (bottom, net_lo) and y1 (top, net_hi)."""
    mid0, mid1 = y0 - 8, y1 + 8
    d.wire(net_lo, [(x, y0), (x, mid0)])
    d.wire(net_hi, [(x, mid1), (x, y1)])
    zig = " ".join(f"L {x + (5 if i % 2 else -5)} {mid0 - (i + 0.5) * (mid0 - mid1) / 6}" for i in range(6))
    d.add(f'<path d="M {x} {mid0} {zig} L {x} {mid1}" fill="none" stroke="#33415c" stroke-width="1.6"/>', 3)
    d.text(x - 8, (mid0 + mid1) / 2 + 4, f"{ref}", 10, anchor="end", fill="#33415c", weight="bold")
    if val:
        d.text(x - 8, (mid0 + mid1) / 2 + 16, val, 9, anchor="end", fill="#33415c")


def cap_v(d, x, y_top, y_bot, ref, val):
    """Polarized capacitor, + at the top."""
    m = (y_top + y_bot) / 2
    d.add(f'<line x1="{x - 11}" y1="{m - 4}" x2="{x + 11}" y2="{m - 4}" stroke="#33415c" stroke-width="2"/>'
          f'<path d="M {x - 11} {m + 6} Q {x} {m + 1} {x + 11} {m + 6}" fill="none" stroke="#33415c" stroke-width="2"/>', 3)
    d.text(x - 15, m - 7, "+", 11, fill="#33415c")
    d.text(x + 15, m + 2, f"{ref} {val}", 10, fill="#33415c")
    return (x, m - 4), (x, m + 4)


def build_schematic():
    W, H = 1960, 1300
    d = Drawing(W, H)
    d.text(30, 40, "Sketch-O-Tron V1 — electrical wiring diagram", 22, weight="bold")
    d.text(30, 62, "REQ-CHAT-20261128-002 · generated from hardware/electrical/wiring.py · the connection tables (connections.md) come from the same data", 11.5, fill="#5a6675")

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
    d.text(560, rail_y - 10, "+12 V switched rail (TB1)", 12, weight="bold", fill="#b00020")
    d.wire("GND", [(140, 196), (160, 196), (160, 206)])
    ground(d, 160, 206)

    # --- LM2596 + D1 ---------------------------------------------------------------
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

    # --- CYD ------------------------------------------------------------------------
    cx0, cx1, cy0, cy1 = 790, 1080, 330, 1000
    box(d, cx0, cy0, cx1, cy1, "A1", "ESP32-2432S028R (CYD)", "resistive board, backlight on IO27")
    d.text(cx0 + 10, 392, "P1 power / serial", 10.5, weight="bold", fill="#5a6675")
    pin(d, cx0, 410, "L", "P1-1 VIN", 0)
    pin(d, cx0, 436, "L", "P1-4 GND", 0)
    d.wire("GND", [(cx0, 436), (764, 436), (764, 446)])
    ground(d, 764, 446)
    pin(d, cx0, 470, "L", "P1-2 TX", 18, nc=True)
    pin(d, cx0, 492, "L", "P1-3 RX", 18, nc=True)
    d.text(cx0 + 10, 542, "TX/RX: serial console, keep free", 9.5, fill="#868e96", italic=True)
    d.text(cx1 - 8, 384, "P3 extended IO", 10.5, anchor="end", weight="bold", fill="#5a6675")
    pin(d, cx1, 402, "R", "P3-1 IO21", 0)
    warn(d, cx1 - 96, 398)
    pin(d, cx1, 426, "R", "P3-2 IO22", 0)
    pin(d, cx1, 450, "R", "P3-3 IO35", 0)
    pin(d, cx1, 474, "R", "P3-4 GND", 0)
    d.text(cx1 - 8, 506, "soldered wires (not on a connector)", 10, anchor="end", weight="bold", fill="#a37a00")
    pin(d, cx1, 526, "R", "IO4  (LED red)", 0)
    pin(d, cx1, 552, "R", "IO16 (LED green)", 0)
    warn(d, cx1 - 220, 500)
    d.text(cx1 - 8, 602, "CN1", 10.5, anchor="end", weight="bold", fill="#5a6675")
    pin(d, cx1, 620, "R", "CN1-1 3V3", 0)
    pin(d, cx1, 644, "R", "CN1-2 IO27", 18, nc=True)
    pin(d, cx1, 668, "R", "CN1-3", 18, nc=True)
    pin(d, cx1, 692, "R", "CN1-4 GND", 18, nc=True)
    d.text(cx1 - 8, 716, "IO27 = backlight on this board: leave free", 9.5, anchor="end", fill="#868e96", italic=True)
    d.text(cx1 - 8, 730, "CN1-4: the board is grounded via P1-4 and P3-4", 9.5, anchor="end", fill="#868e96", italic=True)
    d.text(cx1 - 8, 900, "soldered wires (not on a connector)", 10, anchor="end", weight="bold", fill="#a37a00")
    pin(d, cx1, 920, "R", "IO17 (LED blue)", 0)
    pin(d, cx1, 946, "R", "IO26 (speaker R4)", 0)
    warn(d, cx1 - 220, 894)
    d.text(cx0 + 10, 760, "Fixed by the board, not used here:", 10, weight="bold", fill="#5a6675")
    for i, s in enumerate(["display IO2 12 13 14 15, backlight IO27", "touch IO25 32 33 36 39", "microSD IO5 18 19 23",
                           "light sensor IO34, BOOT IO0", "flash IO6-11"]):
        d.text(cx0 + 10, 776 + 15 * i, s, 9.5, fill="#5a6675", family="mono")
    d.wire("GND", [(cx1, 474), (1098, 474), (1098, 482)])
    ground(d, 1098, 482)
    d.wire("+3V3", [(cx1, 620), (1120, 620), (1120, 606)])
    port(d, 1120, 606, "+3V3 → TB3")

    # --- MCP23017 ---------------------------------------------------------------------
    mx0, mx1, my0, my1 = 1200, 1350, 215, 500
    box(d, mx0, my0, mx1, my1, "A4", "MCP23017", f"I2C address 0x{i2c_address():02X}")
    lp = {"VCC": 258, "GND": 280, "RESET": 310, "A0": 346, "A1": 362, "A2": 378, "SDA": 402, "SCL": 426, "INTA": 450, "INTB": 470}
    for name, y in lp.items():
        pin(d, mx0, y, "L", name, 0 if name != "INTB" else 14, nc=(name == "INTB"))
    d.wire("I2C_SDA", [(cx1, 402), (mx0, 402)])
    d.wire("I2C_SCL", [(cx1, 426), (mx0, 426)])
    d.wire("EXP_INT", [(mx0, 450), (cx1, 450)])
    d.text(1172, 398, "SDA", 10, weight="bold", fill="#1c64d6")
    d.text(1172, 422, "SCL", 10, weight="bold", fill="#1c64d6")
    d.text(1172, 446, "INT", 10, weight="bold", fill="#0b8f8f")
    resistor_v(d, 1118, 402, 350, "R1", "", "I2C_SDA", "+3V3")
    d.dot(1118, 402, "I2C_SDA")
    port(d, 1118, 350, "+3V3")
    resistor_v(d, 1160, 426, 350, "R2", "", "I2C_SCL", "+3V3")
    d.dot(1160, 426, "I2C_SCL")
    port(d, 1160, 350, "+3V3")
    d.text(1094, 514, "R1, R2 4.7k: only without module pull-ups", 9.5, fill="#a37a00", italic=True)
    # VCC, GND, RESET, address pins
    d.wire("+3V3", [(mx0, 258), (1178, 258), (1178, 240)])
    port(d, 1178, 240, "+3V3")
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
        nc = name in ("GPA4", "GPA5", "GPA6", "GPA7") or name.startswith("GPB")
        pin(d, mx1, y, "R", name, 12 if nc else 0, nc=nc)
    for i, s in enumerate(["Expander A4:", "GPA0 ENABLE, GPA1-3 MS1-3 (both drivers)", "GPA4-7 spare outputs",
                           "GPB0-3 reserved inputs: X / Y end-stops,", "STOP, aux button (none fitted in V1)", "GPB4-7 spare inputs",
                           "A0-A2 to GND: I2C address 0x20"]):
        d.text(1150, 650 + 14 * i, s, 9.5, fill="#5a6675", weight="bold" if i == 0 else "normal")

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
        # VMOT, bulk capacitor across VMOT/GND at the module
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
        my0, my1 = ry[2] - 40, ry[5] + 40
        d.add(f'<rect x="{mxl}" y="{my0}" width="130" height="{my1 - my0}" rx="10" fill="#fdf7f0" stroke="#33415c" stroke-width="1.6"/>', 1)
        d.text(mxl + 8, my0 + 18, motor_ref, 13, weight="bold")
        d.text(mxl + 38, my0 + 18, "stepper", 12, weight="bold")
        d.text(mxl + 8, my1 - 10, "bipolar, 4 wires", 9.5, fill="#5a6675")
        warn(d, mxl + 116, my0 + 14)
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

    # STEP/DIR from the CYD to the drivers
    d.wire("STEP_X", [(cx1, 526), (1450, 526), (1450, ly_x["STEP"]), (1500, ly_x["STEP"])])
    d.wire("DIR_X", [(cx1, 552), (1464, 552), (1464, ly_x["DIR"]), (1500, ly_x["DIR"])])
    d.wire("STEP_Y", [(cx1, 920), (1500, 920)])
    d.wire("DIR_Y", [(cx1, 946), (1500, 946)])
    for (x, y, s, c) in ((1320, 522, "STEP_X", "#2b8a3e"), (1320, 548, "DIR_X", "#7048e8"), (1200, 916, "STEP_Y", "#2b8a3e"), (1200, 942, "DIR_Y", "#7048e8")):
        d.text(x, y, s, 10, weight="bold", fill=c)
    # expander outputs: ENABLE and MS1-3 to both drivers
    bus = {"ENABLE": (rp["GPA0"], 1434, "ENABLE"), "MS1": (rp["GPA1"], 1420, "MS1"), "MS2": (rp["GPA2"], 1406, "MS2"), "MS3": (rp["GPA3"], 1392, "MS3")}
    for net, (y, x, pinname) in bus.items():
        d.wire(net, [(mx1, y), (x, y), (x, ly_y[pinname]), (1500, ly_y[pinname])])
        d.wire(net, [(x, ly_x[pinname]), (1500, ly_x[pinname])])
        d.dot(x, ly_x[pinname], net)
    resistor_v(d, 1470, ly_x["ENABLE"], ly_x["ENABLE"] - 62, "R3", "10k", "ENABLE", "+3V3")
    d.dot(1470, ly_x["ENABLE"], "ENABLE")
    port(d, 1470, ly_x["ENABLE"] - 62, "+3V3")
    return d


def legend_and_insets(d):
    x0, y0 = 30, 1050
    d.add(f'<rect x="{x0}" y="{y0}" width="560" height="230" rx="6" fill="#ffffff" stroke="#ced4da"/>', 1)
    d.text(x0 + 12, y0 + 22, "Legend", 13, weight="bold")
    rows = [("12V", "+12 V rail, 20-22 AWG"), ("5V", "+5 V to the CYD, 22 AWG"), ("3V3", "+3.3 V logic (all '+3V3' ports are one net)"),
            ("GND", "ground (all ground symbols are one net)"), ("I2C", "I2C SDA / SCL, keep under 20 cm"), ("INT", "expander interrupt to IO35"),
            ("STEP", "STEP (ESP32 GPIO)"), ("DIR", "DIR (ESP32 GPIO)"), ("EN", "ENABLE, active low, pulled up"), ("MS", "MS1-MS3 step size"),
            ("COILA", "motor coil A pair"), ("COILB", "motor coil B pair")]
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

    x0, y0 = 610, 1050
    d.add(f'<rect x="{x0}" y="{y0}" width="760" height="230" rx="6" fill="#ffffff" stroke="#ced4da"/>', 1)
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
    notes = ["Expander: A4 GND to the CYD's P3-4 in the P3 cable; A0-A2 jumpered to A4 GND.",
             "C1/C2 sit on their own driver's VMOT and GND (motor) pins, not here."]
    for i, s in enumerate(notes):
        d.text(x0 + 12, y0 + 200 + 14 * i, s, 9.5, fill="#5a6675")
    tx, ty = x0 + 520, y0 + 104
    d.add(f'<rect x="{tx - 34}" y="{ty - 22}" width="68" height="44" rx="5" fill="#fff5f5" stroke="#ff7b7b" stroke-width="1.6"/>', 2)
    d.text(tx, ty - 4, "TB3", 12, anchor="middle", weight="bold")
    d.text(tx, ty + 12, "+3.3 V", 10, anchor="middle")
    d.add(f'<line x1="{tx - 34}" y1="{ty}" x2="{tx - 64}" y2="{ty}" stroke="#ff7b7b" stroke-width="2.4"/>', 2)
    d.text(tx - 68, ty + 4, "A1 CN1-1", 10, anchor="end")
    outs = ["A4 VCC (R1-R4 on the module)", "A2 VDD", "A3 VDD", "A2 SLEEP (RESET jumpered)", "A3 SLEEP (RESET jumpered)"]
    for i, o in enumerate(outs):
        oy = ty - 52 + 26 * i
        d.add(f'<line x1="{tx + 34}" y1="{ty}" x2="{tx + 58}" y2="{oy}" stroke="#ff7b7b" stroke-width="2"/>', 2)
        d.text(tx + 62, oy + 4, o, 10)

    x0, y0 = 1390, 1050
    d.add(f'<rect x="{x0}" y="{y0}" width="540" height="230" rx="6" fill="#ffffff" stroke="#ced4da"/>', 1)
    d.text(x0 + 12, y0 + 22, "Sketch-O-Tron V1 · wiring", 13, weight="bold")
    lines = ["Revision 1 (draft) · 2026-11-28 · not yet built or powered",
             "! = check on your part before power:",
             "  J1 polarity · S1 DC rating · motor ratings (current limit)",
             "  IO21: free it in the firmware first (it drives a 2nd backlight)",
             "  soldered wires IO4 / IO16 / IO17 / IO26 · module pull-ups",
             "Logic is 3.3 V throughout: A4988 VDD and MCP23017 VCC on +3V3.",
             "Never plug or unplug a motor while its driver is powered.",
             "Tables, wire list, procedures, layout: hardware/electrical/"]
    for i, s in enumerate(lines):
        d.text(x0 + 12, y0 + 46 + 22 * i, s, 10.5, fill="#a37a00" if i == 1 else "#1b2430")


def schematic_svg():
    d = build_schematic()
    legend_and_insets(d)
    return d.svg()


# ---------------------------------------------------------------------------
# Physical layout (plan view of the body's centre section, from the CAD values)
# ---------------------------------------------------------------------------
def layout_svg():
    # CAD (hardware/cad/config.scad, clearance report): centre section 142.4 x 56 mm inside, electronics height 34.7 mm
    # under the board; front wall inside at Y -59, rear wall inside at Y -3; jack X +30, switch X -30 (25 mm deep);
    # cable ports in each pocket wall at the front (Y -58..-48, 12 mm high); motor pockets beyond X +-71.2.
    s = 4.4                                   # px per mm
    ox, oy = 560, 92                          # screen position of X = 0, Y = 0 (the toy's bottom edge)
    def X(x): return ox + x * s
    def Y(y): return oy - y * s
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1120 620" width="1120" height="620">',
           '<rect width="1120" height="620" fill="#ffffff"/>',
           '<text x="20" y="30" font-family="DejaVu Sans, Arial" font-size="18" font-weight="bold" fill="#1b2430">Suggested layout in the body (plan view, from above, CYD removed)</text>',
           '<text x="20" y="50" font-family="DejaVu Sans, Arial" font-size="11" fill="#5a6675">Centre section 142 x 56 mm inside, 34 mm high under the CYD; motor pockets left and right. Positions are a suggestion: check against your modules.</text>']
    def rect(x0, y0, x1, y1, fill, stroke, label="", sub="", dash=False):
        dd = ' stroke-dasharray="6 4"' if dash else ""
        out.append(f'<rect x="{X(x0)}" y="{Y(y1)}" width="{(x1 - x0) * s}" height="{(y1 - y0) * s}" rx="4" fill="{fill}" stroke="{stroke}" stroke-width="1.6"{dd}/>')
        if label:
            out.append(f'<text x="{X((x0 + x1) / 2)}" y="{Y((y0 + y1) / 2) - (2 if sub else -4)}" font-family="DejaVu Sans, Arial" font-size="11" font-weight="bold" text-anchor="middle" fill="#1b2430">{html.escape(label)}</text>')
        if sub:
            out.append(f'<text x="{X((x0 + x1) / 2)}" y="{Y((y0 + y1) / 2) + 12}" font-family="DejaVu Sans, Arial" font-size="9.5" text-anchor="middle" fill="#5a6675">{html.escape(sub)}</text>')
    # walls and pockets
    rect(-73.6, -61.4, 73.6, -1.0, "#f8f9fa", "#495057")
    rect(-71.2, -59.0, 71.2, -3.0, "#ffffff", "#adb5bd")
    rect(-118, -61.4, -73.6, -1.0, "#f1f3f5", "#495057", "left motor pocket", "M1 below the left knob")
    rect(73.6, -61.4, 118, -1.0, "#f1f3f5", "#495057", "right motor pocket", "M2 below the right knob")
    for sx in (-1, 1):
        x0 = 71.2 if sx > 0 else -73.6
        rect(x0, -58, x0 + 2.4, -48, "#ffe3e3", "#c92a2a")
    out.append(f'<text x="{X(0)}" y="{Y(-61.4) + 18}" font-family="DejaVu Sans, Arial" font-size="11" text-anchor="middle" fill="#495057">front wall (toward the user)</text>')
    out.append(f'<text x="{X(0)}" y="{Y(-1.0) - 6}" font-family="DejaVu Sans, Arial" font-size="11" text-anchor="middle" fill="#495057">rear wall (toward the toy: the Etch A Sketch is behind it)</text>')
    # front-panel parts (fixed by the CAD)
    rect(-37, -59, -23, -34, "#e9ecef", "#495057", "S1", "switch")
    rect(23, -59, 37, -34, "#e9ecef", "#495057", "J1", "jack")
    # modules on the base plate
    rect(12, -34, 20, -29.5, "#fff5f5", "#b00020", "F1")
    rect(-4, -50, 14, -38, "#fff5f5", "#b00020", "TB1/TB2", "12 V · GND")
    rect(-67, -46, -51.8, -25.7, "#ebfbee", "#2b8a3e", "A2", "A4988 #1")
    rect(51.8, -46, 67, -25.7, "#ebfbee", "#2b8a3e", "A3", "A4988 #2")
    rect(6, -25, 49, -9, "#fff5f5", "#e03131", "A5 LM2596", "43 x 21 (check)")
    rect(-46, -22, -18, -8, "#e7f5ff", "#1c64d6", "A4 MCP23017", "size: check")
    rect(-15, -20, -4, -12, "#fff5f5", "#ff7b7b", "TB3")
    def route(pts, color, w=3, dash=False):
        dd = ' stroke-dasharray="7 5"' if dash else ""
        pp = " ".join(f"{X(x)},{Y(y)}" for x, y in pts)
        out.append(f'<polyline points="{pp}" fill="none" stroke="{color}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round" opacity="0.9"{dd}/>')
    # power, low on the base plate
    route([(30, -34), (30, -31.7), (20, -31.7)], "#b00020")                    # J1 -> F1
    route([(12, -31.7), (-30, -31.7), (-30, -34)], "#b00020")                  # F1 -> S1
    route([(-26, -34), (-26, -36), (0, -36), (0, -38)], "#b00020")             # S1 -> TB1
    route([(2, -38), (2, -27.5), (-51.8, -27.5)], "#b00020")                   # TB1 -> A2 VMOT
    route([(8, -38), (8, -27.5), (51.8, -27.5)], "#b00020")                    # TB1 -> A3 VMOT
    route([(10, -27.5), (10, -25)], "#b00020")                                 # TB1 -> A5 IN
    route([(-67, -40), (-72.4, -40), (-72.4, -53)], "#c2255c")                 # motor 1 leads -> port
    route([(67, -40), (72.4, -40), (72.4, -53)], "#c2255c")                    # motor 2 leads -> port
    route([(39, -25), (39, -32)], "#e03131", 2.5)                              # A5 -> P1
    # logic, high under the board
    route([(-22, -54.5), (-22, -22)], "#1c64d6", 2)                            # P3 -> A4 (I2C, INT)
    route([(-11, -54.5), (-11, -20)], "#ff7b7b", 2)                            # CN1 -> TB3
    route([(-19, -47), (-19, -43), (-51.8, -43)], "#2b8a3e", 2, True)          # IO4/IO16 -> A2
    route([(-16, -47), (-16, -42), (-14, -42), (-14, -24), (-16.5, -24), (-16.5, -4), (60, -4), (60, -25.7)], "#2b8a3e", 2, True)   # IO17 -> A3, along the rear
    route([(11, -10), (11, -6), (58, -6), (58, -25.7)], "#7048e8", 2, True)    # IO26 -> A3 DIR
    route([(-46, -15), (-60, -15), (-60, -25.7)], "#e67700", 2)                # A4 -> A2 ENABLE, MS
    route([(-30, -8), (-30, -5), (62.5, -5), (62.5, -25.7)], "#e67700", 2)     # A4 -> A3 ENABLE, MS
    # the CYD above (on top) and its connectors
    rect(-43, -59.6, 43, -9.6, "none", "#1c64d6", dash=True)
    rect(-26, -58.5, -18, -54.5, "#dbe4ff", "#1c64d6")
    rect(-15, -58.5, -7, -54.5, "#dbe4ff", "#1c64d6")
    rect(-21, -53, -15, -47, "#fff3bf", "#a37a00")
    rect(37, -40, 41, -32, "#dbe4ff", "#1c64d6")
    rect(9, -11.5, 13, -9.6, "#f3f0ff", "#7048e8")
    for (x, y, lab, anchor) in ((-22, -60.6, "P3", "middle"), (-11, -60.6, "CN1", "middle"), (-14.4, -50.5, "LED", "start"), (42, -36, "P1", "start"), (14, -10.6, "IO26 tap", "start")):
        out.append(f'<text x="{X(x)}" y="{Y(y) + 4}" font-family="DejaVu Sans, Arial" font-size="9.5" font-weight="bold" text-anchor="{anchor}" fill="#1c64d6">{lab}</text>')
    # legend
    lx, ly = 60, 420
    leg = [("#b00020", "12 V: low, on the base plate"), ("#e03131", "5 V, LM2596 to the CYD's P1"), ("#c2255c", "motor leads, through the cable ports (red)"),
           ("#1c64d6", "I2C and INT, P3 to the expander: high, under the board"), ("#2b8a3e", "STEP/DIR from the soldered LED pins (dashed): high"),
           ("#7048e8", "DIR from IO26 (dashed): high"), ("#e67700", "ENABLE, MS1-3: high"), ("#ff7b7b", "+3.3 V, CN1 to TB3")]
    out.append(f'<rect x="{lx + 1000 - 250}" y="{ly + 70}" width="30" height="12" fill="none" stroke="#1c64d6" stroke-width="1.6" stroke-dasharray="6 4"/>')
    out.append(f'<text x="{lx + 1000 - 212}" y="{ly + 80}" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#1b2430">the CYD above, USB end right</text>')
    out.append(f'<rect x="{lx - 14}" y="{ly - 22}" width="1010" height="118" rx="6" fill="#fff" stroke="#ced4da"/>')
    for i, (c, t) in enumerate(leg):
        col, row = divmod(i, 4)
        x, y = lx + col * 500, ly + 22 * row
        out.append(f'<line x1="{x}" y1="{y}" x2="{x + 30}" y2="{y}" stroke="{c}" stroke-width="3"/>')
        out.append(f'<text x="{x + 38}" y="{y + 4}" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#1b2430">{html.escape(t)}</text>')
    out.append('<text x="20" y="560" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#5a6675">Power wires run low on the base plate, logic wires high just under the board: where they overlap in this plan they are 20-30 mm apart in height; cross at right angles.</text>')
    out.append('<text x="20" y="578" font-family="DejaVu Sans, Arial" font-size="10.5" fill="#5a6675">Drivers sit next to the cable ports (red, in the pocket walls) so the motor leads stay short. P3, CN1 and the RGB LED are on the board\'s underside at its front edge; P1 at its USB end.</text>')
    out.append("</svg>")
    return "\n".join(out) + "\n"


# ---------------------------------------------------------------------------
# Connection tables
# ---------------------------------------------------------------------------
def md_table(head, rows):
    out = ["| " + " | ".join(head) + " |", "|" + "---|" * len(head)]
    out += ["| " + " | ".join(str(c).replace("|", "/") for c in r) + " |" for r in rows]
    return "\n".join(out)


def connections_md():
    errors, prov = check(verbose=False)
    hubname = {"TB1": "TB1 (+12 V)", "TB2": "TB2 (ground star)", "TB3": "TB3 (+3.3 V)"}
    wires = wire_list()
    def peers(p):
        n = net_of(p)
        if not n:
            return "—", "free: " + UNCONNECTED.get(p, "")
        ends = []
        for a, b, _, kind in wires:
            other = b if a == p else a if b == p else None
            if other:
                s = hubname.get(other, other.replace(".", " "))
                ends.append(s + {"lead": " (its lead)", "jumper": " (jumper)"}.get(kind, ""))
        for a, b, why in INTERNAL:
            if p in (a, b):
                ends.append(f"{(b if p == a else a).replace('.', ' ')} (on the board)")
        return n["name"], ", ".join(ends)
    L = ["# Sketch-O-Tron V1 — connection tables", "",
         "Generated by `python3 hardware/electrical/wiring.py build` from the same data as `wiring_diagram.svg`; do not edit. "
         "The procedures, safety notes and sources are in `README.md`. Status **provisional** = check on your part first.", "",
         f"Check: {len(NETS)} nets, every pin of every component connected or listed as free; {len(errors)} errors.", ""]
    L += ["## B. CYD (ESP32) GPIO assignment", ""]
    L.append(md_table(["GPIO", "Where on the board", "Signal", "Goes to", "Direction", "Purpose", "Status"],
                      [[f"IO{g['gpio']}", g["where"], g["signal"], g["dest"], g["dir"],
                        {"I2C_SDA": "I2C data to the expander", "I2C_SCL": "I2C clock", "EXP_INT": "expander interrupt (input changes)",
                         "STEP_X": "step pulses, motor 1", "DIR_X": "direction, motor 1", "STEP_Y": "step pulses, motor 2", "DIR_Y": "direction, motor 2"}[g["signal"]],
                        g["status"] + (f": {g['prereq']}" if g["prereq"] else "")] for g in GPIO]))
    L += ["", "CYD pins used for power: P1-1 VIN (+5 V in, through D1), P1-4 GND (to TB2), P3-4 GND (to the expander, in the P3 cable), CN1-1 3V3 (out, to TB3).", "",
          "Left free on purpose:", ""]
    L += [f"* {p.split('.', 1)[1]}: {r}" for p, r in UNCONNECTED.items() if p.startswith("A1.")]
    for ref in ("A2", "A3"):
        c = COMPONENTS[ref]
        L += ["", f"## C. {ref}: {c['name']}", "", f"{c['part']}. {c['note']}", ""]
        rows = []
        for i, p in enumerate(c["pins"]):
            net, to = peers(f"{ref}.{p}")
            cap = "C1" if ref == "A2" else "C2"
            extra = {"VMOT": f"+12 V; {cap} (100 uF) soldered or clamped across VMOT and GND (motor) at the module",
                     "GND (motor)": f"motor supply return; {cap} − here",
                     "GND (logic)": "logic return",
                     "VDD": "+3.3 V: sets the logic levels to 3.3 V",
                     "RESET": "jumper to SLEEP on the module", "SLEEP": "with RESET, held at +3.3 V: normal operation",
                     "ENABLE": "low = outputs on; R3 pulls it high (off) until the firmware enables",
                     "MS1": "expander GPA1", "MS2": "expander GPA2", "MS3": "expander GPA3"}.get(p, "")
            rows.append([i + 1 if i < 8 else 16 - (i - 8), p, net, to or "—", extra])
        L.append(md_table(["Pin", "Name", "Net", "Connects to", "Note"], rows))
    L += ["", "Pin numbers: 1-8 down the signal side (ENABLE ... DIR), 16-9 down the power side (VMOT ... GND), as on the Pololu carrier.", ""]
    c = COMPONENTS["A4"]
    L += ["## D. A4: MCP23017 expander", "", f"{c['part']}. {c['note']}", "",
          f"* **I2C address 0x{i2c_address():02X}**: address bits 0100 A2 A1 A0 (datasheet), A0 = A1 = A2 = GND.",
          "* **Supply 3.3 V** (VCC from TB3): the bus pull-ups then go to 3.3 V, which the ESP32's pins tolerate; 400 kHz is allowed from 2.7 V (datasheet).",
          "* **Pull-ups**: SDA and SCL need one pull-up each to 3.3 V. If the module has them (measure SDA-VCC and SCL-VCC on the unpowered module: a few kOhm), leave R1/R2 out; if not, fit 4.7 kOhm. The ESP32's internal pull-ups are too weak to rely on.",
          "* **RESET** must be biased (datasheet): R4 10 kOhm to 3.3 V, unless the module already pulls it up.",
          "* **INTA** to IO35 (input only, no pull-up): keep INTA push-pull (IOCON.ODR = 0, the power-on default) and set IOCON.MIRROR = 1 so both ports signal on INTA; INTB stays free.",
          "* At power-on every expander pin is an input (IODIR = 0xFF): the drivers stay off because R3 holds ENABLE high, and the A4988's pull-downs give full step.", ""]
    rows = []
    for p in c["pins"]:
        net, to = peers(f"A4.{p}")
        io = next((e for e in EXPANDER_IO if e[0] == p), None)
        func = (f"{io[1]}: {io[2]}" + (f"; {io[3]}" if io[3] else "")) if io else ""
        rows.append([p, net, to or "—", func])
    L.append(md_table(["Pin", "Net", "Connects to", "Function"], rows))
    L += ["", "## E. Power distribution", ""]
    L.append(md_table(["Rail", "Source", "Goes to", "Current (estimate)", "Wire"], [
        ["+12 V in", "J1 centre pin (adapter)", "F1 → S1", "up to about 1.5 A with both motors at 1 A/phase", "20 AWG (0.5 mm²)"],
        ["+12 V switched", "S1 → TB1", "A2 VMOT, A3 VMOT (C1, C2), A5 IN+", "per driver about 0.3-0.7 A average at 1 A/phase; the LM2596 about 0.25 A", "20-22 AWG"],
        ["+5 V", "A5 OUT+ (set 5.0 V) → D1", "A1 P1-1 VIN (about 4.7 V after D1)", "CYD up to about 0.5 A (backlight, Wi-Fi peaks; not measured)", "22 AWG"],
        ["+3.3 V", "A1 CN1-1 (the CYD's AMS1117)", "TB3 → A4 VCC (R1-R4 on the module), A2/A3 VDD, A2/A3 SLEEP (RESET jumpered)", "about 20 mA (A4988 IDD up to 8 mA each, datasheet)", "24-26 AWG"],
        ["GND", "J1 sleeve", "TB2 star: J1 −, A5 IN− and OUT−, A2/A3 GND (motor) and GND (logic), A1 P1-4; A4 GND through P3-4 in the I2C cable", "returns of the above", "as the supply it returns"],
        ["Motor coils", "A2/A3 1A 1B 2A 2B", "M1, M2", "up to the current limit per coil (set with VREF)", "22 AWG, twisted per coil pair"],
    ]))
    L += ["", "Current figures are estimates: the motors' ratings are not known yet. Size the supply for 12 V, at least 2 A.", "",
          "## Wire list", "", "One row per wire to cut (and per part lead or jumper to place). Colours are a suggestion. Twist each motor coil pair, and the 12 V wires with their ground returns.", ""]
    rows = []
    colour = {"12VIN": "red", "12V": "red", "5V": "red/white", "3V3": "orange", "GND": "black", "I2C": "blue / blue-white",
              "INT": "white", "STEP": "green", "DIR": "violet", "EN": "yellow", "MS": "brown", "COILA": "motor's own", "COILB": "motor's own", "RST": "orange"}
    heavy = {"12VIN": "20 AWG", "12V": "20-22 AWG", "5V": "22 AWG", "COILA": "22 AWG", "COILB": "22 AWG"}
    logic_gnd = {"A2.GND (logic)", "A3.GND (logic)", "A4.GND", "A4.A0", "A4.A1", "A4.A2"}
    for i, (a, b, name, kind) in enumerate(wire_list(), 1):
        cls = net_of(a)["cls"]
        if kind == "lead":
            gauge, col = "the part's own lead", ""
        elif cls == "GND":
            gauge, col = ("24-26 AWG" if a in logic_gnd else "20-22 AWG"), "black"
        else:
            gauge, col = heavy.get(cls, "24-26 AWG"), colour.get(cls, "")
        where = {"lead": "at the module", "jumper": "short jumper on the module"}.get(kind, "")
        rows.append([f"W{i:02d}", a.replace(".", " "), hubname.get(b, b.replace(".", " ")), name, gauge, col, where])
    L.append(md_table(["Wire", "From", "To", "Net", "Gauge", "Colour", "Where"], rows))
    L += ["", "## Every component", ""]
    L.append(md_table(["Ref", "Part", "What", "Note", "Status"],
                      [[r, c["part"], c["name"], c["note"], "provisional" if c.get("provisional") else "confirmed"] for r, c in COMPONENTS.items()]))
    L.append("")
    return "\n".join(L)


def render_png(svg_path, png_path, w, h):
    chrome = shutil.which("google-chrome") or shutil.which("chromium") or shutil.which("chromium-browser")
    if not chrome:
        print("no headless browser: PNG not written")
        return False
    tmp = HERE / f".{svg_path.stem}.html"
    tmp.write_text(f"<html><body style='margin:0'><img src='{svg_path.name}' width='{w}' height='{h}'></body></html>")
    r = subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", f"--window-size={w},{h}",
                        f"--screenshot={png_path}", "--force-device-scale-factor=1", tmp.as_uri()], capture_output=True, text=True)
    tmp.unlink(missing_ok=True)
    ok = png_path.exists()
    print(("wrote " if ok else "PNG failed: ") + str(png_path.relative_to(ROOT)))
    return ok


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("check", "build"):
        sys.exit(__doc__)
    errors, prov = check()
    if errors:
        sys.exit(1)
    for p in prov:
        print("PROVISIONAL", p)
    if sys.argv[1] == "build":
        (HERE / "wiring_diagram.svg").write_text(schematic_svg())
        (HERE / "layout.svg").write_text(layout_svg())
        (HERE / "connections.md").write_text(connections_md())
        print("wrote hardware/electrical/wiring_diagram.svg, layout.svg, connections.md")
        render_png(HERE / "wiring_diagram.svg", HERE / "wiring_diagram.png", 1960, 1300)
        render_png(HERE / "layout.svg", HERE / "layout.png", 1120, 620)


if __name__ == "__main__":
    main()
