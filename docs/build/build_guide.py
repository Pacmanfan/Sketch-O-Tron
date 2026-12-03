#!/usr/bin/env python3
"""Sketch-O-Tron — rebuilds the pictures of the build guide (docs/build/img/).

The guide itself (docs/build/index.html) is written by hand. Its pictures are
generated from the design files, so they follow the design:

  * CAD previews and part renders: hardware/cad/exports/previews/
    (python3 hardware/cad/build.py views), cropped and compressed;
  * dimensioned drawings: hardware/cad/exports/drawings/;
  * wiring: hardware/electrical/v3/wiring_diagram.png and layout.png
    (python3 hardware/electrical/v3/wiring.py build);
  * the motor drawing: hardware/models/stepper-motor/stepper_motor.png;
  * with --animate, two animations rendered with OpenSCAD from
    hardware/cad/main.scad: the parts coming together (explode 1 -> 0) and a
    turntable of the finished device (animated WebP).

    python3 docs/build/build_guide.py                pictures only
    python3 docs/build/build_guide.py --animate      also the animations (about 5 minutes)

Needs Pillow; --animate needs OpenSCAD ($OPENSCAD, the PATH or
~/Desktop/OpenSCAD.AppImage) and, without a display, xvfb-run.
"""
import argparse
import math
import os
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
CAD = os.path.join(REPO, "hardware/cad")
PREVIEWS = os.path.join(CAD, "exports/previews")
DRAWINGS = os.path.join(CAD, "exports/drawings")
ELEC = os.path.join(REPO, "hardware/electrical/v3")

# CAD previews: name -> width in the guide (cropped to the model first).
VIEWS = {
    "assembly": 1000, "assembly_open": 1000, "exploded": 1000, "exploded_front": 900, "exploded_below": 900,
    "exploded_top": 900, "install": 900, "view_bottom": 800,
    "detail_gear_left": 800, "detail_cyd": 800, "detail_power": 800,
    "clamp_exploded": 600, "clamp_section": 700, "clamp_key": 600, "clamp_installed": 900, "clamp_released": 900,
    "clamp_print": 800, "label_options": 900,
    "part_main_body": 700, "part_base_plate": 600, "part_knob_gear": 500, "part_motor_pinion": 500,
    "part_gear_cover": 500, "part_pinion_cap": 400, "part_clamp_frame": 500, "part_clamp_screw": 400,
    "part_pressure_foot": 400, "part_name_label_racing": 700,
}
OTHER = [  # (source, name in img/, width)
    (os.path.join(DRAWINGS, "drawing_top.png"), "drawing_top.png", 1200),
    (os.path.join(DRAWINGS, "drawing_front.png"), "drawing_front.png", 1200),
    (os.path.join(DRAWINGS, "drawing_side.png"), "drawing_side.png", 1200),
    (os.path.join(ELEC, "wiring_diagram.png"), "wiring_diagram.png", 1960),
    (os.path.join(ELEC, "layout.png"), "layout.png", 1400),
    (os.path.join(REPO, "hardware/models/stepper-motor/stepper_motor.png"), "stepper_motor.png", 900),
]


def crop_to_content(im, pad=24):
    rgb = im.convert("RGB")
    bg = Image.new("RGB", rgb.size, rgb.getpixel((0, 0)))
    box = ImageChops.difference(rgb, bg).convert("L").point(lambda v: 255 if v > 12 else 0).getbbox()
    if not box:
        return im
    l, t, r, b = box
    return im.crop((max(0, l - pad), max(0, t - pad), min(im.size[0], r + pad), min(im.size[1], b + pad)))


def save_png(src, dst, width=None, crop=False):
    im = Image.open(src)
    if crop:
        im = crop_to_content(im)
    if width and im.size[0] > width:
        im = im.resize((width, round(im.size[1] * width / im.size[0])), Image.LANCZOS)
    im = im.convert("RGB").quantize(colors=256, method=Image.MEDIANCUT, dither=Image.NONE)
    im.save(dst, optimize=True)


def openscad():
    for c in (os.environ.get("OPENSCAD"), shutil.which("openscad"), os.path.expanduser("~/Desktop/OpenSCAD.AppImage")):
        if c and os.path.exists(c):
            cmd = [c]
            if not os.environ.get("DISPLAY") and shutil.which("xvfb-run"):
                cmd = ["xvfb-run", "-a"] + cmd
            return cmd
    sys.exit("OpenSCAD not found: set $OPENSCAD")


def render(cmd, out, camera, defs, size="900,600"):
    args = cmd + [os.path.join(CAD, "main.scad"), "-o", out, "--backend=Manifold", "--render=true", f"--imgsize={size}", f"--camera={camera}"]
    for k, v in defs.items():
        args += ["-D", f'{k}="{v}"' if isinstance(v, str) else f"{k}={v}"]
    subprocess.run(args, check=True, cwd=CAD, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def save_anim(frames, path, ms):
    """An animated WebP, 760 px wide, quality 70 (about half a megabyte)."""
    small = [f.resize((760, round(f.size[1] * 760 / f.size[0])), Image.LANCZOS) for f in frames]
    small[0].save(path, save_all=True, append_images=small[1:], duration=ms, loop=0, quality=70, method=6)


def animate(img):
    cmd = openscad()
    with tempfile.TemporaryDirectory(dir=os.path.join(REPO, "tmp") if os.path.isdir(os.path.join(REPO, "tmp")) else None) as work:
        # The parts come together: explode 1 -> 0, eased, with a pause at both ends.
        frames = []
        n = 24
        for i in range(n + 1):
            e = 0.5 + 0.5 * math.cos(math.pi * i / n)          # 1 .. 0
            out = os.path.join(work, f"a{i:03d}.png")
            render(cmd, out, "0,0,45,64,0,25,800", {"part": "assembly", "explode": round(e, 4), "show_reference": "true"})
            frames.append(Image.open(out).convert("RGB"))
            print(f"  assemble frame {i + 1}/{n + 1}", flush=True)
        seq = [frames[0]] * 8 + frames + [frames[-1]] * 12 + list(reversed(frames))
        save_anim(seq, os.path.join(img, "anim-assemble.webp"), 90)
        # A turntable of the finished device on the toy.
        frames = []
        n = 36
        for i in range(n):
            out = os.path.join(work, f"t{i:03d}.png")
            render(cmd, out, f"0,30,10,62,0,{25 + 360 * i / n:.1f},700", {"part": "assembly", "explode": 0, "show_reference": "true"})
            frames.append(Image.open(out).convert("RGB"))
            print(f"  turntable frame {i + 1}/{n}", flush=True)
        save_anim(frames, os.path.join(img, "anim-turntable.webp"), 110)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--animate", action="store_true")
    args = ap.parse_args()
    img = os.path.join(HERE, "img")
    os.makedirs(img, exist_ok=True)
    for n, w in VIEWS.items():
        save_png(os.path.join(PREVIEWS, n + ".png"), os.path.join(img, "cad-" + n + ".png"), w, crop=True)
    for src, name, w in OTHER:
        save_png(src, os.path.join(img, name), w)
    if args.animate:
        animate(img)
    total = sum(os.path.getsize(os.path.join(img, f)) for f in os.listdir(img))
    print(f"{len(os.listdir(img))} pictures, {total / 1024:.0f} KB in {os.path.relpath(img, REPO)}")


if __name__ == "__main__":
    sys.exit(main())
