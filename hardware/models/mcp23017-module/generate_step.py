#!/usr/bin/env python3
"""Write a STEP file of the MCP23017 module placeholder.  Needs CadQuery
(pip install cadquery); everything else in this directory is standard library.

    python generate_step.py                  # all three header variants
    python generate_step.py --headers bottom
    python generate_step.py --set side_row_pin_count=12

Same parameters, units (mm) and origin as generate_stl.py.  The STEP file is an
assembly of named, coloured solids (pcb, ic_body, row_*_body, row_*_pinN ...).
"""
import argparse
import os

import cadquery as cq

from module_geometry import PARAMS, HEADER_CHOICES, build_parts, apply_overrides

HERE = os.path.dirname(os.path.abspath(__file__))

COLORS = {
    "pcb": cq.Color(0.35, 0.15, 0.55),
    "ic": cq.Color(0.12, 0.12, 0.12),
    "header_body": cq.Color(0.08, 0.08, 0.08),
    "pin": cq.Color(0.85, 0.70, 0.25),
}


def make_box(lo, hi):
    return cq.Workplane("XY").add(
        cq.Solid.makeBox(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2],
                         pnt=cq.Vector(*lo)))


def build_assembly(p):
    parts, warnings = build_parts(p)
    pcb = make_box((0, 0, 0), (p["pcb_width"], p["pcb_length"], p["pcb_thickness"]))
    for (x, y) in p["mount_holes"]:
        hole = cq.Workplane("XY").add(cq.Solid.makeCylinder(
            p["mount_hole_diameter"] / 2.0, p["pcb_thickness"] + 2.0,
            pnt=cq.Vector(x, y, -1.0), dir=cq.Vector(0, 0, 1)))
        pcb = pcb.cut(hole)
    assy = cq.Assembly(name="mcp23017_module")
    assy.add(pcb, name="pcb", color=COLORS["pcb"])
    for name, kind, (lo, hi) in parts:
        assy.add(make_box(lo, hi), name=name, color=COLORS[kind])
    return assy, warnings


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--headers", choices=HEADER_CHOICES + ("all",), default="all")
    ap.add_argument("--set", action="append", metavar="NAME=VALUE")
    ap.add_argument("--outdir", default=HERE)
    args = ap.parse_args()

    base = apply_overrides(PARAMS, args.set)
    variants = HEADER_CHOICES if args.headers == "all" else (args.headers,)
    for variant in variants:
        assy, warnings = build_assembly(dict(base, headers=variant))
        for wmsg in warnings:
            print("WARNING:", wmsg)
        path = os.path.join(args.outdir, "mcp23017_module_headers-%s.step" % variant)
        assy.save(path)
        bb = assy.toCompound().BoundingBox()
        print("wrote %s  bbox x[%.3f, %.3f] y[%.3f, %.3f] z[%.3f, %.3f]"
              % (path, bb.xmin, bb.xmax, bb.ymin, bb.ymax, bb.zmin, bb.zmax))


if __name__ == "__main__":
    main()
