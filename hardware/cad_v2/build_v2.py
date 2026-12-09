#!/usr/bin/env python3
"""Sketch-O-Tron V2 mechanical redesign: checks, calculations and previews (SOT-MECH-011).

    python3 hardware/cad_v2/build_v2.py check    # tags, V1 mirrors, firmware values, calculations, renders, no printables, V1 frozen parts
    python3 hardware/cad_v2/build_v2.py views    # reference / layout previews -> exports/previews/v2_*.png
    python3 hardware/cad_v2/build_v2.py renders [name ...]   # the concept model's pictures -> exports/renders/v2_*.png
    python3 hardware/cad_v2/build_v2.py stl [part ...]       # every body of the concept -> exports/concept-stl/CONCEPT_V2_*.stl
    python3 hardware/cad_v2/build_v2.py print [part ...]     # the print set, each part lying on the bed -> exports/print/V2_*.stl
    python3 hardware/cad_v2/build_v2.py all                  # check, views, renders (not stl)

V2 is a concept beside the frozen V1 model (hardware/cad/): reference geometry, a layout study, calculations
and, since 2026-12-07, the complete concept model (assembly_v2.scad) drawn on assumed values where the
measurements of documentation/measurements_required.md are missing (the [A] tag, documentation/assumptions_v2.md).
The owner asked for the models as STL files
(2026-12-08, REQ-CHAT-20261208-002): `stl` exports every body of the concept, where it sits in the machine, into
exports/concept-stl/ (not in git; its README.txt is written with them) under the name CONCEPT_V2_<part>.stl.
They are the concept's shapes, on assumed values, with no print orientation, split or tolerance worked out.
The owner then asked for the models in a printable state (2026-12-08, REQ-CHAT-20261208-003: a Bambu X1C,
PLA, no AMS; gauges first). `print` exports the print set into exports/print/ (not in git; its README.txt is
written with them) as V2_<part>.stl, each part turned into its print orientation and lying on the bed, and checks
each: a closed surface, inside the X1C's build volume, and no overhang that needs support unless the part's entry
names the hidden faces its supports may touch. The gauges come first: they check on the real toy and motor the
values the parts rest on.
`check` fails on any other STL, 3MF, AMF or G-code under hardware/cad_v2/, and it exports V1's frozen parts through
V1's own build script and compares them with the hashes of what the owner printed
(hardware/cad/frozen_parts.json), so V2 work cannot move a printed part.

`renders` uses Pillow when it is installed (smoothing, cropping, a soft shadow); without it the pictures are
OpenSCAD's own. `check` needs the standard library only.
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
RENDERS = HERE / "exports" / "renders"
CONCEPT_STL = HERE / "exports" / "concept-stl"   # the concept's bodies as STL files (`stl`); git ignores the directory
STL_PREFIX = "CONCEPT_V2_"
STL_README = "README.txt"
PRINT_DIR = HERE / "exports" / "print"           # the print set (`print`); git ignores the directory
PRINT_PREFIX = "V2_"
# Scratch files (temporary STLs, echo logs, V1's frozen-part exports) go to the repository's tmp/, not the system's
SCRATCH = ROOT / "tmp" / "cad_v2"
SCRATCH.mkdir(parents=True, exist_ok=True)
tempfile.tempdir = str(SCRATCH)

TAGS = "VRPADFC"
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
        cmd += ["-D", f"{k}={v}" if isinstance(v, RawValue) or not isinstance(v, str) else f'{k}="{v}"']
    r = subprocess.run(cmd, capture_output=True, text=True)
    text = r.stdout + r.stderr
    return r.returncode == 0 and "ERROR" not in text and "WARNING" not in text, text


class RawValue(str):
    """An OpenSCAD value passed as written (true, false, a number), not as a string."""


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


CALC_INTRO = """# V2 motor, gear and fastener calculations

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
  by d adds about 2 d tan(20 deg) at the pitch circle;
* a screw's reach into its insert = the length of the screw inside the insert, from where the screw begins
  (its head's bearing face, a countersunk head's top, a set screw's outer end) and its length (section 8;
  the model itself checks each insert's hole, its wall and the screw's path: scene "check").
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


CONCEPT_SCENES = [("assembled", {}), ("display", {}), ("open", {}), ("nest", {}), ("exploded", {}), ("internals", {}),
                  ("section", {"cut": "knob"}), ("section", {"cut": "mid"}), ("section", {"cut": "stand", "stand": 55})]
