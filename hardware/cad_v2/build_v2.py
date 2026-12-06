#!/usr/bin/env python3
"""Sketch-O-Tron V2 mechanical redesign: checks, calculations and previews (SOT-MECH-011).

    python3 hardware/cad_v2/build_v2.py check    # tags, V1 mirrors, firmware values, calculations, renders, no printables, V1 frozen parts
    python3 hardware/cad_v2/build_v2.py views    # reference / layout previews -> exports/previews/v2_*.png
    python3 hardware/cad_v2/build_v2.py all

V2 is a concept skeleton beside the frozen V1 model (hardware/cad/): it holds reference geometry, a layout
study and calculations, and NO printable part until the measurements in
documentation/measurements_required.md exist. `check` therefore fails if any STL or 3MF appears under
hardware/cad_v2/, and it exports V1's frozen parts through V1's own build script and compares them with the
hashes of what the owner printed (hardware/cad/frozen_parts.json), so V2 work cannot move a printed part.

OpenSCAD: $OPENSCAD, else the development build (OpenSCAD-dev*.AppImage on the Desktop or in ~/Applications),
whose exports the frozen-part hashes were recorded with, else V1's lookup (the PATH, an AppImage on the Desktop).
Standard library only.
Exit code 1 when anything fails.
"""
import importlib.util
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
V1 = ROOT / "hardware" / "cad"
CONFIG = HERE / "config_v2.scad"
CALC_MD = HERE / "documentation" / "gear_calculations.md"
PREVIEWS = HERE / "exports" / "previews"
# Scratch files (temporary STLs, echo logs, V1's frozen-part exports) go to the repository's tmp/, not the system's
SCRATCH = ROOT / "tmp" / "cad_v2"
SCRATCH.mkdir(parents=True, exist_ok=True)
tempfile.tempdir = str(SCRATCH)

TAGS = "VRPDFC"
# [F] values: the firmware file and the pattern that holds the same value (the check compares them)
FIRMWARE = {
    "step_division": ("core/hal/mcp23017.h", r"kStepDivision\s*=\s*([\d.]+)"),
    "steps_per_unit": ("core/configuration/settings.h", r"stepsPerUnitX\s*=\s*([\d.]+)"),
    "speed_default": ("core/configuration/settings.h", r"double\s+defaultSpeed\s*=\s*([\d.]+)"),
    "speed_max": ("core/configuration/settings.h", r"double\s+maxSpeed\s*=\s*([\d.]+)"),
    "accel": ("core/configuration/settings.h", r"double\s+acceleration\s*=\s*([\d.]+)"),
    "max_step_rate": ("core/motion/mcp_stepper.h", r"maxStepRate\s*=\s*([\d.]+)"),
}
# name -> (view, camera "tx,ty,tz,rx,ry,rz,dist", orthographic)
VIEWS = {
    "v2_reference_top": ("reference", "0,40,0,0,0,0,560", True),
    "v2_motor_options": ("motor_options", "0,0,0,0,0,0,560", True),
    "v2_reference_iso": ("cyd_sides", "0,20,10,58,0,20,420", False),
}


