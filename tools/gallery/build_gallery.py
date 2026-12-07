#!/usr/bin/env python3
"""Builds the built-in gallery for the memory card (REQ-CHAT-20261205-008, ADR-000212).

From examples/gallery/catalog.json it writes a bundle folder:

    index.tsv        the versioned index the device reads (format below)
    <id>.gray        each picture at the stored size: 8-bit grey, 160 pixels on the
                     long side, aspect kept, in the device's stored image format
                     ("SOTG", width and height as 16-bit little-endian, the pixels
                     row by row, CRC-32 of all of it before, little-endian): the
                     device reads it straight into memory and decodes nothing
    <id>.t.gray      its thumbnail, at most 64 x 48, the same format
    <id>.svg         its line drawing, when examples/gallery/svg/<id>.svg exists (made on
                     a PC by tools/vectorize/vectorize.py, REQ-CHAT-20261205-016, or, for
                     the gallery's own line art, drawn by examples/gallery/make_line_art.py,
                     SOT-GAL-008, where the same file is the picture as well): the
                     picture is flagged "svg", the "lines" look that draws it is
                     recommended first, and its minutes are the drawing's (from
                     examples/gallery/svg/measures.tsv, which records how accurate it is)
    PROVENANCE.md    where every picture comes from (copied from examples/gallery/)

Format 2 (REQ-CHAT-20261205-015). Format 1 had PNG files; decoding one of 160 x 160
on the device needs several large blocks at once and failed there, so the device now
refuses format 1 and asks for the gallery to be built and copied again. Adding or
changing pictures needs only this tool and the card, never new firmware.

and, beside it, an analysis folder (not for the card): references at 480 pixels and
report.md, the score and estimated drawing time of every look of every picture,
from build/debug/sot-art-lab (the device's own conversion pipeline and limits, the
owner's machine). The looks are those the device offers: Lines, Pattern and
Crosshatch (REQ-CHAT-20261205-017; a gallery of an earlier build may name others,
which the device ignores). They are recommended best-scoring first; a showcase
picture's catalog entry lists the looks it demonstrates, which come first (a
retired look named there is skipped). The difficulty is measured on two
conversions that do not depend on the recommendation: detail, the movements of
the Lines look (under 1000: 0, under 4800: 1, else 2), and density, the minutes
of the Pattern look (under 11.9: 0, under 27: 1, else 2); their sum is Easy
(0-1), Medium (2) or Advanced (3-4). The minutes in the index are those of the
first recommended look.

index.tsv (UTF-8, tab-separated, one record per line):

    #sot-gallery <TAB> 2 <TAB> <pictures>
    C <TAB> key <TAB> label
    P <TAB> id <TAB> categories(a,b) <TAB> name <TAB> easy|medium|advanced <TAB> minutes
      <TAB> looks(a,b,c) <TAB> raster|vector|generated <TAB> WxH <TAB> flags(starter,svg)
      <TAB> description <TAB> source <TAB> licence

Vector pictures (SVG) are rasterized here with librsvg; the device sees only grey pixels.
A picture whose file is not in this copy of the repository is left out with a note;
--confirmed-only leaves out every picture whose licence in the catalog starts with
"unconfirmed" (examples/gallery/PROVENANCE.md), for a bundle or a screenshot that is
published.

    python3 tools/gallery/build_gallery.py                     # -> build/gallery, build/gallery-analysis
    python3 tools/gallery/build_gallery.py --copy-to /media/$USER/CARD   # also copies it to CARD/gallery
    python3 tools/gallery/build_gallery.py --confirmed-only --out tmp/gallery-public --analysis tmp/gallery-public-analysis
"""
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import zlib

from PIL import Image, ImageOps

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CATALOG = os.path.join(ROOT, "examples", "gallery", "catalog.json")
SVG_DIR = os.path.join(ROOT, "examples", "gallery", "svg")   # line drawings (tools/vectorize)
STORED = 160                  # ResourceLimits::embedded().maxNormalizedDim
THUMB = (64, 48)              # the library's thumbnail size
REF = 480                     # analysis reference, long side
# Fitted (REQ-CHAT-20261205-017) so that 37 of the 39 pictures keep the difficulty
# they had when it was measured on the Line art and Photo looks, since retired.
DETAIL_STEPS = (1000, 4800)   # movements of the Lines look: the picture's outline detail
# 10.5 and 24 until the Pattern look's marks were drawn at full height (REQ-CHAT-20261205-003):
# its drawings take 13 % longer, and so do the steps, which keeps 37 of the 39 difficulties.
DENSITY_STEPS = (11.9, 27.0)  # minutes of the Pattern look: how much tone there is to fill


def clean(text):
    text = " ".join(str(text).split())
    if not text.isascii():
        raise SystemExit(f"non-ASCII text in the catalog (the touchscreen font): {text!r}")
    return text