# scene "check": the volume two groups of parts share must be empty (assembly_v2.scad says what each compares)
CONCEPT_CHECKS = {
    "window": "nothing stands over the drawing window",
    "toy": "the toy's body touches no part",
    "knobs": "the knobs touch nothing (the sockets have their clearance)",
    "gears": "the gears turn free of the body",
    "mesh": "the knob gears and the pinions mesh without their teeth touching",
    "drive": "motors, carriers and pinions clear the body and the stowed kickstand",
    "inside": "the display board and the modules fit inside",
    "panels": "the power button, the USB socket and the jack clear the body, the motors, the board, the modules and the kickstand",
    "locks": "the hood's fasteners sit in their bores and counterbores",
    "cables": "the cables' routes are free",
    "stand": "the kickstand swings free from stowed to open (five positions), round its pin and its magnets",
    "table": "on its kickstand, only the chin's dome feet and the foot edge's sleeve reach the table",
    "flat": "lying flat, only the feet reach the table",
    "hood_off": "the hood lifts straight off",
    "toy_out": "the toy lifts straight out with its knob gears",
    "motor_out": "a motor cartridge leaves downward with its pinion",
    "inserts": "every insert's hole is clear for the insert (lib/parts_v2.scad: fasteners())",
    "insert_walls": "every insert has its wall of printed material round it",
    "screws": "no screw meets printed material outside its clearance and insert holes: none cuts its own thread or bottoms",
    "magnets": "every magnet's pocket has its wall and its floor (lib/parts_v2.scad: magnets())",
}


def stl_facts(path):
    """(triangles, lowest corner, highest corner) of a binary STL; None when the file is not one."""
    import struct
    data = path.read_bytes()
    if len(data) < 84:
        return None
    n = struct.unpack_from("<I", data, 80)[0]
    if n == 0 or len(data) != 84 + 50 * n:
        return None
    lo, hi = [1e9] * 3, [-1e9] * 3
    for i in range(n):
        v = struct.unpack_from("<9f", data, 84 + 50 * i + 12)
        for k in range(9):
            lo[k % 3], hi[k % 3] = min(lo[k % 3], v[k]), max(hi[k % 3], v[k])
    return n, lo, hi


def stl_edges(path):
    """(open, touching) edges of a binary STL: an edge of one triangle or of an odd number is a hole in the
    surface; an edge of four or more is a line along which surfaces of the body touch."""
    import struct
    from collections import Counter
    data = path.read_bytes()
    edges = Counter()
    for i in range(struct.unpack_from("<I", data, 80)[0]):
        v = struct.unpack_from("<9f", data, 84 + 50 * i + 12)
        a, b, c = v[0:3], v[3:6], v[6:9]
        for p, q in ((a, b), (b, c), (c, a)):
            edges[(p, q) if p < q else (q, p)] += 1
    return sum(1 for k in edges.values() if k % 2), sum(1 for k in edges.values() if k > 2 and k % 2 == 0)


def stl_box(path):
    """Bounding box of a binary STL, as text (where an interference is)."""
    n, lo, hi = stl_facts(path) or (0, [0] * 3, [0] * 3)
    return f"{n} triangles, X {lo[0]:.1f}..{hi[0]:.1f}, Y {lo[1]:.1f}..{hi[1]:.1f}, Z {lo[2]:.1f}..{hi[2]:.1f}"


def check_concept():
    """The concept model: every scene evaluates without an error or warning, and the interference checks
    find no shared volume. Also returns the model's own figures (its STAND and HEIGHTS lines)."""
    rows, figures = [], []
    with tempfile.TemporaryDirectory() as tmp:
        for scene, defs in CONCEPT_SCENES:
            tag = scene + ("/" + str(defs["cut"]) if defs else "")
            ok, text = scad("assembly_v2.scad", Path(tmp) / "scene.stl", dict(defs, scene=scene), ["--export-format=binstl"])
            rows.append((f"scene {tag}", ok, "evaluates" if ok else text.strip()[-300:]))
            if scene == "assembled":
                figures = re.findall(r'ECHO: "((?:STAND|HEIGHTS|DRIVE) .*)"', text)
        for chk, what in CONCEPT_CHECKS.items():
            out = Path(tmp) / f"chk_{chk}.stl"
            out.unlink(missing_ok=True)
            ok, text = scad("assembly_v2.scad", out, {"scene": "check", "chk": chk}, ["--export-format=binstl"])
            empty = "top level object is empty" in text or not out.exists() or out.stat().st_size <= 84
            bad = re.findall(r"(?:ERROR|WARNING):.*", text.replace("ERROR: Current top level object is empty.", ""))
            if bad:
                rows.append((f"check {chk}", False, bad[0][:300]))
            elif empty:
                rows.append((f"check {chk}", True, what))
            else:
                rows.append((f"check {chk}", False, f"NOT TRUE: {what}. Shared volume: {stl_box(out)}"))
    return rows, figures


