#!/usr/bin/env python3
"""The gallery's own line art (SOT-GAL-008, REQ-CHAT-20261206-006).

Sixteen pictures in four sets, drawn by the code in `line_art/` as this project's own
work (no third-party material: nothing is downloaded, traced or copied; landmarks are
drawn from general knowledge of their shape):

    One-line classics   house, maze, sailboat, lighthouse     (a single stroke each)
    Vehicles            steam locomotive, vintage car, hot-air balloon, biplane
    Landmarks           Eiffel Tower, Big Ben, Golden Gate Bridge, Mount Fuji
    Seasonal            snowflake, Christmas tree, jack-o'-lantern, heart

Each picture is ONE continuous line that fills the 519 x 348 units inside the machine's
margin, starts at the corner where the stylus enters, and is written as
`svg/<id>.svg` with `data-sot-order="as-written"`: the device draws it as it is (the
Lines look), so nothing is joined on the device and no line crosses blank paper. The
same file is the picture the gallery shows (catalog `file`).

    python3 examples/gallery/make_line_art.py                    # draw all sixteen -> svg/<id>.svg
    python3 examples/gallery/make_line_art.py --only maze,heart  # some
    python3 examples/gallery/make_line_art.py --out tmp/x --preview tmp/x   # elsewhere, with quick PNGs
    python3 examples/gallery/make_line_art.py --measure          # through the device's pipeline -> svg/measures.tsv
    python3 examples/gallery/make_line_art.py --sheets tmp/new-pictures/sheets   # a sheet per picture, a contact sheet
    python3 examples/gallery/make_line_art.py --check            # the committed drawings keep the rules

Drawing needs numpy, scipy and shapely; --measure and --sheets need
build/debug/sot-art-lab (`--lab`), Pillow and librsvg (PyGObject), like the gallery
builder; --check needs only Python.

What --check holds every committed drawing to (SOT-GAL-008): one route (each shape
starts where the one before ended), from the corner, inside the area, at most 400
points a shape, 10 to 25 minutes in measures.tsv, and for the one-line classics that
the stroke never goes back over itself.
"""
import argparse
import json
import math
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SVG_DIR = os.path.join(HERE, "svg")
MEASURES = os.path.join(SVG_DIR, "measures.tsv")
W, H = 519.0, 348.0
MAX_SHAPE = 400
MINUTES = (10.0, 25.0)
SETS = (("classics", "One-Line Classics"), ("vehicles", "Vehicles"), ("landmarks", "Landmarks"), ("seasonal", "Seasonal"))
SOURCE = "Sketch-O-Tron, examples/gallery/make_line_art.py"     # the catalog's `source` of these pictures

sys.path.insert(0, HERE)


BROKEN = []     # sets whose code could not be loaded
NOT_DRAWN = set()   # pictures this run could not draw


def pictures():
    """[(set key, id, name, description, draw function, single stroke)] in gallery order."""
    import importlib
    out = []
    for key, _ in SETS:
        try:
            mod = importlib.import_module("line_art." + key)
        except Exception as e:      # reported, and the run fails at its end
            if key not in BROKEN:
                BROKEN.append(key)
                print(f"line_art/{key}.py could not be loaded: {type(e).__name__}: {e}", file=sys.stderr)
            continue
        for p in mod.PICTURES:
            out.append((key,) + tuple(p) + ((key == "classics"),))
    return out


# ---- drawing ------------------------------------------------------------------------------
def draw(only, out_dir, preview):
    from line_art import engine
    os.makedirs(out_dir, exist_ok=True)
    if preview:
        os.makedirs(preview, exist_ok=True)
    failed = 0
    for key, pid, name, desc, fn, single in pictures():
        if only and pid not in only:
            continue
        try:
            route = fn()
        except engine.ArtError as e:
            print(f"{pid:20s} NOT DRAWN: {e}")
            failed += 1
            NOT_DRAWN.add(pid)      # the file there, if any, is an earlier drawing: not measured
            continue
        problems = engine.check_route(route)
        n = engine.route_length(route)
        again = engine.revisited(route) if single else 0.0
        comment = (f"Sketch-O-Tron gallery line art: {name} ({dict(SETS)[key]}). One continuous line from the corner; "
                   f"original work of this project, drawn by examples/gallery/make_line_art.py")
        shapes, points = engine.write_svg(os.path.join(out_dir, pid + ".svg"), route, name, comment)
        note = "; ".join(problems)
        if single and again > 0.02 * n:
            note += f"; goes back over itself for {again:.0f} units"
        print(f"{pid:20s} {n:8.0f} units  {points:6d} points  {shapes:3d} shapes" + (f"  PROBLEM: {note.strip('; ')}" if note else ""))
        failed += bool(note)
        if preview:
            render(route, os.path.join(preview, pid + ".png"))
    return failed


