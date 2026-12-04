#!/usr/bin/env python3
"""Sketch-O-Tron CAD build: checks, part exports, previews and drawings.

    python3 hardware/cad/build.py check      # parameter tags, clearance report, interference test, printed parts unchanged
    python3 hardware/cad/build.py parts      # one STL per printed part  -> exports/concept-stl/, exports/parts_manifest.md
    python3 hardware/cad/build.py views      # preview images            -> exports/previews/
    python3 hardware/cad/build.py drawings   # dimensioned sheets        -> exports/drawings/
    python3 hardware/cad/build.py all

OpenSCAD is taken from $OPENSCAD, the PATH, or an AppImage on the Desktop.
Extra -D overrides are passed through:  build.py views -D 'transmission="gear"'
Standard library only. Exit code 1 when anything fails.
"""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
EXPORTS = HERE / "exports"


def label_keys():
    """The name label's lettering options: the keys of label_options in config.scad (REQ-CHAT-20261201-001)."""
    m = re.search(r"^label_options\s*=\s*\[(.*?)^\];", (HERE / "config.scad").read_text(), re.S | re.M)
    return re.findall(r'^\s*\["(\w+)"', m.group(1), re.M) if m else []


LABELS = label_keys()

# (part name in main.scad, quantity, material/notes)
PARTS = [
    ("main_body", 1, "PLA or ABS"),
    ("base_plate", 1, "PLA or ABS"),
    ("knob_gear", 2, "PLA or ABS"),
    ("motor_pinion", 2, "PLA or ABS"),
    ("gear_cover", 2, "PLA or ABS; upright on its legs, supports under the rim and inside; the same part on both sides"),
    ("pinion_cap", 2, "PLA or ABS; standing on its spigot, brim"),
    ("clamp_frame", 2, "PLA or ABS; lying on one face"),
    ("clamp_screw", 2, "PLA or ABS; standing on the knob"),
    ("pressure_foot", 2, "PLA or ABS; contact face down"),
    # name label: one of the lettering options (REQ-CHAT-20261201-001)
    *[(f"name_label_{k}", 1, "PLA or ABS; backing on the bed; change filament at 1.2 mm for the letters; one option of the label") for k in LABELS],
]
GEAR_PARTS = []
COUPONS = ["coupon_knob_fit", "coupon_gear_mesh", "coupon_fits", "coupon_motor_pocket", "coupon_snap", "coupon_bezel", "coupon_jack", "coupon_switch", "coupon_thread"]