def concept_parts():
    """The bodies of the concept, as assembly_v2.scad lists them: ([name, group, what], ...), or (None, why)."""
    import json
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "parts.echo"
        ok, text = scad("assembly_v2.scad", out, {"scene": "parts"})
        found = re.search(r"^ECHO: PARTS = (\[.*\])$", out.read_text() if out.exists() else "", re.M)
    if not ok or not found:
        return None, text.strip()[-300:]
    try:
        parts = json.loads(found.group(1))
    except ValueError as error:
        return None, f"the list of parts is not readable: {error}"
    names = [p[0] for p in parts]
    bad = [n for n in names if not re.fullmatch(r"[a-z0-9_]+", n)] + sorted({n for n in names if names.count(n) > 1})
    if bad or any(len(p) != 3 or p[1] not in STL_GROUPS for p in parts):
        return None, "the list of parts has a name twice, a name that is no file name, or an unknown group: " + ", ".join(bad)
    return parts, ""


def print_list():
    """The print set, as assembly_v2.scad lists it (scene "prints"): ([name, group, count, orientation, supports,
    what], ...), or (None, why)."""
    import json
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "prints.echo"
        ok, text = scad("assembly_v2.scad", out, {"scene": "prints"})
        found = re.search(r"^ECHO: PRINT = (\[.*\])$", out.read_text() if out.exists() else "", re.M)
    if not ok or not found:
        return None, text.strip()[-300:]
    try:
        parts = json.loads(found.group(1))
    except ValueError as error:
        return None, f"the print list is not readable: {error}"
    names = [p[0] for p in parts]
    bad = [n for n in names if not re.fullmatch(r"[a-z0-9_]+", n)] + sorted({n for n in names if names.count(n) > 1})
    if bad or any(len(p) != 6 or p[1] not in PRINT_GROUPS or not isinstance(p[2], int) or p[2] < 1 for p in parts):
        return None, "the print list has a name twice, a name that is no file name, an unknown group or a bad count: " + ", ".join(bad)
    return parts, ""


def config_value(name):
    """A number or a list of numbers assigned in config_v2.scad."""
    found = re.search(rf"^{name}\s*=\s*([^;]+);", CONFIG.read_text(), re.M)
    return eval(found.group(1).replace("[", "(").replace("]", ")"), {}) if found else None


def stl_read(path):
    """The triangles of a binary STL: [(a, b, c), ...] with a, b, c (x, y, z) tuples."""
    import struct
    data = path.read_bytes()
    n = struct.unpack_from("<I", data, 80)[0]
    return [(v[0:3], v[3:6], v[6:9]) for v in (struct.unpack_from("<9f", data, 84 + 50 * i + 12) for i in range(n))]


def stl_write(path, tris):
    import struct
    out = bytearray(b"Sketch-O-Tron V2 print set".ljust(80, b" ")) + struct.pack("<I", len(tris))
    for a, b, c in tris:
        u = [b[k] - a[k] for k in range(3)]
        w = [c[k] - a[k] for k in range(3)]
        n = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]]
        ln = sum(x * x for x in n) ** 0.5 or 1.0
        out += struct.pack("<12fH", *(x / ln for x in n), *a, *b, *c, 0)
    path.write_bytes(bytes(out))


def place_on_bed(path):
    """Moves a part onto the bed: its lowest point to Z = 0, its footprint centred on X = Y = 0. Returns its size."""
    tris = stl_read(path)
    lo = [min(p[k] for t in tris for p in t) for k in range(3)]
    hi = [max(p[k] for t in tris for p in t) for k in range(3)]
    d = [-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2]]
    stl_write(path, [tuple(tuple(p[k] + d[k] for k in range(3)) for p in t) for t in tris])
    return [hi[k] - lo[k] for k in range(3)]