def load_svg(path, long_side):
    import gi
    gi.require_version("Rsvg", "2.0")
    from gi.repository import Rsvg
    import cairo
    handle = Rsvg.Handle.new_from_file(path)
    ok, w, h = handle.get_intrinsic_size_in_pixels()
    if not ok:
        raise SystemExit(f"{path}: the SVG has no size")
    scale = long_side / max(w, h)
    W, H = max(1, round(w * scale)), max(1, round(h * scale))
    surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H)
    ctx = cairo.Context(surface)
    ctx.set_source_rgb(1, 1, 1)
    ctx.paint()
    viewport = Rsvg.Rectangle()
    viewport.x, viewport.y, viewport.width, viewport.height = 0, 0, W, H
    handle.render_document(ctx, viewport)
    return Image.frombuffer("RGBA", (W, H), bytes(surface.get_data()), "raw", "BGRA", surface.get_stride(), 1).convert("L")


def load_picture(entry, base):
    path = os.path.normpath(os.path.join(base, entry["file"]))
    if entry["kind"] == "vector":
        return load_svg(path, 4 * REF)
    im = ImageOps.exif_transpose(Image.open(path))
    if im.mode in ("RGBA", "LA", "P"):
        im = im.convert("RGBA")
        white = Image.new("RGBA", im.size, (255, 255, 255, 255))
        im = Image.alpha_composite(white, im)
    return im.convert("L")


def fit(im, box_w, box_h):
    scale = min(box_w / im.width, box_h / im.height, 1.0)
    size = (max(1, round(im.width * scale)), max(1, round(im.height * scale)))
    return im.resize(size, Image.LANCZOS) if size != im.size else im.copy()


def gray_bytes(im):
    """The device's stored image format (core/image/image.cpp grayFileFraming)."""
    im = im.convert("L")
    header = b"SOTG" + struct.pack("<HH", im.width, im.height)
    pixels = im.tobytes()
    return header + pixels + struct.pack("<I", zlib.crc32(pixels, zlib.crc32(header)))


def analyze(lab, bundle, refs, ids):
    run = subprocess.run([lab, "analyze", "--bundle", bundle, "--refs", refs, "--ids", ",".join(ids)],
                         capture_output=True, text=True, check=False)
    if run.returncode != 0:
        raise SystemExit(f"sot-art-lab analyze failed:\n{run.stderr}")
    rows = {}
    lines = run.stdout.strip().split("\n")
    head = lines[0].split("\t")
    for line in lines[1:]:
        r = dict(zip(head, line.split("\t")))
        rows.setdefault(r["id"], []).append(r)
    return rows