# name -> (part/view, camera "tx,ty,tz,rx,ry,rz,dist", orthographic?, fit the whole model?)
VIEWS = {
    "assembly": ("assembly", "0,0,20,60,0,25,600", False, True),
    "assembly_open": ("open", "0,0,20,60,0,25,600", False, True),
    "exploded": ("exploded", "0,0,20,68,0,25,800", False, True),
    "install": ("install", "0,0,20,72,0,25,700", False, True),
    "view_front": ("assembly", "0,0,0,90,0,0,600", True, True),
    "view_side": ("assembly", "0,0,0,90,0,90,600", True, True),
    "view_top": ("assembly", "0,0,0,0,0,0,600", True, True),
    "view_bottom": ("assembly", "0,0,0,180,0,0,600", True, True),
    "detail_gear_left": ("open", "-95,-2,45,50,0,20,230", False, False),
    "detail_gear_right": ("open", "95,-2,45,50,0,-20,230", False, False),
    "detail_cyd": ("assembly", "0,-32,42,35,0,0,260", False, False),
    "detail_power": ("assembly", "0,-62,14,82,0,0,260", False, False),
    "detail_label": ("assembly", "0,-62,24,90,0,0,190", True, False),
    "label_options": ("label_options", "0,0,0,0,0,0,300", True, True),
    # clamps (docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md, section 9)
    "clamp_installed": ("clamp_clamped", "0,0,30,62,0,205,700", False, True),
    "clamp_installed_front": ("clamp_clamped", "0,0,30,62,0,25,700", False, True),
    "clamp_released": ("clamp_off", "0,0,30,62,0,205,700", False, True),
    "clamp_right": ("clamp_clamped", "112,58,43,68,0,125,250", False, False),
    "clamp_left": ("clamp_clamped", "-112,58,43,68,0,235,250", False, False),
    "clamp_underside": ("clamp_clamped", "0,0,0,128,0,200,700", False, True),
    "clamp_rail": ("body_underside", "112,50,40,60,0,140,200", False, False),
    "clamp_section": ("clamp_section", "108,61,40,90,0,0,240", True, False),
    "clamp_section_released": ("clamp_section_released", "108,61,40,90,0,0,240", True, False),
    "clamp_key": ("clamp_key", "117,62,40,90,0,90,130", True, False),
    "clamp_key_released": ("clamp_key_released", "117,62,40,90,0,90,130", True, False),
    "clamp_only": ("clamp_only", "3,0,42,72,0,200,260", False, False),
    "clamp_exploded": ("clamp_exploded", "0,0,45,72,0,205,400", False, True),
    "clamp_print": ("clamp_print", "50,25,15,55,0,25,330", False, True),
    # exploded from several sides (REQ-CHAT-20261128-001)
    "exploded_front": ("exploded", "0,0,20,75,0,0,800", False, True),
    "exploded_back": ("exploded", "0,0,20,70,0,180,800", False, True),
    "exploded_left": ("exploded", "0,0,20,70,0,270,800", False, True),
    "exploded_right": ("exploded", "0,0,20,70,0,90,800", False, True),
    "exploded_top": ("exploded", "0,0,20,0,0,0,800", False, True),
    "exploded_below": ("exploded", "0,0,20,130,0,30,800", False, True),
    "clamp_exploded_front": ("clamp_exploded", "0,0,45,85,0,0,400", False, True),
    "clamp_exploded_back": ("clamp_exploded", "0,0,45,70,0,135,400", False, True),
    "clamp_exploded_below": ("clamp_exploded", "0,0,45,125,0,215,400", False, True),
}
# The main body revision 3 concept (REQ-CHAT-20261203-013), in the owner's colours: name -> (part, camera, ortho, fit).
R3_VIEWS = {
    "r3_assembly": ("r3_assembly", "0,0,20,60,0,25,600", False, True),
    "r3_front": ("r3_assembly", "0,-40,25,80,0,345,560", False, True),
    "r3_exploded": ("r3_exploded", "0,0,20,68,0,25,800", False, True),
    "r3_body": ("r3_body", "0,-20,20,55,0,25,520", False, True),
    "r3_body_side": ("r3_body", "0,-30,20,75,0,80,420", False, True),
    "r3_body_underside": ("r3_body_underside", "0,-30,10,235,0,20,520", False, True),
}
# every printable part on its own, as it goes on the printer (build.py views writes part_<name>.png)
PART_CAMERA = "0,0,0,55,0,30,300"

