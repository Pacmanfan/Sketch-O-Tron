#!/usr/bin/env python3
"""Contact sheets of the simple mode's looks, from the simulator's looks tool.

    build/debug/sketch-o-tron-sim looks --out DIR       # every look and control extreme on the
                                                        # four samples, device limits: PNGs + looks.tsv
    python3 docs/ux/looks/make_sheets.py DIR docs/ux/looks

Writes looks-start.png (each look at its start values, 4 samples) and
looks-extremes-<sample>.png (each look's start and control extremes), copies
looks.tsv, and prints the cases whose drawing barely differs from the look's
start (pixel difference under 1 % or the same number of movements).
"""
import csv
import shutil
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

SAMPLES = ["sphere", "mountains", "rings", "sketch_o_tron"]
LOOKS = ["photo", "pattern", "halftone", "one_line", "crosshatch", "line_art", "sketch", "outline_shade"]
W, H = 168, 120


def main(src, dst):
    src, dst = Path(src), Path(dst)
    rows = list(csv.DictReader(open(src / "looks.tsv"), delimiter="\t"))
    tile = lambda r: Image.open(src / r["file"]).convert("L").resize((W, H))
    sheet = Image.new("RGB", (8 * (W + 6) + 6, 4 * (H + 20) + 26), (40, 40, 40))
    d = ImageDraw.Draw(sheet)
    for j, look in enumerate(LOOKS):
        d.text((6 + j * (W + 6), 6), look, fill=(255, 200, 120))
    for i, sample in enumerate(SAMPLES):
        for j, look in enumerate(LOOKS):
            r = next(x for x in rows if x["sample"] == sample and x["look"] == look and x["case"] == "start")
            x0, y0 = 6 + j * (W + 6), 22 + i * (H + 20)
            sheet.paste(tile(r), (x0, y0))
            d.text((x0, y0 + H + 2), "%s %s mv" % (sample, r["movements"]), fill=(220, 220, 220))
    sheet.save(dst / "looks-start.png")
    for sample in ("sphere", "rings"):
        rs = [x for x in rows if x["sample"] == sample]
        cols = max(len([x for x in rs if x["look"] == look]) for look in LOOKS)
        sheet = Image.new("RGB", (cols * (W + 6) + 6, 8 * (H + 20) + 6), (40, 40, 40))
        d = ImageDraw.Draw(sheet)
        for i, look in enumerate(LOOKS):
            for j, r in enumerate([x for x in rs if x["look"] == look]):
                x0, y0 = 6 + j * (W + 6), 6 + i * (H + 20)
                sheet.paste(tile(r), (x0, y0))
                d.text((x0, y0 + H + 2), "%s:%s %s" % (look, r["case"], r["movements"]), fill=(220, 220, 220))
        sheet.save(dst / ("looks-extremes-%s.png" % sample))
    if src != dst:
        shutil.copy(src / "looks.tsv", dst / "looks.tsv")

    def diff(a, b):
        m = ImageChops.difference(Image.open(src / a["file"]).convert("L"), Image.open(src / b["file"]).convert("L")).point(lambda v: 255 if v > 40 else 0)
        return sum(m.histogram()[255:]) / (m.size[0] * m.size[1])

    for sample in SAMPLES:
        for look in LOOKS:
            rs = [r for r in rows if r["sample"] == sample and r["look"] == look]
            start = next(r for r in rs if r["case"] == "start")
            for r in rs:
                if r is not start and (r["movements"] == start["movements"] or diff(start, r) < 0.01):
                    print("barely different: %s %s %s (%s vs %s movements)" % (sample, look, r["case"], r["movements"], start["movements"]))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