def render(route, path, px=2):
    """A quick look at a route: the stylus line on the toy's grey (not the device's pipeline)."""
    from PIL import Image, ImageDraw
    s = px * 2
    im = Image.new("L", (int(W * s) + 2, int(H * s) + 2), 205)
    d = ImageDraw.Draw(im)
    d.line([(x * s + 1, y * s + 1) for x, y in route], fill=40, width=max(1, int(round(1.6 * s))), joint="curve")
    im.resize((int(W * px) + 1, int(H * px) + 1), Image.LANCZOS).save(path)
    im.resize((int(W) + 1, int(H) + 1), Image.LANCZOS).save(path[:-4] + ".small.png")     # about the toy's own size


# ---- measuring ----------------------------------------------------------------------------
def rasterize(svg, png, long_side=1920):
    """The picture as the gallery builder rasterizes it (librsvg), for the comparison."""
    import cairo
    import gi
    gi.require_version("Rsvg", "2.0")
    from gi.repository import Rsvg
    handle = Rsvg.Handle.new_from_file(svg)
    ok, w, h = handle.get_intrinsic_size_in_pixels()
    scale = long_side / max(w, h)
    Wp, Hp = max(1, round(w * scale)), max(1, round(h * scale))
    surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, Wp, Hp)
    ctx = cairo.Context(surface)
    ctx.set_source_rgb(1, 1, 1)
    ctx.paint()
    vp = Rsvg.Rectangle()
    vp.x, vp.y, vp.width, vp.height = 0, 0, Wp, Hp
    handle.render_document(ctx, vp)
    surface.write_to_png(png)


def accuracy(r):
    p, rc = float(r["precision"]), float(r["recall"])
    f1 = 2 * p * rc / (p + rc) if p + rc > 0 else 0.0
    return 100 * (0.6 * f1 + 0.2 * float(r["tone"]) + 0.2 * float(r["structure"]))


def measure(only, svg_dir, work, lab):
    """Every drawing through the device's own pipeline (sot-art-lab score-svg), against
    its picture; returns {id: row} and leaves <work>/<id>.drawn.png, the stylus line."""
    os.makedirs(work, exist_ok=True)
    jobs, ids = [], []
    for key, pid, name, desc, fn, single in pictures():
        if only and pid not in only:
            continue
        svg = os.path.join(svg_dir, pid + ".svg")
        if pid in NOT_DRAWN:
            print(f"{pid}: not measured, it was not drawn")
            continue
        if not os.path.isfile(svg):
            print(f"{pid}: {svg} is missing (draw it first)")
            continue
        png = os.path.join(work, pid + ".picture.png")
        rasterize(svg, png)
        jobs.append(f"{svg}\t{png}\t{os.path.join(work, pid + '.drawn.png')}")
        ids.append(pid)
    lst = os.path.join(work, "jobs.tsv")
    open(lst, "w").write("\n".join(jobs) + "\n")
    run = subprocess.run([lab, "score-svg", "--jobs", lst], capture_output=True, text=True)
    if run.returncode != 0:
        raise SystemExit(f"sot-art-lab score-svg failed:\n{run.stderr}")
    lines = run.stdout.strip().split("\n")
    head = lines[0].split("\t")
    rows = {}
    for pid, line in zip(ids, lines[1:]):
        r = dict(zip(head, line.split("\t")))
        if r.get("ok") != "1":
            raise SystemExit(f"{pid}: the device's pipeline refused the drawing: {r.get('error')}")
        rows[pid] = r
    return rows