def difficulty(by_key):
    detail = int(by_key["lines"]["movements"]) if "lines" in by_key else DETAIL_STEPS[1]
    density = float(by_key["pattern"]["minutes"]) if "pattern" in by_key else DENSITY_STEPS[1]
    points = sum(detail >= t for t in DETAIL_STEPS) + sum(density >= t for t in DENSITY_STEPS)
    return "easy" if points <= 1 else "medium" if points == 2 else "advanced"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "gallery"))
    ap.add_argument("--analysis", default=os.path.join(ROOT, "build", "gallery-analysis"))
    ap.add_argument("--lab", default=os.path.join(ROOT, "build", "debug", "sot-art-lab"))
    ap.add_argument("--copy-to", help="memory card mount point: the bundle is copied to <card>/gallery")
    ap.add_argument("--confirmed-only", action="store_true", help="leave out pictures whose licence is not confirmed")
    args = ap.parse_args()

    catalog = json.load(open(CATALOG))
    if catalog.get("format") != 1:
        raise SystemExit("unknown catalog format")
    base = os.path.dirname(CATALOG)
    keys = [c["key"] for c in catalog["categories"]]
    for d in (args.out, args.analysis):
        if os.path.isdir(d):
            shutil.rmtree(d)
        os.makedirs(d)

    pictures, sizes = [], {}
    for p in catalog["pictures"]:
        if args.confirmed_only and p["license"].startswith("unconfirmed"):
            continue
        if not os.path.isfile(os.path.normpath(os.path.join(base, p["file"]))):
            print(f"{p['id']}: {p['file']} is not in this copy of the repository: left out")
            continue
        pictures.append(p)
    if not pictures:
        raise SystemExit("no pictures")
    for p in pictures:
        for c in p["categories"]:
            if c not in keys:
                raise SystemExit(f"{p['id']}: unknown category {c}")
        im = load_picture(p, base)
        stored = fit(im, STORED, STORED)
        open(os.path.join(args.out, p["id"] + ".gray"), "wb").write(gray_bytes(stored))
        open(os.path.join(args.out, p["id"] + ".t.gray"), "wb").write(gray_bytes(fit(im, *THUMB)))
        fit(im, REF, REF).save(os.path.join(args.analysis, p["id"] + ".png"))
        sizes[p["id"]] = stored.size

    rows = analyze(args.lab, args.out, args.analysis, [p["id"] for p in pictures])
    # The line drawings and their measures (tools/vectorize/vectorize.py, examples/gallery/make_line_art.py).
    measures = {}
    mpath = os.path.join(SVG_DIR, "measures.tsv")
    if os.path.isfile(mpath):
        lines = open(mpath).read().strip().split("\n")
        head = lines[0].split("\t")
        for line in lines[1:]:
            r = dict(zip(head, line.split("\t")))
            measures[r["id"]] = r
    report = ["# Gallery analysis", "",
              "Every look at its start choices, drawn by the device's pipeline on the owner's machine",
              "(559 x 388 units, margin 20), rendered as the stylus line and scored against the picture",
              "(`tools/art_lab/art_lab.cpp`). Minutes: estimated drawing time.", "",
              "Score = 50 x structure + 50 x tone (see the comment at the top of art_lab.cpp); ink and SSIM are",
              "reported for comparison only.", "",
              "| Picture | Look | Score | Structure | Tone | Ink | SSIM | Minutes | Movements |", "|---|---|---:|---:|---:|---:|---:|---:|---:|"]
    index = [f"#sot-gallery\t2\t{len(pictures)}"]
    used = [k for k in keys if any(k in p["categories"] for p in pictures)]
    labels = {c["key"]: c["label"] for c in catalog["categories"]}
    index += [f"C\t{k}\t{clean(labels[k])}" for k in used]
    for p in pictures:
        looks = sorted((r for r in rows[p["id"]] if r["ok"] == "1"), key=lambda r: -float(r["score"]))
        if not looks:
            raise SystemExit(f"{p['id']}: no look could draw it: {rows[p['id']][0]['error']}")
        by_key = {r["look"]: r for r in looks}
        # The looks it demonstrates first (those this firmware has), then the best others.
        shown = sorted((k for k in p.get("showcase_looks", []) if k in by_key), key=lambda k: -float(by_key[k]["score"]))
        rec = (shown + [r["look"] for r in looks if r["look"] not in shown])[:3]
        first = by_key[rec[0]]
        minutes = float(first["minutes"])
        w, h = sizes[p["id"]]
        flags = ["starter"] if p.get("starter") else []
        svg = os.path.join(SVG_DIR, p["id"] + ".svg")
        if os.path.isfile(svg):
            if p["id"] not in measures:
                raise SystemExit(f"{p['id']}: {svg} has no measures in {mpath}: run tools/vectorize/vectorize.py --ids {p['id']} "
                                 f"(the gallery's own line art: examples/gallery/make_line_art.py --measure)")
            m = measures[p["id"]]
            shutil.copy(svg, os.path.join(args.out, p["id"] + ".svg"))
            flags.append("svg")
            # its own drawing first (the look "lines" draws a picture's SVG where it has one),
            # then its two best other looks
            rec = ["lines"] + [k for k in rec if k != "lines"][:2]
            minutes = float(m["minutes"])
            report.append(f"| {p['name']} | lines (SVG, recommended; accuracy {float(m['accuracy']):.1f}, precision {float(m['precision']):.3f}, "
                          f"recall {float(m['recall']):.3f}, off by {float(m['chamfer_mm']):.2f} mm) | - | {float(m['structure']):.3f} | "
                          f"{float(m['tone']):.3f} | - | - | {minutes:.1f} | {m['movements']} |")
        flags = ",".join(flags)
        index.append("\t".join(["P", p["id"], ",".join(p["categories"]), clean(p["name"]), difficulty(by_key), f"{minutes:.1f}",
                                ",".join(rec), p["kind"], f"{w}x{h}", flags, clean(p["description"]), clean(p["source"]), clean(p["license"])]))
        for r in looks:
            mark = " (recommended)" if r["look"] == rec[0] and not os.path.isfile(svg) else ""
            label = r["look"] + (" (the line drawing made on the device)" if r["look"] == "lines" else "")
            report.append(f"| {p['name']} | {label}{mark} | {float(r['score']):.1f} | {float(r['structure']):.3f} | {float(r['tone']):.3f} | "
                          f"{float(r['edges']):.3f} | {float(r['ssim']):.3f} | {float(r['minutes']):.1f} | {r['movements']} |")
    open(os.path.join(args.out, "index.tsv"), "w").write("\n".join(index) + "\n")
    shutil.copy(os.path.join(base, "PROVENANCE.md"), os.path.join(args.out, "PROVENANCE.md"))
    open(os.path.join(args.analysis, "report.md"), "w").write("\n".join(report) + "\n")
    total = sum(os.path.getsize(os.path.join(args.out, f)) for f in os.listdir(args.out))
    print(f"{len(pictures)} pictures, {total // 1024} KB in {args.out}; analysis in {args.analysis}/report.md")

    if args.copy_to:
        dest = os.path.join(args.copy_to, "gallery")
        if os.path.isdir(dest):
            shutil.rmtree(dest)
        shutil.copytree(args.out, dest)
        print("copied to", dest)


if __name__ == "__main__":
    sys.exit(main())
