#!/usr/bin/env python3
"""Sketch-O-Tron CAD build: checks, part exports, previews and drawings.

    python3 hardware/cad/build.py check      # parameter tags, clearance report, interference test
    python3 hardware/cad/build.py parts      # one STL per printed part  -> exports/concept-stl/
    python3 hardware/cad/build.py views      # preview images            -> exports/previews/
    python3 hardware/cad/build.py drawings   # dimensioned sheets        -> exports/drawings/
    python3 hardware/cad/build.py all

OpenSCAD is taken from $OPENSCAD, the PATH, or an AppImage on the Desktop.
Extra -D overrides are passed through:  build.py views -D 'transmission="gear"'
Standard library only. Exit code 1 when anything fails.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
EXPORTS = HERE / "exports"

# (part name in main.scad, quantity, material/notes)
PARTS = [
    ("main_bridge", 1, "PETG"),
    ("drive_plate_right", 1, "PETG"),
    ("drive_plate_left", 1, "PETG"),
    ("belt_cover", 2, "PETG"),
    ("knob_pulley", 2, "PETG"),
    ("knob_cup", 2, "PETG"),
    ("console_shell", 1, "PETG"),
    ("console_rear_cover", 1, "PETG"),
    ("shoulder_cover", 2, "PETG"),
    ("electronics_tray", 1, "PETG"),
    ("contact_pad", 6, "TPU, optional"),
    ("contact_pad_half", 2, "TPU, optional"),
    ("stop_cap", 4, "TPU, optional"),
    ("motor_pulley_printed", 2, "PETG, optional (a purchased pulley is preferred)"),
]
GEAR_PARTS = [("knob_gear", 2, "PETG, gear option"), ("idler_gear", 2, "PETG, gear option"), ("motor_pinion", 2, "PETG, gear option")]
COUPONS = ["coupon_knob_rings", "coupon_knob_grip", "coupon_clip", "coupon_fits", "coupon_pulley", "coupon_jack", "coupon_switch"]

# name -> (part/view, camera "tx,ty,tz,rx,ry,rz,dist", orthographic?)
VIEWS = {
    "assembly": ("assembly", "0,0,30,60,0,25,600", False),
    "assembly_rear": ("assembly", "0,0,30,60,0,160,600", False),
    "exploded": ("exploded", "0,0,60,65,0,25,800", False),
    "view_front": ("assembly", "0,0,0,90,0,0,600", True),
    "view_rear": ("assembly", "0,0,0,90,0,180,600", True),
    "view_side": ("assembly", "0,0,0,90,0,90,600", True),
    "view_top": ("assembly", "0,0,0,0,0,0,600", True),
    "drive_assembly": ("drive", "0,0,40,60,0,25,500", False),
    "coupler_assembly": ("coupler", "0,0,40,65,0,25,400", False),
    "console": ("console", "0,0,50,65,0,150,400", False),
    "retention": ("retention", "0,0,10,50,0,155,500", False),
    "electronics": ("electronics", "0,0,10,40,0,20,500", False),
}

# Pairs of solids that must not collide, and pairs that touch on purpose.
CLEAR = [
    ("bridge", "plate"), ("bridge", "motor"), ("bridge", "motor_rear"), ("bridge", "motor_front"), ("bridge", "console"),
    ("bridge", "rear_cover"), ("bridge", "shoulder"), ("bridge", "tray"), ("bridge", "jack"), ("bridge", "cyd"),
    ("plate", "toy"), ("plate", "motor"), ("plate", "bearing"), ("plate", "knob_pulley"), ("plate", "knob_cup_up"),
    ("plate", "belt_cover"), ("plate", "shoulder"), ("plate", "console"),
    ("belt_cover", "belt"), ("belt_cover", "knob_pulley"), ("belt_cover", "motor_pulley"), ("belt_cover", "motor"), ("belt_cover", "toy"),
    ("belt_cover", "console"), ("knob_pulley", "bearing"), ("knob_pulley", "knob_cup_up"), ("knob_pulley", "knob_cup"),
    ("console", "cyd"), ("console", "switch"), ("console", "rear_cover"), ("console", "shoulder"), ("console", "tray"), ("console", "toy"),
    ("cyd", "tray"), ("cyd", "switch"), ("cyd", "rear_cover"), ("rear_cover", "toy"), ("rear_cover", "switch"),
    ("jack", "motor_rear"), ("jack", "tray"), ("motor", "tray"),
]
TOUCH = [
    ("bridge", "toy", "clip noses under the toy's back edge (clip_preload)"),
    ("knob_cup", "toy", "crush ribs on the knob (cup_rib_h - cup_clr)"),
]


def find_openscad():
    cands = [os.environ.get("OPENSCAD"), shutil.which("openscad"), shutil.which("openscad-nightly"),
             str(Path.home() / "Desktop/OpenSCAD-dev.AppImage"), str(Path.home() / "Desktop/OpenSCAD.AppImage")]
    for c in cands:
        if c and Path(c).exists():
            cmd = [c]
            if not os.environ.get("DISPLAY") and shutil.which("xvfb-run"):
                cmd = ["xvfb-run", "-a"] + cmd
            return cmd
    sys.exit("OpenSCAD not found: set $OPENSCAD or install it (https://openscad.org)")


OPENSCAD = None
EXTRA = []


def scad(source, out, defs=None, args=None):
    """Runs OpenSCAD; returns (ok, text). ok is False on any error or warning."""
    cmd = OPENSCAD + [str(HERE / source), "-o", str(out), "--backend=Manifold"] + (args or [])
    for k, v in (defs or {}).items():
        cmd += ["-D", f'{k}="{v}"' if isinstance(v, str) else f"{k}={v}"]
    cmd += EXTRA
    r = subprocess.run(cmd, capture_output=True, text=True)
    text = r.stdout + r.stderr
    ok = r.returncode == 0 and "ERROR" not in text and "WARNING" not in text
    return ok, text


def check_tags():
    bad = []
    for n, line in enumerate((HERE / "config.scad").read_text().splitlines(), 1):
        if re.match(r"^\s*(\$?\w+\s*=|function\s)", line) and not re.search(r"//\s*\[[VRPDC]\]", line):
            bad.append(f"config.scad:{n}: no status tag: {line.strip()[:70]}")
    counts = {t: len(re.findall(rf"//\s*\[{t}\]", (HERE / 'config.scad').read_text())) for t in "VRPDC"}
    return bad, counts


def run_report():
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "report.echo"
        ok, text = scad("lib/report.scad", out)
        if not ok or not out.exists():
            return None, text
        rows = []
        for line in out.read_text().splitlines():
            m = re.match(r'ECHO: "CHECK", "(.*?)", (.*), "(PASS|FAIL|INFO)", "(.*)"$', line)
            if m:
                rows.append(m.groups())
        return rows, text


def stl_volume(path):
    """Volume of a binary STL in mm^3 (sum of signed tetrahedra)."""
    import struct
    data = Path(path).read_bytes()
    if len(data) < 84:
        return 0.0
    n = struct.unpack_from("<I", data, 80)[0]
    vol = 0.0
    for i in range(n):
        v = struct.unpack_from("<12f", data, 84 + i * 50)
        a, b, c = v[3:6], v[6:9], v[9:12]
        vol += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6.0
    return abs(vol)


def run_interference():
    results = []
    with tempfile.TemporaryDirectory() as tmp:
        for a, b, *why in [(a, b) for a, b in CLEAR] + TOUCH:
            out = Path(tmp) / "x.stl"
            if out.exists():
                out.unlink()
            _, text = scad("lib/interference.scad", out, {"a": a, "b": b}, ["--export-format=binstl"])
            if "ERROR" in text and "empty" not in text.lower():
                results.append((a, b, "ERROR", text.strip().splitlines()[-1][:80]))
                continue
            vol = 0.0 if ("empty" in text.lower() or not out.exists()) else stl_volume(out)
            empty = vol < 0.5      # mm^3: faces that only touch leave zero-volume slivers
            if not empty and not why:
                results.append((a, b, "COLLISION", f"{vol:.1f} mm^3"))
                continue
            if why:
                results.append((a, b, "TOUCH (intended)" if not empty else "CLEAR", why[0]))
            else:
                results.append((a, b, "CLEAR" if empty else "COLLISION", ""))
    return results


def cmd_check():
    failed = False
    bad, counts = check_tags()
    for b in bad:
        print("FAIL", b)
    failed |= bool(bad)
    print(f"parameter tags: {counts['V']} verified, {counts['R']} reference, {counts['P']} placeholder, {counts['D']} design, {counts['C']} computed")
    rows, text = run_report()
    if rows is None:
        print(text)
        sys.exit("report failed to evaluate")
    inter = run_interference()
    lines = ["# Clearance report", "",
             "Generated by `python3 hardware/cad/build.py check` from `config.scad`" + (f" with `{' '.join(EXTRA)}`" if EXTRA else "") + ". Do not edit.",
             "", "A check is only as good as its inputs. Parameter status in `config.scad`: "
             f"**{counts['V']} verified** (measured by the owner), **{counts['R']} reference** (third-party model or drawing, not checked "
             f"against the part), **{counts['P']} placeholder**, {counts['D']} design choices, {counts['C']} computed.",
             "", "## Checks", "", "| Check | Value | Result | Note |", "|---|---|---|---|"]
    for name, value, status, note in rows:
        try:
            value = f"{float(value):.2f}"
        except ValueError:
            value = value.strip('"')
        lines.append(f"| {name} | {value} | {status} | {note} |")
        if status == "FAIL":
            failed = True
            print("FAIL", name, value, note)
    lines += ["", "## Interference test", "",
              "Each pair of solids is intersected in the assembled position (right-hand side; the left is its mirror image). "
              "Reference solids (toy, board, motor, jack, switch) are envelopes built from the values in `config.scad`.",
              "", "| A | B | Result | Note |", "|---|---|---|---|"]
    for a, b, res, note in inter:
        lines.append(f"| {a} | {b} | {res} | {note} |")
        if res in ("COLLISION", "ERROR"):
            failed = True
            print("FAIL interference", a, b, res, note)
    n_pass = sum(1 for r in rows if r[2] == "PASS")
    n_clear = sum(1 for r in inter if r[2] == "CLEAR")
    summary = f"{n_pass} checks passed, {sum(1 for r in rows if r[2] == 'FAIL')} failed; {n_clear} pairs clear, " \
              f"{sum(1 for r in inter if r[2].startswith('TOUCH'))} intended contacts, {sum(1 for r in inter if r[2] in ('COLLISION', 'ERROR'))} collisions"
    lines += ["", f"**Summary:** {summary}.", ""]
    if not EXTRA:
        (HERE / "documentation/clearance_report.md").write_text("\n".join(lines))
    print("check:", summary)
    return not failed


def cmd_parts():
    out_dir = EXPORTS / "concept-stl"
    out_dir.mkdir(parents=True, exist_ok=True)
    gear = any("gear" in e for e in EXTRA)
    ok_all = True
    for name, qty, note in PARTS + (GEAR_PARTS if gear else []) + [(c, 1, "test coupon") for c in COUPONS]:
        out = out_dir / f"CONCEPT_{name}.stl"
        ok, text = scad("main.scad", out, {"part": name}, ["--export-format=binstl"])
        m = re.search(r"Status:\s+(\w+)", text)
        good = ok and out.exists() and out.stat().st_size > 200 and (m is None or m.group(1) == "NoError")
        print(f"{'ok  ' if good else 'FAIL'} {name:24s} x{qty}  {out.stat().st_size // 1024 if out.exists() else 0:5d} KB  {note}")
        if not good:
            print(text[-600:])
            ok_all = False
    return ok_all


def png(source, out, defs, camera, ortho, size="1500,1000", extra=None):
    args = ["--render=true", f"--imgsize={size}", f"--camera={camera}", "--viewall", "--autocenter"] + (extra or [])
    if ortho:
        args.append("--projection=o")
    return scad(source, out, defs, args)


def cmd_views():
    out_dir = EXPORTS / "previews"
    out_dir.mkdir(parents=True, exist_ok=True)
    ok_all = True
    for name, (part, camera, ortho) in VIEWS.items():
        ok, text = png("main.scad", out_dir / f"{name}.png", {"part": part}, camera, ortho)
        print(f"{'ok  ' if ok else 'FAIL'} {name}")
        if not ok:
            print(text[-600:])
            ok_all = False
    return ok_all


def cmd_drawings():
    out_dir = EXPORTS / "drawings"
    out_dir.mkdir(parents=True, exist_ok=True)
    ok_all = True
    for sheet in ("top", "front", "side"):
        ok1, t1 = scad("lib/drawings.scad", out_dir / f"drawing_{sheet}.svg", {"sheet": sheet})
        ok2, t2 = png("lib/drawings.scad", out_dir / f"drawing_{sheet}.png", {"sheet": sheet}, "0,0,0,0,0,0,500", True, "2000,1300", ["--colorscheme=Tomorrow"])
        print(f"{'ok  ' if ok1 and ok2 else 'FAIL'} drawing_{sheet}")
        if not (ok1 and ok2):
            print((t1 + t2)[-600:])
            ok_all = False
    return ok_all


def main():
    global OPENSCAD, EXTRA
    args = sys.argv[1:]
    if not args or args[0] not in ("check", "parts", "views", "drawings", "all"):
        sys.exit(__doc__)
    EXTRA = args[1:]
    OPENSCAD = find_openscad()
    steps = {"check": [cmd_check], "parts": [cmd_parts], "views": [cmd_views], "drawings": [cmd_drawings],
             "all": [cmd_check, cmd_parts, cmd_views, cmd_drawings]}[args[0]]
    ok = True
    for s in steps:
        ok = s() and ok
    print("RESULT:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