def merge_measures(rows, singles):
    """The rows of these pictures put into measures.tsv; every other row is kept."""
    head = "id\taccuracy\tprecision\trecall\tchamfer_mm\ttone\tstructure\tminutes\tmovements\tparameters"
    old, order = {}, []
    if os.path.isfile(MEASURES):
        for line in open(MEASURES).read().strip().split("\n")[1:]:
            pid = line.split("\t", 1)[0]
            old[pid] = line
            order.append(pid)
    for pid, r in rows.items():
        params = {"method": "drawn", "by": "examples/gallery/make_line_art.py", "single_stroke": pid in singles}
        old[pid] = (f"{pid}\t{accuracy(r):.1f}\t{float(r['precision']):.3f}\t{float(r['recall']):.3f}\t{float(r['chamfer_mm']):.3f}\t"
                    f"{float(r['tone']):.3f}\t{float(r['structure']):.3f}\t{float(r['minutes']):.1f}\t{r['movements']}\t{json.dumps(params, sort_keys=True)}")
        if pid not in order:
            order.append(pid)
    open(MEASURES, "w").write(head + "\n" + "\n".join(old[p] for p in order) + "\n")


# ---- sheets -------------------------------------------------------------------------------
def font(size):
    from PIL import ImageFont
    for name in ("DejaVuSans.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def read_joins(path):
    """{id: row} of the join rule's report (SOT_JOIN_REPORT of sot_unit_tests): the rows
    of the look "line-art"."""
    lines = open(path).read().strip().split("\n")
    head = lines[0].split("\t")
    out = {}
    for line in lines[1:]:
        r = dict(zip(head, line.split("\t")))
        if r.get("look") == "line-art":
            out[r["picture"]] = r
    return out


def sheets(only, svg_dir, out, lab, joins=None):
    """One sheet per picture (the simulated drawing: the stylus line along the path the
    device plans, at twice the toy's size on screen; beside it the same at about the
    toy's own size and the picture as the touchscreen stores it) and a contact sheet.
    `joins`: the join rule's report, for the blank paper and the bridges of each."""
    from PIL import Image, ImageDraw
    work = os.path.join(out, "work")
    rows = measure(only, svg_dir, work, lab)
    todo = [p for p in pictures() if p[1] in rows]
    big, mid, small = font(30), font(19), font(15)
    tiles = []
    table = ["id\tname\tset\taccuracy\tprecision\trecall\ttone\tstructure\tminutes\tmovements\tlength_m\tblank_paper_u\tbridges\tway_in_u"]
    for key, pid, name, desc, fn, single in todo:
        r = rows[pid]
        drawn = Image.open(os.path.join(work, pid + ".drawn.png")).convert("L")        # 1038 x 696, the toy's grey
        picture = Image.open(os.path.join(work, pid + ".picture.png")).convert("L")
        stored = picture.resize((160, round(160 * picture.height / picture.width)), Image.LANCZOS)
        actual = drawn.resize((drawn.width // 2, drawn.height // 2), Image.LANCZOS)
        Wd, Hd = drawn.size
        sheet = Image.new("L", (Wd + actual.width + 90, Hd + 230), 255)     # room for the facts under the small pictures
        d = ImageDraw.Draw(sheet)
        d.text((30, 18), f"{name}", font=big, fill=0)
        d.text((30, 60), f"{dict(SETS)[key]}  -  {desc}", font=mid, fill=60)
        sheet.paste(drawn, (30, 100))
        d.rectangle((29, 99, 30 + Wd, 100 + Hd), outline=120)
        x = Wd + 60
        d.text((x, 100), "About the toy's own size", font=small, fill=60)
        sheet.paste(actual, (x, 124))
        d.rectangle((x - 1, 123, x + actual.width, 124 + actual.height), outline=120)
        y = 124 + actual.height + 22
        d.text((x, y), "As the touchscreen stores it (160 px, shown x2)", font=small, fill=60)
        sheet.paste(stored.resize((stored.width * 2, stored.height * 2), Image.NEAREST), (x, y + 24))
        d.rectangle((x - 1, y + 23, x + stored.width * 2, y + 24 + stored.height * 2), outline=120)
        y += 24 + stored.height * 2 + 20
        facts = [f"Drawing time (estimate): {float(r['minutes']):.1f} min", f"Movements: {r['movements']}", f"Line: {float(r['length_m']):.1f} m",
                 f"Accuracy: {accuracy(r):.1f}"]
        j = (joins or {}).get(pid)
        if j:
            facts.append(f"Joins over blank paper: {float(j['counted_blank_u']):.0f} units, {j['bridges']} bridges")
        if single:
            facts.append("A single stroke: never goes back over itself")
        for t in facts:
            d.text((x, y), t, font=small, fill=0)
            y += 22
        d.text((30, Hd + 112), "Simulated: the stylus line (0.4 mm) along the path the device's own pipeline plans from the picture's SVG, inside the margin.",
               font=small, fill=90)
        sheet.save(os.path.join(out, pid + ".png"))
        tiles.append((name, f"{float(r['minutes']):.0f} min", actual))
        table.append(f"{pid}\t{name}\t{dict(SETS)[key]}\t{accuracy(r):.1f}\t{float(r['precision']):.3f}\t{float(r['recall']):.3f}\t{float(r['tone']):.3f}\t"
                     f"{float(r['structure']):.3f}\t{float(r['minutes']):.1f}\t{r['movements']}\t{float(r['length_m']):.2f}\t"
                     + (f"{j['counted_blank_u']}\t{j['bridges']}\t{j['way_in_u']}" if j else "\t\t"))
    if tiles:
        cols = 4
        tw, th = tiles[0][2].size
        rows_n = math.ceil(len(tiles) / cols)
        contact = Image.new("L", (cols * (tw + 24) + 24, rows_n * (th + 60) + 70), 255)
        d = ImageDraw.Draw(contact)
        d.text((24, 16), "Sketch-O-Tron: new gallery pictures, simulated drawings", font=big, fill=0)
        for i, (name, mins, im) in enumerate(tiles):
            x, y = 24 + (i % cols) * (tw + 24), 70 + (i // cols) * (th + 60)
            contact.paste(im, (x, y))
            d.rectangle((x - 1, y - 1, x + tw, y + th), outline=120)
            d.text((x, y + th + 8), f"{name}  -  {mins}", font=mid, fill=0)
        contact.save(os.path.join(out, "contact-sheet.png"))
    open(os.path.join(out, "figures.tsv"), "w").write("\n".join(table) + "\n")
    print(f"{len(tiles)} sheets and contact-sheet.png in {out}")
    return rows


# ---- checking the committed drawings ------------------------------------------------------
def listed():
    """The line art as the catalog lists it, in its order: [(set key, id, name, description, single stroke)]."""
    catalog = json.load(open(os.path.join(HERE, "catalog.json")))
    keys = [k for k, _ in SETS]
    out = []
    for p in catalog["pictures"]:
        if p.get("source") != SOURCE:
            continue
        key = next((k for k in p["categories"] if k in keys), None)
        out.append((key, p["id"], p["name"], p["description"], key == "classics", p))
    return out


def check(only):
    """The rules of SOT-GAL-008 on the committed files. Needs Python alone: the pictures
    are those the catalog lists as this tool's; where the drawing code can be loaded
    (numpy, scipy, shapely) the catalog is compared with it as well."""
    from line_art.engine_check import revisited
    measures = {}
    if os.path.isfile(MEASURES):
        lines = open(MEASURES).read().strip().split("\n")
        head = lines[0].split("\t")
        for line in lines[1:]:
            r = dict(zip(head, line.split("\t")))
            measures[r["id"]] = r
    bad = 0
    entries = listed()
    try:
        import numpy, scipy, shapely      # noqa: F401  (what the drawing code needs)
        code = {p[1]: p for p in pictures()}
    except ImportError as e:
        code = None
        print(f"(the catalog is not compared with the drawing code: {e})")
    if code is not None:
        if BROKEN:
            bad += 1
        ids = [e[1] for e in entries]
        if ids != list(code):
            print(f"FAIL: the catalog lists {ids}, the drawing code {list(code)}")
            bad += 1
    if not entries:
        print("FAIL: the catalog lists no line art")
        bad += 1
    for key, pid, name, desc, single, c in entries:
        if only and pid not in only:
            continue
        problems = []
        path = os.path.join(SVG_DIR, pid + ".svg")
        if not os.path.isfile(path):
            print(f"{pid:20s} FAIL: {path} is missing")
            bad += 1
            continue
        text = open(path).read()
        if 'data-sot-order="as-written"' not in text:
            problems.append("not marked as-written")
        if not re.search(r'viewBox="0 0 519 348"', text):
            problems.append("its area is not 519 x 348")
        shapes = []
        for dpath in re.findall(r'<path d="([^"]*)"', text):
            nums = [float(v) for v in re.findall(r"-?\d+(?:\.\d+)?", dpath)]
            shapes.append(list(zip(nums[0::2], nums[1::2])))
        if not shapes:
            problems.append("no shapes")
        else:
            if math.hypot(*shapes[0][0]) > 0.5:
                problems.append(f"starts at {shapes[0][0]}, not at the corner")
            if any(len(s) > MAX_SHAPE for s in shapes):
                problems.append(f"a shape of {max(len(s) for s in shapes)} points")
            gaps = sum(1 for a, b in zip(shapes[:-1], shapes[1:]) if a[-1] != b[0])
            if gaps:
                problems.append(f"{gaps} shapes do not start where the one before ended")
            xs = [x for s in shapes for x, _ in s]
            ys = [y for s in shapes for _, y in s]
            if min(xs) < 0 or min(ys) < 0 or max(xs) > W or max(ys) > H:
                problems.append("leaves the area")
            if max(xs) - min(xs) < 0.95 * W or max(ys) - min(ys) < 0.95 * H:
                problems.append("does not fill the area")
            route = [shapes[0][0]] + [p for s in shapes for p in s[1:]]
            total = sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(route[:-1], route[1:]))
            if single:
                again = revisited(route)
                if again > 0.02 * total:
                    problems.append(f"goes back over itself for {again:.0f} of {total:.0f} units")
        m = measures.get(pid)
        if m is None:
            problems.append("no measures in measures.tsv")
        elif not MINUTES[0] <= float(m["minutes"]) <= MINUTES[1]:
            problems.append(f"{m['minutes']} minutes, outside {MINUTES[0]:.0f}-{MINUTES[1]:.0f}")
        if key is None or c["file"] != f"svg/{pid}.svg" or c["kind"] != "vector":
            problems.append("catalog entry does not name this drawing (file svg/<id>.svg, kind vector) or one of the four sets")
        if code is not None and pid in code and (code[pid][0], code[pid][2], code[pid][3]) != (key, name, desc):
            problems.append("catalog entry's set, name or description is not the drawing code's")
        print(f"{pid:20s} " + ("ok" if not problems else "FAIL: " + "; ".join(problems)))
        bad += bool(problems)
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--only", default="", help="ids, comma-separated")
    ap.add_argument("--out", default=SVG_DIR, help="where the drawings are written (default: examples/gallery/svg)")
    ap.add_argument("--preview", help="also write a quick PNG of each route here")
    ap.add_argument("--measure", action="store_true", help="measure the drawings in --out through the device's pipeline; with the default --out, into measures.tsv")
    ap.add_argument("--sheets", help="write a sheet per picture and a contact sheet here")
    ap.add_argument("--joins", help="with --sheets: the join rule's report (SOT_JOIN_REPORT=<file> sot_unit_tests join_rule_blank_paper), for the blank paper of each")
    ap.add_argument("--check", action="store_true", help="check the committed drawings against the rules")
    ap.add_argument("--no-draw", action="store_true", help="with --measure or --sheets: use the drawings as they are")
    ap.add_argument("--lab", default=os.path.join(ROOT, "build", "debug", "sot-art-lab"))
    ap.add_argument("--work", default=os.path.join(ROOT, "tmp", "line-art"), help="scratch folder of --measure")
    args = ap.parse_args()
    only = [s for s in args.only.split(",") if s]
    if args.check:
        return 1 if check(only) else 0
    failed = 0
    if not args.no_draw:
        failed = draw(only, args.out, args.preview)
    rows = None
    if args.sheets:
        os.makedirs(args.sheets, exist_ok=True)
        rows = sheets(only, args.out, args.sheets, args.lab, read_joins(args.joins) if args.joins else None)
    elif args.measure:
        rows = measure(only, args.out, args.work, args.lab)
    if rows is not None:
        print(f"{'picture':20s} accuracy precision recall  tone  structure minutes movements  metres")
        for pid, r in rows.items():
            mins = float(r["minutes"])
            flag = "" if MINUTES[0] <= mins <= MINUTES[1] else f"   OUTSIDE {MINUTES[0]:.0f}-{MINUTES[1]:.0f} MINUTES"
            print(f"{pid:20s} {accuracy(r):8.1f} {float(r['precision']):9.3f} {float(r['recall']):6.3f} {float(r['tone']):5.3f} {float(r['structure']):10.3f} "
                  f"{mins:7.1f} {int(r['movements']):9d} {float(r['length_m']):7.2f}{flag}")
        if os.path.abspath(args.out) == os.path.abspath(SVG_DIR) and (args.measure or args.sheets):
            merge_measures(rows, {p[1] for p in pictures() if p[5]})
            print("measures.tsv updated")
    return 1 if failed or (BROKEN and not only) else 0


if __name__ == "__main__":
    sys.exit(main())