def overhangs(path, limit, bridge, bed_tol=0.25):
    """Downward faces of a part lying on the bed (Z = 0) that are steeper than `limit` degrees from the vertical,
    grouped into connected regions: [(area mm2, flat, span, lo, hi), ...], largest first. `flat`: the region is
    level (a ceiling); `span` is about how far it reaches from its edge to its edge (4 A / L, A its area and L its
    boundary), what a bridge over it would have to cross."""
    import math
    from collections import defaultdict
    tris = stl_read(path)
    # a face at the limit itself prints (a 45 degree chamfer or a teardrop's point); one degree is allowed for
    # the facets of round shapes
    cz = -math.sin(math.radians(limit + 1.0))
    over = []
    for i, (a, b, c) in enumerate(tris):
        u = [b[k] - a[k] for k in range(3)]
        w = [c[k] - a[k] for k in range(3)]
        n = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]]
        ln = math.sqrt(sum(x * x for x in n))
        if ln < 1e-12 or n[2] / ln >= cz:
            continue
        if max(a[2], b[2], c[2]) < bed_tol:       # lies on the bed
            continue
        over.append((i, ln / 2, n[2] / ln))
    key = lambda p: (round(p[0], 3), round(p[1], 3), round(p[2], 3))   # noqa: E731
    parent = list(range(len(over)))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    seen = {}
    for j, (i, _, _) in enumerate(over):
        for p in tris[i]:
            k = key(p)
            if k in seen:
                parent[find(j)] = find(seen[k])
            else:
                seen[k] = j
    groups = defaultdict(list)
    for j in range(len(over)):
        groups[find(j)].append(j)
    regions = []
    for members in groups.values():
        area = sum(over[j][1] for j in members)
        level = sum(over[j][1] for j in members if over[j][2] < -0.995)
        edges = defaultdict(int)
        for j in members:
            a, b, c = (key(p) for p in tris[over[j][0]])
            for e in ((a, b), (b, c), (c, a)):
                edges[tuple(sorted(e))] += 1
        boundary = sum(math.dist(e[0], e[1]) for e, k in edges.items() if k == 1)
        pts = [p for j in members for p in tris[over[j][0]]]
        lo = [min(p[k] for p in pts) for k in range(3)]
        hi = [max(p[k] for p in pts) for k in range(3)]
        regions.append((area, level >= 0.95 * area, 4 * area / boundary if boundary else 0.0, lo, hi))
    regions.sort(key=lambda r: -r[0])
    return regions


def unsupported(regions, bridge, small=25.0):
    """The regions a part that is printed without support cannot have: a sloped overhang larger than `small`
    mm2, or a level one wider than a bridge."""
    return [r for r in regions if (r[0] > small and not r[1]) or (r[1] and r[2] > bridge)]


def check_no_printables():
    """No printable file under hardware/cad_v2/ but the concept's bodies (`stl`): each named as the model's
    list names it, in exports/concept-stl/, beside the README.txt that says what they are."""
    parts, why = concept_parts()
    if parts is None:
        return [("the concept's list of parts", False, why)]
    prints, why = print_list()
    if prints is None:
        return [("the print list", False, why)]
    allowed = {STL_PREFIX + p[0] + ".stl" for p in parts}
    printable = {PRINT_PREFIX + p[0] + ".stl" for p in prints}
    rows, concept, released = [], 0, 0
    for p in sorted(HERE.rglob("*")):
        if p.suffix.lower() not in (".stl", ".3mf", ".amf", ".gcode"):
            continue
        if p.parent == CONCEPT_STL and p.name in allowed:
            concept += 1
            continue
        if p.parent == PRINT_DIR and p.name in printable:
            released += 1
            continue
        rows.append((str(p.relative_to(ROOT)), False, "V2's printable files are the print set exports/print/V2_<part>.stl, written by "
                     "`build_v2.py print` from the model's print list, and the concept's bodies exports/concept-stl/CONCEPT_V2_<part>.stl "
                     "(`build_v2.py stl`); no other (SOT-MECH-011)"))
    if concept and not (CONCEPT_STL / STL_README).is_file():
        rows.append((str(CONCEPT_STL.relative_to(ROOT)), False, f"{concept} concept STL files without the {STL_README} that says what they are: run `build_v2.py stl`"))
    if released and not (PRINT_DIR / STL_README).is_file():
        rows.append((str(PRINT_DIR.relative_to(ROOT)), False, f"{released} print files without the {STL_README} that says how to print them: run `build_v2.py print`"))
    return rows or [("hardware/cad_v2/", True, f"no STL, 3MF, AMF or G-code but {concept} of the concept's {len(parts)} bodies and "
                     f"{released} of the {len(prints)} files of the print set")]


def cmd_check():
    ok = True
    bad, counts = check_tags()
    for b in bad:
        print("FAIL", b)
    ok = ok and not bad
    print("parameter tags:", ", ".join(f"{counts[t]} {t}" for t in TAGS))
    concept, figures = check_concept()
    groups = [("V1 mirror", check_mirrors()), ("firmware", check_firmware()), ("render", check_renders()), ("concept model", concept),
              ("printables", check_no_printables())]
    for title, rows in groups:
        for name, good, note in rows:
            if not good:
                print(f"FAIL {title} {name}: {note}")
                ok = False
        print(f"{title}: {sum(1 for r in rows if r[1])} of {len(rows)} pass")
    for f in figures:
        print("concept model:", f)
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


