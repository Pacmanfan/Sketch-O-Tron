#!/usr/bin/env python3
"""Fits each lettering option of the name label to the front wall (REQ-CHAT-20261201-001).

    python3 hardware/cad/label_fit.py           # print the table
    python3 hardware/cad/label_fit.py --write   # write it into config.scad (label_options)
    python3 hardware/cad/label_fit.py --check   # exit 1 when config.scad differs from a fresh fit

For each option OpenSCAD exports both lines of lettering at text size 10, and
the wall's keep-outs (modules/name_label.scad, label_keepout_2d). The script
then looks for the longest "Sketch-O-Tron", up to label_len_max, whose backing
clears the keep-outs and can still move PLAY up and down. "3000" is label_line2 as tall and sits label_gap below it.
The label goes in the middle of the heights that fit.

The interference test in build.py check verifies the result in OpenSCAD's own
geometry. Needs shapely; build.py itself uses the standard library only.
"""
import re
import sys
import tempfile
from pathlib import Path

from shapely import affinity
from shapely.geometry import Polygon
from shapely.prepared import prep

import build

HERE = Path(__file__).resolve().parent
# key, title, font name as OpenSCAD knows it (the files are loaded by modules/name_label.scad)
OPTIONS = [
    ("lobster", "Lobster", "Lobster"),
    ("pacifico", "Pacifico", "Pacifico"),
    ("oleo", "Oleo Script Bold", "Oleo Script:style=Bold"),
    ("shrikhand", "Shrikhand", "Shrikhand"),
    ("righteous", "Righteous", "Righteous"),
    ("racing", "Racing Sans One", "Racing Sans One"),
]
LINES = ("Sketch-O-Tron", "3000")
PLAY = 0.2   # mm the label must be free to move up and down from where it goes: margin for the facets of either geometry


def run(body, out):
    src = Path(out).with_suffix(".scad")
    src.write_text(f"include <{HERE}/config.scad>\nuse <{HERE}/modules/name_label.scad>\n{body}\n")
    ok, text = build.scad(str(src), out)
    if not ok:
        sys.exit(f"OpenSCAD failed on {body!r}:\n{text[-800:]}")
    return text


def load_svg(path):
    """OpenSCAD's SVG export (straight segments only) as a shapely shape, Y up."""
    d = " ".join(re.findall(r'd="([^"]*)"', Path(path).read_text(), re.S))
    g = Polygon()
    for sub in re.split(r"[zZ]", d):
        pts = [tuple(map(float, p.split(","))) for p in re.findall(r"-?[\d.e+-]+,-?[\d.e+-]+", sub)]
        if len(pts) >= 3:
            g = g.symmetric_difference(Polygon([(x, -y) for x, y in pts]).buffer(0))
    return g


def params(tmp):
    names = ["label_len_max", "label_line2", "label_margin", "label_join", "label_gap"]
    text = run(f"echo(LABEL = [{', '.join(names)}]);", Path(tmp) / "p.echo")
    out = Path(tmp) / "p.echo"
    m = re.search(r"ECHO: LABEL = \[(.*)\]", out.read_text())
    return dict(zip(names, map(float, m.group(1).split(","))))


def fit(key, font, p, keep, tmp):
    raw = {}
    for s in LINES:
        out = Path(tmp) / f"{key}_{s}.svg"
        run(f'label_line_raw("{font}", "{s}");', out)
        raw[s] = load_svg(out)

    def layout(width):
        l1 = raw[LINES[0]]
        s1 = width / (l1.bounds[2] - l1.bounds[0])
        l1 = affinity.scale(l1, s1, s1, origin=(0, 0))
        dx1 = -(l1.bounds[0] + l1.bounds[2]) / 2
        l2 = raw[LINES[1]]
        s2 = p["label_line2"] * l1.bounds[3] / (l2.bounds[3] - l2.bounds[1])
        l2 = affinity.scale(l2, s2, s2, origin=(0, 0))
        dx2 = -(l2.bounds[0] + l2.bounds[2]) / 2
        dz2 = -(l1.bounds[1] - p["label_gap"] - l2.bounds[3])
        letters = affinity.translate(l1, dx1, 0).union(affinity.translate(l2, dx2, -dz2))
        return letters, (10 * s1, dx1, 10 * s2, dx2, dz2)

    width = p["label_len_max"]
    while width >= 40:
        letters, row = layout(width)
        back = letters.buffer(p["label_join"] + p["label_margin"], 64).buffer(-p["label_join"], 64)
        back = Polygon(back.exterior) if back.geom_type == "Polygon" else back     # fill() in name_label.scad: no holes
        good = [z / 10 for z in range(0, 480) if not keep.intersects(affinity.translate(back, 0, z / 10))]
        if good:
            runs, cur = [], [good[0]]
            for z in good[1:]:
                if z - cur[-1] < 0.15:
                    cur.append(z)
                else:
                    runs.append(cur)
                    cur = [z]
            runs.append(cur)
            best = max(runs, key=len)
            if (best[-1] - best[0]) / 2 < PLAY:
                width -= 0.5
                continue
            z = round(best[len(best) // 2], 1)
            b = affinity.translate(back, 0, z)
            opened = letters.buffer(-0.4, 16).buffer(0.4, 16)
            info = dict(length=width, height=b.bounds[3] - b.bounds[1], bottom=b.bounds[1], top=b.bounds[3],
                        play=(best[-1] - best[0]) / 2, thin=100 * (letters.area - opened.area) / letters.area,
                        pieces=1 if b.geom_type == "Polygon" else len(b.geoms))
            return row + (z,), info
        width -= 0.5
    sys.exit(f"{key}: no length from 40 mm up fits")


def table():
    with tempfile.TemporaryDirectory() as tmp:
        build.OPENSCAD = build.find_openscad()
        p = params(tmp)
        run("label_keepout_2d();", Path(tmp) / "keep.svg")
        keep = prep(load_svg(Path(tmp) / "keep.svg"))
        rows, infos = [], []
        for key, title, font in OPTIONS:
            row, info = fit(key, font, p, keep, tmp)
            rows.append(f'    ["{key}", "{title}", "{font}", {row[0]:.3f}, {row[1]:.3f}, {row[2]:.3f}, {row[3]:.3f}, {row[4]:.3f}, {row[5]:.1f}],')
            infos.append((key, info))
        return rows, infos


def main():
    rows, infos = table()
    for key, i in infos:
        print(f"{key:10s} length {i['length']:5.1f}  height {i['height']:5.2f}  from {i['bottom']:5.2f} to {i['top']:5.2f} above the table"
              f"  room up/down +-{i['play']:.2f}  strokes under 0.8 mm {i['thin']:.1f} %  pieces {i['pieces']}")
    cfg = HERE / "config.scad"
    text = cfg.read_text()
    m = re.search(r"(label_options\s*=\s*\[[^\n]*\n)(.*?)(^\];)", text, re.S | re.M)
    new = "\n".join(rows) + "\n"
    if "--write" in sys.argv:
        cfg.write_text(text[:m.start(2)] + new + text[m.end(2):])
        print("config.scad: label_options written")
    elif "--check" in sys.argv:
        same = m.group(2) == new
        print("label_options", "match a fresh fit" if same else "DIFFER from a fresh fit: run label_fit.py --write")
        sys.exit(0 if same else 1)
    else:
        print("\n".join(rows))


if __name__ == "__main__":
    main()