# Pairs of solids that must not collide, and pairs that touch on purpose.
CLEAR = [
    ("body", "toy"), ("body", "base"), ("body", "cyd"),
    ("body", "knob_gear"), ("body", "pinion"), ("body", "gear_cover"), ("body", "jack"), ("body", "switch"),
    ("knob_gear", "pinion"), ("knob_gear_turned", "pinion_turned"),
    ("knob_gear", "gear_cover"), ("knob_gear", "motor"), ("pinion", "gear_cover"), ("pinion", "pinion_cap"), ("pinion", "motor"),
    ("gear_cover", "toy"), ("gear_cover", "motor"), ("gear_cover", "pinion_cap"), ("pinion_cap", "motor"),
    ("base", "cyd"), ("base", "motor"), ("base", "jack"), ("base", "switch"), ("base", "toy"),
    ("cyd", "jack"), ("cyd", "switch"), ("cyd", "motor"), ("jack", "switch"), ("jack", "motor"), ("switch", "motor"),
    # clamps: frame in place, half drawn out and off; nut, screw and foot tightened and released
    ("frame_clamped", "toy"), ("frame_clamped", "body"), ("frame_clamped", "gear_cover"), ("frame_clamped", "knob_gear"),
    # half drawn out, the toy (and the body on it) ride eas_ridge_h higher over the jaw's pad
    ("frame_mid", "toy_lifted"), ("frame_mid", "body_lifted"), ("frame_off", "body"), ("frame_off", "toy"),
    ("foot_mid", "body_lifted"), ("foot_mid", "toy_lifted"),
    ("screw_clamped", "frame_clamped"), ("screw_released", "frame_clamped"),
    ("screw_clamped", "foot_clamped"), ("screw_released", "foot_released"),
    ("screw_clamped", "body"), ("screw_clamped", "gear_cover"), ("screw_clamped", "toy"),
    ("foot_clamped", "frame_clamped"), ("foot_released", "frame_clamped"), ("foot_released", "toy"),
    ("foot_clamped", "body"), ("foot_released", "body"), ("foot_clamped", "toy"),
    # the frame sliding on (REQ-CHAT-20261128-001): s mm short of home, toy and body raised as far as the pad lifts them there
    *[(a, b, {"s_test": s}) for s in (1.0, 2.4, 2.9, 3.4, 5.0, 8.0) for a, b in (("frame_s", "body_s"), ("frame_s", "toy_s"), ("foot_s", "body_s"), ("foot_s", "toy_s"))],
    # the gear cover slid on (REQ-CHAT-20261130-001): set back by cover_slide its legs pass the slots, and every point of the slide is clear
    ("cover_slid_up", "body"), *[("cover_slid", b, {"s_test": s}) for s in (0.5, 1.0) for b in ("body", "knob_gear", "pinion")],
    ("cover_slid", "screw_clamped", {"s_test": 1.0}), ("cover_slid", "frame_clamped", {"s_test": 1.0}),
    # name label (REQ-CHAT-20261201-001): every lettering option clear of the microSD recess, the jack and switch nuts and the wall's edges
    ("name_label", "body"), ("name_label", "frame_clamped"), *[("name_label", "label_keepout", {"lbl": k}) for k in LABELS],
]
# Pairs that MUST intersect: retention that only exists if the solids are in each other's way.
HIT = [
    ("screw_pulled", "foot_released", "the foot is captive: the screw pulled 1 mm out of the hanging foot runs into the foot's thread"),
    # the clamp holds the printed body (REQ-CHAT-20261127-001): moved 0.2 mm further than the clamp allows, the body must hit it
    ("body_up", "frame_clamped", "the body lifted 0.2 mm beyond key_z_clr meets the frame's key and shoulders"),
    ("body_fwd", "frame_clamped", "the body slid 0.2 mm beyond key_y_clr toward the user: the U's rear post meets the key"),
    ("body_back", "frame_clamped", "the body slid 0.2 mm beyond key_y_clr away from the user: the U's front post meets the key"),
    ("body_out", "frame_clamped", "the body moved 0.2 mm beyond the gap outward meets the frame's spine (the other clamp stops it the other way)"),
    # the gear cover (REQ-CHAT-20261128-001)
    ("cover_up", "body", "the locked cover lifted 0.2 mm meets the deck with its hooks: it cannot be pulled off"),
    ("cover_fwd", "body", "the cover moved 0.2 mm beyond its gap toward the user meets the slot edges"),
    ("cover_cap_back", "pinion", "the cover moved back (+Y) 0.2 mm beyond the cap's play meets the pinion's hub with the cap: the cap locks the slide"),
    ("cover_left", "body", "the cover moved 0.2 mm beyond its gap to the left meets the slot edges"),
    ("cover_right", "body", "the cover moved 0.2 mm beyond its gap to the right meets the slot edges"),
    ("knob_gear_up", "pinion", "the knob gear lifted 0.55 mm meets the pinion's herringbone teeth: the pinion keeps it down"),
    ("pinion_up", "pinion_cap", "the pinion lifted 0.2 mm beyond its gap meets the cap's hollow: the cap keeps it down"),
    ("name_label_high", "label_keepout", "the name label 2 mm higher than placed meets the keep-out round the microSD recess: the label's fit test is not empty (REQ-CHAT-20261201-001)"),
]
TOUCH = [
    ("body", "motor", "crush ribs of the motor pocket on the motor body (bay_rib)"),
    ("knob_gear", "toy", "grip ribs of the socket on the knob (knob_grip)"),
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


FITS, FORCES = [], []   # filled by run_report: the fit table and the force table


def num(v):
    """A value from OpenSCAD's echo, rounded for the tables."""
    try:
        return f"{float(v):.2f}"
    except ValueError:
        if v.startswith("["):
            return " / ".join(num(x.strip()) for x in v.strip("[]").split(","))
        return v.strip('"')


def run_report():
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "report.echo"
        ok, text = scad("lib/report.scad", out)
        if not ok or not out.exists():
            return None, text
        rows, fits, forces = [], [], []
        for line in out.read_text().splitlines():
            m = re.match(r'ECHO: "CHECK", "(.*?)", (.*), "(PASS|FAIL|INFO)", "(.*)"$', line)
            if m:
                rows.append(m.groups())
            m = re.match(r'ECHO: "FIT", "(.*?)", "(.*?)", (.*), "(.*)"$', line)
            if m:
                fits.append(m.groups())
            m = re.match(r'ECHO: "FORCE", "(.*?)", (.*), "(.*)"$', line)
            if m:
                forces.append(m.groups())
        FITS[:], FORCES[:] = fits, forces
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
        jobs = [(c[0], c[1], c[2] if len(c) > 2 else {}, ()) for c in CLEAR] + [(a, b, {}, (w,)) for a, b, w in TOUCH] + [(a, b, {}, ("HIT", w)) for a, b, w in HIT]
        for a, b, defs, why in jobs:
            out = Path(tmp) / "x.stl"
            if out.exists():
                out.unlink()
            _, text = scad("lib/interference.scad", out, {"a": a, "b": b, **defs}, ["--export-format=binstl"])
            if defs:
                a, b = a + "".join(f" ({k[0]}={v})" for k, v in defs.items()), b
            if "ERROR" in text and "empty" not in text.lower():
                results.append((a, b, "ERROR", text.strip().splitlines()[-1][:80]))
                continue
            vol = 0.0 if ("empty" in text.lower() or not out.exists()) else stl_volume(out)
            empty = vol < 0.05     # mm^3: faces that only touch leave zero-volume slivers (was 0.5, which let a 0.06 mm overlap of frame and ear pass)
            if why and why[0] == "HIT":
                results.append((a, b, f"HIT (required), {vol:.1f} mm^3" if not empty else "NO HIT", why[1]))
                continue
            if not empty and not why:
                results.append((a, b, "COLLISION", f"{vol:.1f} mm^3"))
                continue
            if why:   # an intended contact that has gone (a grip that no longer reaches) is a failure, not a pass
                results.append((a, b, "TOUCH (intended)" if not empty else "NO CONTACT", why[0]))
            else:
                results.append((a, b, "CLEAR" if empty else "COLLISION", ""))
    return results

FROZEN_FILE = HERE / "frozen_parts.json"


def frozen_parts():
    """Parts the owner has printed and will not print again: {name: {sha256, commit, printed, note}}."""
    if not FROZEN_FILE.exists():
        return {}
    return {k: v for k, v in json.loads(FROZEN_FILE.read_text()).items() if not k.startswith("_")}


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def check_frozen(stl_dir=None):
    """[(part, ok, text)]: each printed part, exported now, compared with what was printed."""
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        for name, rec in frozen_parts().items():
            out = Path(stl_dir) / f"CONCEPT_{name}.stl" if stl_dir else Path(tmp) / f"{name}.stl"
            if not stl_dir:
                ok, text = scad("main.scad", out, {"part": name}, ["--export-format=binstl"])
                if not ok or not out.exists():
                    rows.append((name, False, "did not export: " + text.strip().splitlines()[-1][:80]))
                    continue
            same = out.exists() and sha256(out) == rec["sha256"]
            rows.append((name, same, f"as printed ({rec['commit']}, {rec['printed']})" if same else
                         f"CHANGED: no longer the part printed from {rec['commit']} on {rec['printed']}. Undo the change, or agree with the owner to print it again and update frozen_parts.json"))
    return rows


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
    lines += ["", "## Fits and play of the major parts", "",
              "Nominal gaps between mating parts, from `config.scad` (millimetres; negative = interference). The printed parts can differ by a tenth or two.",
              "", "| Part | Fit | Value | Note |", "|---|---|---|---|"]
    lines += [f"| {g} | {n} | {num(v)} | {note} |" for g, n, v, note in FITS]
    lines += ["", "## Forces (estimates)", "",
              "Typical material values (ABS), friction 0.25 in the clamp thread and 0.3 elsewhere; nothing here is measured.",
              "", "| Force | Value | Note |", "|---|---|---|"]
    lines += [f"| {n} | {num(v)} | {note} |" for n, v, note in FORCES]
    lines += ["", "## Interference test", "",
              "Each pair of solids is intersected in the assembled position (right-hand side; the left is its mirror image). "
              "Reference solids (toy, board, motor, jack, switch) are envelopes built from the values in `config.scad`. Surfaces that only touch (shoe on the toy, jaw under the toy, foot on the toy) have no common volume and count as clear. The clamp frame is tested in place, half drawn out and off; screw and foot tightened and released, with the screw's thread in mesh with the frame's. The gear pair is tested in two rotation phases (`*_turned`: both gears a quarter tooth pitch further on). Pairs marked HIT must intersect: they prove a retention (the screw pulled further out of the hanging foot must run into it; the main body moved 0.2 mm beyond any of the clamp's gaps must run into the lock foot or the frame). An intended contact (TOUCH) that comes out clear fails as NO CONTACT: a grip that no longer reaches is an error, not a clearance.",
              "", "| A | B | Result | Note |", "|---|---|---|---|"]
    for a, b, res, note in inter:
        lines.append(f"| {a} | {b} | {res} | {note} |")
        if res in ("COLLISION", "ERROR", "NO HIT", "NO CONTACT"):
            failed = True
            print("FAIL interference", a, b, res, note)
    frozen = check_frozen()
    lines += ["", "## Printed parts (frozen)", "",
              "Parts the owner has printed and will not print again (`frozen_parts.json`). Each is exported now and compared byte for byte with the STL it was printed from; every other part is designed to fit these as they are.",
              "", "| Part | Result |", "|---|---|"]
    for name, ok, note in frozen:
        lines.append(f"| {name} | {'PASS' if ok else 'FAIL'}: {note} |")
        if not ok:
            failed = True
            print("FAIL frozen part", name, note)
    n_pass = sum(1 for r in rows if r[2] == "PASS")
    n_clear = sum(1 for r in inter if r[2] == "CLEAR")
    summary = f"{n_pass} checks passed, {sum(1 for r in rows if r[2] == 'FAIL')} failed; {n_clear} pairs clear, " \
              f"{sum(1 for r in inter if r[2].startswith('TOUCH'))} intended contacts, {sum(1 for r in inter if r[2].startswith('HIT'))} of {len(HIT)} required hits, {sum(1 for r in inter if r[2] in ('COLLISION', 'ERROR', 'NO HIT', 'NO CONTACT'))} failures; " \
              f"{sum(1 for r in frozen if r[1])} of {len(frozen)} printed parts unchanged"
    lines += ["", f"**Summary:** {summary}.", ""]
    if not EXTRA:
        (HERE / "documentation/clearance_report.md").write_text("\n".join(lines))
    print("check:", summary)
    return not failed


def cmd_parts():
    out_dir = EXPORTS / "concept-stl"
    out_dir.mkdir(parents=True, exist_ok=True)
    gear = False
    ok_all = True
    todo = PARTS + (GEAR_PARTS if gear else []) + [(c, 1, "test coupon") for c in COUPONS]
    # a part that is no longer in the list must not stay in the folder to be printed by mistake
    wanted = {f"CONCEPT_{n}.stl" for n, _, _ in todo}
    for old in out_dir.glob("CONCEPT_*.stl"):
        if old.name not in wanted:
            old.unlink()
            print(f"removed {old.name}: no longer a part")
    frozen = frozen_parts()
    rows = []
    for name, qty, note in todo:
        out = out_dir / f"CONCEPT_{name}.stl"
        ok, text = scad("main.scad", out, {"part": name}, ["--export-format=binstl"])
        m = re.search(r"Status:\s+(\w+)", text)
        good = ok and out.exists() and out.stat().st_size > 200 and (m is None or m.group(1) == "NoError")
        print(f"{'ok  ' if good else 'FAIL'} {name:24s} x{qty}  {out.stat().st_size // 1024 if out.exists() else 0:5d} KB  {note}")
        if not good:
            print(text[-600:])
            ok_all = False
            continue
        rows.append((name, qty, note, stl_volume(out) / 1000, sha256(out)))
    for name, ok, note in check_frozen(out_dir):
        print(f"{'ok  ' if ok else 'FAIL'} printed part {name}: {note}")
        ok_all &= ok
    lines = ["# Printable parts", "",
             "Written by `python3 hardware/cad/build.py parts`; do not edit. The STL files are in `exports/concept-stl/` "
             "(not in git). The hash identifies the exact file: when a part's hash changes in this table, a print of the earlier "
             "file no longer matches the model. Parts marked *printed* are frozen (`frozen_parts.json`).", "",
             "| Part | Qty | Plastic per part, cm3 | Orientation / material | SHA-256 (first 12) | Status |", "|---|---|---|---|---|---|"]
    for name, qty, note, vol, h in rows:
        rec = frozen.get(name)
        status = f"printed ({rec['commit']}, {rec['printed']}), frozen" if rec else ""
        lines.append(f"| {name} | {qty} | {vol:.1f} | {note} | `{h[:12]}` | {status} |")
    (EXPORTS / "parts_manifest.md").write_text("\n".join(lines) + "\n")
    return ok_all


def png(source, out, defs, camera, ortho, size="1500,1000", extra=None, fit=True):
    args = ["--render=true", f"--imgsize={size}", f"--camera={camera}"] + (["--viewall", "--autocenter"] if fit else []) + (extra or [])
    if ortho:
        args.append("--projection=o")
    return scad(source, out, defs, args)


def cmd_views():
    out_dir = EXPORTS / "previews"
    out_dir.mkdir(parents=True, exist_ok=True)
    ok_all = True
    jobs = list(VIEWS.items()) + [(f"part_{n}", (n, PART_CAMERA, False, True)) for n, _, _ in PARTS]
    for name, (part, camera, ortho, fit) in jobs:
        ok, text = png("main.scad", out_dir / f"{name}.png", {"part": part}, camera, ortho, fit=fit)
        print(f"{'ok  ' if ok else 'FAIL'} {name}")
        if not ok:
            print(text[-600:])
            ok_all = False
    for name, (part, camera, ortho, fit) in R3_VIEWS.items():
        ok, text = png("main.scad", out_dir / f"{name}.png", {"part": part, "look": "owner"}, camera, ortho, fit=fit)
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