# The concept model's pictures (brief, section 11). name -> (scene, definitions, camera, orthographic, caption).
# camera: (rx, rz) lets OpenSCAD frame the whole scene from that direction (rx 0 = from above, 90 = level,
# rz 0 = from the front, 90 = from the right); seven numbers are an explicit "tx,ty,tz,rx,ry,rz,distance".
CONCEPT_VIEWS = {
    "v2_three_quarter": ("assembled", {}, (60, 330), False, "Three-quarter view from the front left"),
    "v2_three_quarter_right": ("assembled", {}, (64, 32), False, "Three-quarter view from the front right"),
    "v2_front": ("assembled", {"ground": "true"}, (90, 0), True, "Front"),
    "v2_rear": ("assembled", {"ground": "true"}, (90, 180), True, "Rear"),
    "v2_left": ("assembled", {"ground": "true"}, (90, 270), True, "Left side: power button and USB"),
    "v2_right": ("assembled", {"ground": "true"}, (90, 90), True, "Right side: barrel jack"),
    "v2_top": ("assembled", {}, (0, 0), True, "Top"),
    "v2_bottom": ("assembled", {}, (180, 0), True, "Bottom: the two motor pods with their cartridges, the kickstand panel stowed between them, the sill"),
    "v2_rear_three_quarter": ("assembled", {}, (62, 155), False, "Three-quarter view from the rear"),
    "v2_clamp_open": ("open", {}, (62, 325), False, "Clamping interface: hood lifted off, the toy on its way out"),
    "v2_clamp_nest": ("nest", {}, (48, 160), False, "The toy's nest: bottom plate, locating ribs, side walls"),
    "v2_section_knob": ("section", {"cut": "knob"}, (90, 90), True, "Section through a knob: clamp, gear pair, the owned motor in its pod"),
    "v2_section_mid": ("section", {"cut": "mid"}, (90, 90), True, "Section through the centre line: display, electronics, hood lip"),
    "v2_motor_gears": ("internals", {}, "95,-5,20,52,0,35,330", False, "Motor and gear arrangement (dash and hood removed)"),
    "v2_cable_routing": ("internals", {}, (0, 0), True, "Display board and cable routing (dash and hood removed)"),
    "v2_kickstand_deployed": ("display", {"ground": "true"}, (78, 55), False, "On the kickstand"),
    "v2_kickstand_side": ("display", {"ground": "true"}, (90, 90), True, "On the kickstand, from the right"),
    "v2_kickstand_rear": ("display", {"ground": "true"}, (70, 150), False, "On the kickstand, from behind: the panel, the sill, its cheeks and the centre knuckle"),
    "v2_kickstand_stop": ("section", {"cut": "stand", "stand": 55}, "30,78,-12,90,0,90,175", True, "The opening limit: the panel's tail against the stop rib under the bottom plate (section)"),
    "v2_kickstand_stowed": ("assembled", {}, (128, 205), False, "Kickstand stowed between the motor pods, seen from below and behind"),
    "v2_exploded": ("exploded", {}, (66, 328), False, "Exploded view"),
}
RENDER_SIZE = (2000, 1400)
BACKGROUND = (248, 248, 248)      # OpenSCAD's "Tomorrow" scheme