def load_v1_build():
    """V1's build module (read only): its OpenSCAD lookup and its frozen-part comparison."""
    sys.dont_write_bytecode = True   # write no bytecode into V1's tree
    spec = importlib.util.spec_from_file_location("sot_v1_build", V1 / "build.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


V1B = load_v1_build()
OPENSCAD = None


def scad(source, out, defs=None, args=None):
    """Runs OpenSCAD on a V2 file; returns (ok, text). ok is False on any error or warning."""
    cmd = OPENSCAD + [str(HERE / source), "-o", str(out), "--backend=Manifold"] + (args or [])
    for k, v in (defs or {}).items():
        cmd += ["-D", f'{k}="{v}"' if isinstance(v, str) else f"{k}={v}"]
    r = subprocess.run(cmd, capture_output=True, text=True)
    text = r.stdout + r.stderr
    return r.returncode == 0 and "ERROR" not in text and "WARNING" not in text, text


def assignments(text):
    """{name: value text} of the top-level `name = value;` lines of an OpenSCAD file."""
    out = {}
    for line in text.splitlines():
        m = re.match(r"^\s*(\$?\w+)\s*=\s*(.*?);", line)
        if m:
            out[m.group(1)] = m.group(2).strip()
    return out


def same_value(a, b):
    try:
        return abs(float(a) - float(b)) < 1e-9
    except ValueError:
        return re.sub(r"\s+", "", a) == re.sub(r"\s+", "", b)


def check_tags():
    """Every parameter line of config_v2.scad carries a status tag."""
    bad, counts = [], {t: 0 for t in TAGS}
    for n, line in enumerate(CONFIG.read_text().splitlines(), 1):
        if re.match(r"^\s*(\$?\w+\s*=|function\s)", line):
            m = re.search(r"//\s*\[([A-Z])\]", line)
            if not m or m.group(1) not in TAGS:
                bad.append(f"config_v2.scad:{n}: no status tag: {line.strip()[:70]}")
            else:
                counts[m.group(1)] += 1
    return bad, counts


def check_mirrors():
    """Values marked '= V1 name' equal V1's config.scad value of `name`."""
    v1 = assignments((V1 / "config.scad").read_text())
    rows = []
    for line in CONFIG.read_text().splitlines():
        m = re.match(r"^\s*(\w+)\s*=\s*(.*?);.*//\s*\[[A-Z]\]\s*=\s*V1\s+(\w+)", line)
        if not m:
            continue
        name, val, v1name = m.groups()
        if v1name not in v1:
            rows.append((name, False, f"V1 has no parameter {v1name}"))
        elif not same_value(val, v1[v1name]):
            rows.append((name, False, f"{val} here, {v1[v1name]} in V1 ({v1name}): the revisions disagree"))
        else:
            rows.append((name, True, f"= V1 {v1name} ({val})"))
    return rows


def check_firmware():
    """[F] values equal the firmware's; every [F] value has a known source."""
    v2 = assignments(CONFIG.read_text())
    rows = []
    for n, line in enumerate(CONFIG.read_text().splitlines(), 1):
        m = re.match(r"^\s*(\w+)\s*=.*//\s*\[F\]", line)
        if m and m.group(1) not in FIRMWARE:
            rows.append((m.group(1), False, "tagged [F] but build_v2.py names no firmware source for it"))
    for name, (path, pattern) in FIRMWARE.items():
        src = (ROOT / path).read_text()
        m = re.search(pattern, src)
        if not m:
            rows.append((name, False, f"{path}: pattern not found"))
        elif name not in v2 or not same_value(v2[name], m.group(1)):
            rows.append((name, False, f"{v2.get(name)} here, {m.group(1)} in {path}"))
        else:
            rows.append((name, True, f"{v2[name]} = {path}"))
    return rows


def run_report():
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "report.echo"
        ok, text = scad("lib/report_v2.scad", out)
        if not ok or not out.exists():
            return None, text
        rows = []
        for line in out.read_text().splitlines():
            m = re.match(r'ECHO: "CALC", "(.*?)", "(.*?)", (.*), "(.*?)", "(PASS|FAIL|INFO)", "(.*)"$', line)
            if m:
                sec, name, value, unit, res, note = m.groups()
                rows.append((sec, name, value.strip('"'), unit, res, note))
        return rows, text


CALC_INTRO = """# V2 motor and gear calculations

Generated by `python3 hardware/cad_v2/build_v2.py check` from `config_v2.scad` (`lib/report_v2.scad`). Do not edit.

These are **calculations**, not measurements. Each row rests on values whose status `config_v2.scad`
records: **[V]** measured by the owner, **[R]** a third-party model, drawing or datasheet, **[P]** a
placeholder, **[F]** a firmware value (compared with the firmware by the check). Rows that rest on the
**placeholder** window position or on the **reference** knob position say so; they decide nothing until
those are measured (`measurements_required.md`). The motor torques the brief asks for cannot be
calculated yet: neither the knob torque nor the owned motor's rating is known. How to read these rows,
and what they mean for V2, is in `layout_options.md`; the motor candidates are in `motor_comparison.md`.

Formulas used:

* reduction i = knob-gear teeth / pinion teeth; centre distance = module x (sum of teeth) / 2;
* step events per knob turn = (360 / step angle) x step division x i;
* knob angle per step event = 360 / (step events per knob turn);
* step rate at a drawing speed v = v x steps per unit; to keep a drawing unit the same length with another
  ratio, steps per unit scale with i, and so does the step rate;
* torque at the knob = motor torque at that speed x i x gear efficiency (the efficiency of the printed
  herringbone pair is not known);
* smallest centre distance with the motor in front of the toy = knob_y + gap to the toy + wall + pocket
  clearance + half the motor body (V1's rule, `hardware/cad/lib/report.scad`);
* largest knob gear = distance from the knob axis to the drawing window, less the window margin (and, under a
  cover, less the cover's clearance and wall); single-stage ratio ceiling = r_knob / (centre distance - r_knob);
* backlash seen at the knob = backlash at the pitch circle / knob-gear pitch radius; a centre distance opened
  by d adds about 2 d tan(20 deg) at the pitch circle.
"""


def write_calc(rows):
    lines = [CALC_INTRO]
    sec = None
    for s, name, value, unit, res, note in rows:
        if s != sec:
            sec = s
            lines += ["", f"## {s}", "", "| Quantity | Value | Unit | Result | Note |", "|---|---|---|---|---|"]
        lines.append(f"| {name} | {value} | {unit} | {res} | {note} |")
    CALC_MD.parent.mkdir(parents=True, exist_ok=True)
    CALC_MD.write_text("\n".join(lines) + "\n")


def check_renders():
    """Every view of the reference geometry evaluates and renders without an error or warning."""
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        for view in ("reference", "motor_options", "cyd_sides"):
            ok, text = scad("main_v2.scad", Path(tmp) / f"{view}.stl", {"view": view}, ["--export-format=binstl"])
            rows.append((view, ok, "renders" if ok else text.strip()[-300:]))
    return rows


def check_no_printables():
    found = [p for p in HERE.rglob("*") if p.suffix.lower() in (".stl", ".3mf", ".amf", ".gcode")]
    return [(str(p.relative_to(ROOT)), False, "V2 exports no printable part before the measurements exist (SOT-MECH-011)") for p in found] or \
        [("hardware/cad_v2/", True, "no STL, 3MF, AMF or G-code")]


def cmd_check():
    ok = True
    bad, counts = check_tags()
    for b in bad:
        print("FAIL", b)
    ok = ok and not bad
    print("parameter tags:", ", ".join(f"{counts[t]} {t}" for t in TAGS))
    groups = [("V1 mirror", check_mirrors()), ("firmware", check_firmware()), ("render", check_renders()), ("printables", check_no_printables())]
    for title, rows in groups:
        for name, good, note in rows:
            if not good:
                print(f"FAIL {title} {name}: {note}")
                ok = False
        print(f"{title}: {sum(1 for r in rows if r[1])} of {len(rows)} pass")
    rows, text = run_report()
    if rows is None:
        print("FAIL calculations did not run:", text[-600:])
        ok = False
    else:
        write_calc(rows)
        fails = [r for r in rows if r[4] == "FAIL"]
        for r in fails:
            print("FAIL calculation", r[1], r[2], r[5])
        ok = ok and not fails
        print(f"calculations: {len(rows)} rows, {len(fails)} failed -> {CALC_MD.relative_to(ROOT)}")
    V1B.OPENSCAD = OPENSCAD
    frozen = V1B.check_frozen()
    for name, good, note in frozen:
        if not good:
            print("FAIL V1 frozen part", name, note)
            ok = False
    print(f"V1 frozen parts: {sum(1 for r in frozen if r[1])} of {len(frozen)} unchanged")
    return ok


def cmd_views():
    PREVIEWS.mkdir(parents=True, exist_ok=True)
    ok_all = True
    for name, (view, camera, ortho) in VIEWS.items():
        args = ["--render=true", "--imgsize=1600,1100", f"--camera={camera}", "--viewall", "--autocenter", "--colorscheme=Tomorrow"]
        if ortho:
            args.append("--projection=o")
        ok, text = scad("main_v2.scad", PREVIEWS / f"{name}.png", {"view": view}, args)
        print(f"{'ok  ' if ok else 'FAIL'} {name}")
        if not ok:
            print(text[-600:])
            ok_all = False
    return ok_all


def prefer_dev_openscad():
    """The frozen-part hashes are byte hashes of STLs exported by the OpenSCAD development build
    (2025.11.27); another build exports different bytes and reports every frozen part as changed. Unless
    $OPENSCAD is set, use that build wherever it is: on the Desktop, or in ~/Applications, where
    AppImageLauncher moves an AppImage it integrates. AppImageLauncher is bypassed for it, because its
    launcher waits on a dialog when run without a desktop."""
    if os.environ.get("OPENSCAD"):
        return
    for place in (Path.home() / "Desktop", Path.home() / "Applications"):
        found = sorted(place.glob("OpenSCAD-dev*.AppImage"))
        if found:
            os.environ["OPENSCAD"] = str(found[0])
            os.environ.setdefault("APPIMAGELAUNCHER_DISABLE", "1")
            return


def main():
    global OPENSCAD
    args = sys.argv[1:]
    if not args or args[0] not in ("check", "views", "all"):
        sys.exit(__doc__)
    prefer_dev_openscad()
    OPENSCAD = V1B.find_openscad()
    print("OpenSCAD:", " ".join(OPENSCAD))
    steps = {"check": [cmd_check], "views": [cmd_views], "all": [cmd_check, cmd_views]}[args[0]]
    ok = True
    for s in steps:
        ok = s() and ok
    print("RESULT:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
