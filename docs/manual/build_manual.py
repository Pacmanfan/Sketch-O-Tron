#!/usr/bin/env python3
"""Sketch-O-Tron — rebuilds the pictures of the user manual (docs/manual/img/).

The manual itself (docs/manual/index.html) is written by hand. Its pictures
come from three places, all generated, so they follow the software:

  * the touchscreen: `sketch-o-tron-sim screenshots` (every screen, the simple
    mode by touch, the virtual Etch A Sketch; the gallery screens with the
    bundle of tools/gallery/build_gallery.py, default build/gallery: without
    it the gallery pictures already in img/ are kept);
  * the browser interface: the browser test `tests/web/e2e.mjs` with a
    screenshot folder (needs Node and Chrome);
  * the device itself: rendered with OpenSCAD from hardware/cad/main.scad, with
    the cameras of the CAD previews (hardware/cad/build.py) but in the owner's
    colours (look = "owner" in hardware/cad/config.scad: red body, clamps and
    gears, silver gear covers, black letters on red), then scaled down. The
    previews themselves and the build guide keep a colour per printed part.

    python3 docs/manual/build_manual.py                     rebuild docs/manual/img/
    python3 docs/manual/build_manual.py --cad-only          only the pictures of the device
    python3 docs/manual/build_manual.py --copy-to /media/me/CARD
                                                            also copy the manual to a memory card
                                                            (as the folder "manual" in its root)

Needs a desktop build (default build/debug), Pillow and OpenSCAD ($OPENSCAD,
the PATH or an AppImage on the Desktop, as for hardware/cad/build.py).
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
CADDIR = os.path.join(REPO, "hardware/cad")

# Touchscreen screenshots used by the manual (name in the screenshot folder, without .png).
SCREENS = [
    "wizard-1", "wizard-2", "wizard-3", "wizard-4", "wizard-5", "wizard-6", "wizard-7", "wizard-8",
    "kiosk-1-picture", "kiosk-1-picture-next", "kiosk-2-style", "kiosk-2-style-control",
    "kiosk-3-draw-start-point", "kiosk-3b-start-point", "kiosk-3c-go-to-start", "kiosk-3-draw-erase", "kiosk-3-draw-ready",
    "kiosk-4-drawing", "kiosk-4-drawing-paused", "kiosk-5-finished",
    "kiosk-6-phone-waiting", "kiosk-6-phone-received", "kiosk-7-unlock-confirm", "kiosk-7-full-mode-main",
    "kiosk-look-1", "kiosk-look-2", "kiosk-look-3", "kiosk-look-4", "kiosk-look-5", "kiosk-look-6", "kiosk-look-7", "kiosk-look-8",
    "main-empty", "main-ready", "browser", "detail", "convert-after", "convert-path", "params",
    "prepare-unsaved", "prepare-ready", "manual-no-origin", "manual-origin-set",
    "drawing-running", "drawing-paused", "drawing-completed", "jobs", "import",
    "settings", "settings-machine", "settings-machine-2", "settings-machine-3", "settings-motion", "settings-motion-2",
    "settings-drawing", "settings-display", "settings-network", "settings-storage", "settings-power", "settings-system",
    "diagnostics", "touch-calibration-target", "workbench-drawing", "workbench-completed",
]
# The built-in gallery's screens (need a gallery bundle, see --gallery).
GALLERY_SCREENS = ["kiosk-8-gallery-subjects", "kiosk-8-gallery-pictures", "kiosk-8-gallery-picture"]
# Browser screenshots.
WEB = ["web-dashboard", "web-artwork", "web-converter-path", "web-drawing", "web-manual", "web-settings"]
# Views of the device (names of hardware/cad/build.py VIEWS) -> width in the manual's folder.
CAD = {"assembly": 900, "install": 900, "clamp_installed": 900, "clamp_exploded": 700, "clamp_section": 700,
       "detail_power": 900, "detail_cyd": 700, "detail_gear_left": 700, "exploded": 900}


def run(cmd, **kw):
    print("+", " ".join(cmd))
    subprocess.run(cmd, check=True, cwd=REPO, **kw)


def crop_to_content(im, pad=24):
    """Cuts the empty background around a CAD render (its colour is the corner pixel's)."""
    rgb = im.convert("RGB")
    bg = Image.new("RGB", rgb.size, rgb.getpixel((0, 0)))
    box = ImageChops.difference(rgb, bg).convert("L").point(lambda v: 255 if v > 12 else 0).getbbox()
    if not box:
        return im
    l, t, r, b = box
    return im.crop((max(0, l - pad), max(0, t - pad), min(im.size[0], r + pad), min(im.size[1], b + pad)))


def save_png(src, dst, width=None, palette=False, crop=False):
    im = Image.open(src)
    if crop:
        im = crop_to_content(im)
    if width and im.size[0] > width:
        im = im.resize((width, round(im.size[1] * width / im.size[0])), Image.LANCZOS)
    if im.mode not in ("RGB", "L", "P"):
        im = im.convert("RGB")
    if palette and im.mode == "RGB":   # screenshots and renders: 256 colours look the same at a fraction of the size
        im = im.quantize(colors=256, method=Image.MEDIANCUT, dither=Image.NONE)
    im.save(dst, optimize=True)


def render_cad(out_dir):
    """Renders CAD's views into out_dir in the owner's colours (config.scad look = "owner")."""
    sys.path.insert(0, CADDIR)
    import build as cad
    cad.OPENSCAD = cad.find_openscad()
    cad.EXTRA = ["-D", 'look="owner"']
    for n in CAD:
        part, camera, ortho, fit = cad.VIEWS[n]
        ok, text = cad.png("main.scad", os.path.join(out_dir, n + ".png"), {"part": part}, camera, ortho, fit=fit)
        if not ok:
            sys.exit(f"OpenSCAD failed on {n}:\n{text[-600:]}")
        print("  rendered", n)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", default="build/debug")
    ap.add_argument("--no-web", action="store_true", help="keep the browser screenshots that are there")
    ap.add_argument("--cad-only", action="store_true", help="only the pictures of the device (OpenSCAD)")
    ap.add_argument("--copy-to", help="a memory card's folder: the manual is copied to <folder>/manual")
    ap.add_argument("--gallery", default=os.path.join(REPO, "build", "gallery"),
                    help="a gallery bundle (tools/gallery/build_gallery.py) for the gallery screens")
    args = ap.parse_args()
    gallery = args.gallery if os.path.isfile(os.path.join(args.gallery, "index.tsv")) else ""
    if not gallery and not args.cad_only:
        print(f"no gallery bundle in {args.gallery}: the gallery pictures in img/ are kept")
    sim = os.path.join(REPO, args.build, "sketch-o-tron-sim")
    img = os.path.join(HERE, "img")
    os.makedirs(img, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=os.path.join(REPO, "tmp") if os.path.isdir(os.path.join(REPO, "tmp")) else None) as work:
        if not args.cad_only:
            shots = os.path.join(work, "shots")
            run([sim, "screenshots", "--out", shots] + (["--gallery", gallery] if gallery else []), stdout=subprocess.DEVNULL)
            for n in SCREENS + (GALLERY_SCREENS if gallery else []):
                save_png(os.path.join(shots, n + ".png"), os.path.join(img, n + ".png"))
            if not args.no_web:
                web = os.path.join(work, "web")
                run(["node", "tests/web/e2e.mjs", sim, web], stdout=subprocess.DEVNULL)
                for n in WEB:
                    save_png(os.path.join(web, n + ".png"), os.path.join(img, n + ".png"), width=1000, palette=True)
        cad = os.path.join(work, "cad")
        os.makedirs(cad)
        render_cad(cad)
        for n, w in CAD.items():
            save_png(os.path.join(cad, n + ".png"), os.path.join(img, "cad-" + n + ".png"), width=w, palette=True, crop=True)
    total = sum(os.path.getsize(os.path.join(img, f)) for f in os.listdir(img))
    print(f"{len(os.listdir(img))} pictures, {total / 1024:.0f} KB in {os.path.relpath(img, REPO)}")
    if args.copy_to:
        dst = os.path.join(args.copy_to, "manual")
        if os.path.exists(dst):
            shutil.rmtree(dst)
        shutil.copytree(HERE, dst, ignore=shutil.ignore_patterns("*.py", "__pycache__", "README.md"))
        print("copied to", dst)


if __name__ == "__main__":
    sys.exit(main())