def polish(path, size):
    """Smooths (the picture was rendered at twice the size), crops to the object and lays a soft shadow under
    it. Needs Pillow; without it the OpenSCAD picture is kept as it is."""
    try:
        from PIL import Image, ImageChops, ImageFilter
    except ImportError:
        return False
    im = Image.open(path).convert("RGB")
    im = im.resize((im.width // 2, im.height // 2), Image.LANCZOS)
    diff = ImageChops.difference(im, Image.new("RGB", im.size, BACKGROUND)).convert("L")
    mask = diff.point(lambda v: 255 if v > 5 else 0)
    box = mask.getbbox()
    if box:
        pad = int(0.06 * max(box[2] - box[0], box[3] - box[1])) + 24
        box = (max(box[0] - pad, 0), max(box[1] - pad, 0), min(box[2] + pad, im.width), min(box[3] + pad, im.height))
        im, mask = im.crop(box), mask.crop(box)
    paper = (244, 241, 235)
    out = Image.new("RGB", im.size, paper)
    shadow = Image.new("L", im.size, 0)
    shadow.paste(mask.filter(ImageFilter.GaussianBlur(4)), (0, 12))
    shadow = shadow.filter(ImageFilter.GaussianBlur(16)).point(lambda v: int(v * 0.30))
    out.paste((120, 112, 100), (0, 0), shadow)
    out.paste(im, (0, 0), mask.filter(ImageFilter.GaussianBlur(0.6)))
    out.save(path, optimize=True)
    return True


def cmd_renders(names=None):
    RENDERS.mkdir(parents=True, exist_ok=True)
    ok_all = True
    todo = {n: v for n, v in CONCEPT_VIEWS.items() if not names or n in names}
    for n in names or []:
        if n not in CONCEPT_VIEWS:
            print("FAIL unknown picture:", n, "(known:", ", ".join(CONCEPT_VIEWS), ")")
            ok_all = False
    for name, (scene, defs, camera, ortho, caption) in todo.items():
        w, h = RENDER_SIZE
        args = ["--render=true", f"--imgsize={2 * w},{2 * h}", "--colorscheme=Tomorrow"]
        if isinstance(camera, str):
            args.append(f"--camera={camera}")
        else:
            args += [f"--camera=0,0,0,{camera[0]},0,{camera[1]},600", "--viewall", "--autocenter"]
        if ortho:
            args.append("--projection=o")
        d = {"scene": scene}
        for k, v in defs.items():
            d[k] = RawValue(v) if v in ("true", "false") else v
        ok, text = scad("assembly_v2.scad", RENDERS / f"{name}.png", d, args)
        if ok:
            polish(RENDERS / f"{name}.png", RENDER_SIZE)
        print(f"{'ok  ' if ok else 'FAIL'} {name}: {caption}")
        if not ok:
            print(text[-600:])
            ok_all = False
    return ok_all


STL_GROUPS = {"body": "Shapes a print would be made from", "trim": "Bright trim", "soft": "Felt and rubber",
              "bought": "Bought parts, drawn for reference", "whole": "The whole machine in one file"}
STL_INTRO = """Sketch-O-Tron V2: the concept model's bodies as STL files
=========================================================

Written by `python3 hardware/cad_v2/build_v2.py stl` (the owner's request of 2026-12-08, REQ-CHAT-20261208-002).
Do not edit these files: change the model (hardware/cad_v2/) and run the command again. The directory is not in git.

WHAT THESE ARE. The shapes of the V2 concept (hardware/cad_v2/documentation/concept_v2.md), one file for each
body, in millimetres. Every file is drawn where the body sits in the machine: load them together and they make
the assembled machine (X across, Y from the front edge toward the drawing window, Z up from the toy's face).

WHAT THESE ARE NOT. The files to print. They are the bodies as they sit in the machine, not turned for the
bed. The print set is hardware/cad_v2/exports/print/ (`build_v2.py print`, with its own README.txt), gauges
first: the model rests on assumed values wherever a measurement is missing
(hardware/cad_v2/documentation/assumptions_v2.md). The current, printed design is V1 (hardware/cad/).

Every file is a closed surface: the command refuses one with a hole. Where two surfaces of a body touch along
a line the file says so below; OpenSCAD does not export the same triangles on every run, so the counts move a
little from run to run while the shape stays the same.
"""


def cmd_stl(names=None):
    """Every body of the concept (or the named ones) as a binary STL in exports/concept-stl/, and the README.txt
    that lists them. A body that does not export, or exports with a warning, fails the command."""
    parts, why = concept_parts()
    if parts is None:
        print("FAIL the concept's list of parts:", why)
        return False
    known = [p[0] for p in parts]
    ok_all = True
    for n in names or []:
        if n not in known:
            print("FAIL unknown part:", n, "(known:", ", ".join(known), ")")
            ok_all = False
    CONCEPT_STL.mkdir(parents=True, exist_ok=True)
    if not names:        # a file of a part the model no longer lists does not stay
        for old in CONCEPT_STL.glob(STL_PREFIX + "*.stl"):
            if old.name[len(STL_PREFIX):-4] not in known:
                old.unlink()
    for name, group, what in parts:
        if names and name not in names:
            continue
        out = CONCEPT_STL / f"{STL_PREFIX}{name}.stl"
        out.unlink(missing_ok=True)
        ok, text = scad("assembly_v2.scad", out, {"scene": "part", "part": name}, ["--export-format=binstl"])
        facts = stl_facts(out) if out.exists() else None
        if not ok or facts is None:
            out.unlink(missing_ok=True)
            print(f"FAIL {name}: {(re.findall(r'(?:ERROR|WARNING):.*', text) or ['no solid was exported'])[0][:300]}")
            ok_all = False
            continue
        n, lo, hi = facts
        holes, touching = stl_edges(out)
        if holes:
            out.unlink()
            print(f"FAIL {name}: the surface is not closed ({holes} edges with a hole beside them)")
            ok_all = False
            continue
        print(f"ok   {out.name}: {n} triangles, {hi[0] - lo[0]:.1f} x {hi[1] - lo[1]:.1f} x {hi[2] - lo[2]:.1f} mm, closed"
              + (f", surfaces touch along {touching} edges" if touching else ""))
    lines = [STL_INTRO]
    for group, title in STL_GROUPS.items():
        rows = []
        for name, g, what in parts:
            path = CONCEPT_STL / f"{STL_PREFIX}{name}.stl"
            facts = stl_facts(path) if g == group and path.exists() else None
            if facts:
                n, lo, hi = facts
                touching = stl_edges(path)[1]
                rows.append(f"  {path.name}\n      {what}\n      {hi[0] - lo[0]:.1f} x {hi[1] - lo[1]:.1f} x {hi[2] - lo[2]:.1f} mm, "
                            f"{n} triangles, {path.stat().st_size / 1e6:.2f} MB; "
                            f"X {lo[0]:.1f} to {hi[0]:.1f}, Y {lo[1]:.1f} to {hi[1]:.1f}, Z {lo[2]:.1f} to {hi[2]:.1f}\n      "
                            + ("closed surface" if not touching else
                               f"closed surface; its surfaces touch along {touching} edges (a slicer may call them non-manifold)"))
        if rows:
            lines += [f"{title} ({len(rows)})", "-" * (len(title) + len(str(len(rows))) + 3), *rows, ""]
    missing = [p[0] for p in parts if not (CONCEPT_STL / f"{STL_PREFIX}{p[0]}.stl").exists()]
    if missing:
        lines += ["NOT EXPORTED (the last run did not write them): " + ", ".join(missing), ""]
    lines += ["Not exported at all: the seam line between hood and dash and the picture on the screen, which are drawn",
              "for the renders only."]
    (CONCEPT_STL / STL_README).write_text("\n".join(lines) + "\n")
    have = len(parts) - len(missing)
    print(f"concept STL files: {have} of {len(parts)} bodies in {CONCEPT_STL.relative_to(ROOT)}/ ({STL_README} lists them)")
    return ok_all and not (missing and not names)


PRINT_GROUPS = {"gauge": "1. Gauges: print and use these first", "part": "2. Parts", "trim": "3. Trim, in silver filament"}
PRINT_INTRO = """Sketch-O-Tron V2: the print set
===============================

Written by `python3 hardware/cad_v2/build_v2.py print` (the owner's request of 2026-12-08, REQ-CHAT-20261208-003:
"let's focus on getting the models into a printable state"). Do not edit these files: change the model
(hardware/cad_v2/) and run the command again. The directory is not in git. How to print and assemble, the
settings and the bought parts: hardware/cad_v2/documentation/print_guide_v2.md. Nothing in this set has been
printed yet: the first print of each part is the test of its file.

PRINTER AND MATERIAL. Bambu Lab X1C, PLA, one colour per print (no AMS): the trim in silver. Every file lies on
the bed in the orientation it is meant to be printed in: import it as it is (Bambu Studio: do not let it
re-orient the part). SUPPORTS: "none" means none at all; otherwise tree supports, from the build plate only,
on the faces named (all of them hidden), and blocked where the entry says so.

GAUGES FIRST. The parts rest on values nobody has measured yet: where the drawing window is, where the knob
axes are, how far apart the motor's screw holes are, where the screen's lit area is
(hardware/cad_v2/documentation/assumptions_v2.md). The gauges check them on the real toy, motor and display
board in about an hour of printing. Report what they show before printing the large parts: a value that is
off changes the parts, and the command writes them again.

  V2_gauge_toy.stl: lay it on the toy's face so that both knobs come up through its two holes. In each of the
  ten slots read the number where the edge shows (whole millimetres; say "between 18 and 19" if it is
  between). EDGE (3): the toy's front edge; WINDOW (3): the drawing window's near edge; W-SIDE (2): the
  window's side edges; SIDE (2): the toy's sides. Also say whether it dropped over both knobs freely, and
  whether it lies flat (a collar at a knob's base would hold it up).
  V2_gauge_motor.stl: put one motor face down on the plate, its boss in the large hole and its body in the
  corner of the two walls. Do four M3 x 6 screws go into the motor through the four holes? Does the boss go
  into the large hole? Does the body fit between the walls without forcing? Press a short M3 insert (3 mm)
  into the trimmed pinion's side hole and a long one (5.7 mm) into the post beside it: do both go in flush
  and straight? Then push the pinion onto the motor's shaft, the flat in its bore to the shaft's flat: does
  it go on by hand and sit without play? An M3 x 6 set screw in its insert must bear on the flat.
  V2_gauge_display.stl: press four short M3 inserts (3 mm) into its posts, lay the display board's screen in
  the pocket and screw the board on with four M3 x 4. With the board running, is the whole lit area of the
  screen inside the opening, with no dark border showing and no lit edge hidden?
"""


def cmd_print(names=None):
    """The print set (or the named parts of it) as binary STLs in exports/print/, each turned into its print
    orientation by the model (scene "print") and moved onto the bed, with the README.txt that lists them.
    Fails on a part that does not export, is not a closed surface, does not fit the build volume, or has an
    overhang that needs support when its entry says it is printed without."""
    prints, why = print_list()
    if prints is None:
        print("FAIL the print list:", why)
        return False
    bed = config_value("bed_size")
    margin = config_value("bed_margin")
    limit = config_value("overhang_max")
    bridge = config_value("bridge_max")
    known = [p[0] for p in prints]
    ok_all = True
    for n in names or []:
        if n not in known:
            print("FAIL unknown print part:", n, "(known:", ", ".join(known), ")")
            ok_all = False
    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    if not names:
        for old in PRINT_DIR.glob(PRINT_PREFIX + "*.stl"):
            if old.name[len(PRINT_PREFIX):-4] not in known:
                old.unlink()
    notes = {}
    for name, group, count, orientation, supports, what in prints:
        if names and name not in names:
            continue
        out = PRINT_DIR / f"{PRINT_PREFIX}{name}.stl"
        out.unlink(missing_ok=True)
        ok, text = scad("assembly_v2.scad", out, {"scene": "print", "part": name}, ["--export-format=binstl"])
        if not ok or stl_facts(out) is None:
            out.unlink(missing_ok=True)
            print(f"FAIL {name}: {(re.findall(r'(?:ERROR|WARNING):.*', text) or ['no solid was exported'])[0][:300]}")
            ok_all = False
            continue
        size = place_on_bed(out)
        holes, touching = stl_edges(out)
        problems = []
        if holes or touching:
            problems.append(f"the surface is not a clean closed solid ({holes} open, {touching} touching edges)")
        room = [bed[k] - 2 * margin for k in range(3)]
        if any(size[k] > room[k] for k in range(3)):
            problems.append(f"{size[0]:.1f} x {size[1]:.1f} x {size[2]:.1f} mm does not fit the build volume less its margin "
                            f"({room[0]:.0f} x {room[1]:.0f} x {room[2]:.0f})")
        regions = overhangs(out, limit, bridge)
        bad = unsupported(regions, bridge)
        if supports == "none" and bad:
            problems += [f"an overhang that needs support: {r[0]:.0f} mm2 {'level, about ' + format(r[2], '.0f') + ' mm across' if r[1] else 'sloped'} "
                         f"at Z {r[3][2]:.1f} to {r[4][2]:.1f}, X {r[3][0]:.0f} to {r[4][0]:.0f}, Y {r[3][1]:.0f} to {r[4][1]:.0f}" for r in bad[:4]]
        supported = sum(r[0] for r in bad)
        notes[name] = (size, supported)
        if problems:
            out.unlink()
            for pr in problems:
                print(f"FAIL {name}: {pr}")
            ok_all = False
            continue
        print(f"ok   {out.name}: {size[0]:.1f} x {size[1]:.1f} x {size[2]:.1f} mm, closed, "
              + ("no support" if not bad else f"supports under {supported / 100:.0f} cm2 of hidden faces"))
    lines = [PRINT_INTRO]
    for group, title in PRINT_GROUPS.items():
        rows = []
        for name, g, count, orientation, supports, what in prints:
            path = PRINT_DIR / f"{PRINT_PREFIX}{name}.stl"
            if g != group or not path.exists():
                continue
            facts = stl_facts(path)
            lo, hi = facts[1], facts[2]
            rows.append(f"  {path.name}  (print {count})\n      {what}\n      {hi[0] - lo[0]:.1f} x {hi[1] - lo[1]:.1f} x {hi[2] - lo[2]:.1f} mm; "
                        f"lies {orientation}\n      supports: " + ("none" if supports == "none" else supports))
        if rows:
            lines += [title, "-" * len(title), *rows, ""]
    missing = [p[0] for p in prints if not (PRINT_DIR / f"{PRINT_PREFIX}{p[0]}.stl").exists()]
    if missing:
        lines += ["NOT WRITTEN (the last run did not export them or refused them): " + ", ".join(missing), ""]
    (PRINT_DIR / STL_README).write_text("\n".join(lines) + "\n")
    print(f"print set: {len(prints) - len(missing)} of {len(prints)} files in {PRINT_DIR.relative_to(ROOT)}/ ({STL_README} lists them)")
    return ok_all and not (missing and not names)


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
    if not args or args[0] not in ("check", "views", "renders", "stl", "print", "all"):
        sys.exit(__doc__)
    prefer_dev_openscad()
    OPENSCAD = V1B.find_openscad()
    print("OpenSCAD:", " ".join(OPENSCAD))
    steps = {"check": [cmd_check], "views": [cmd_views], "renders": [lambda: cmd_renders(args[1:])],
             "stl": [lambda: cmd_stl(args[1:])], "print": [lambda: cmd_print(args[1:])], "all": [cmd_check, cmd_views, cmd_renders]}[args[0]]
    ok = True
    for s in steps:
        ok = s() and ok
    print("RESULT:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
