#!/usr/bin/env python3
"""Dimensioned drawing and STL of the Sketch-O-Tron stepper motor.

    python3 make_drawing.py      # writes stepper_motor.svg/.png/.pdf and .stl

Needs matplotlib for the drawing; the STL part is standard library only.
Units: mm. STL origin: centre of the mounting face (top of the body), Z up
along the shaft; the body occupies z = -BODY_LENGTH .. 0.

MEASURED = given by the owner from the two motors. ASSUMED = the NEMA 17
standard value, not measured on these motors (shown in grey / dashed).
"""
import math
import os
import struct

BODY_SIDE = 41.75      # MEASURED  square body, both sides
BODY_LENGTH = 37.75    # MEASURED  body length without boss and shaft
BOSS_DIAMETER = 22.0   # MEASURED  (approximate) centring boss on the top face
BOSS_HEIGHT = 2.0      # MEASURED
SHAFT_ABOVE_BOSS = 20.0  # MEASURED  shaft length beyond the top of the boss
SHAFT_DIAMETER = 5.0   # MEASURED
HOLE_SPACING = 31.0    # ASSUMED   NEMA 17 standard, 4 x M3 on a square
HOLE_DIAMETER = 3.0    # ASSUMED   M3 thread

HERE = os.path.dirname(os.path.abspath(__file__))
OVERALL = BODY_LENGTH + BOSS_HEIGHT + SHAFT_ABOVE_BOSS


def drawing():
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Circle, Rectangle

    ink, grey = "#111111", "#888888"
    fig, (top, side) = plt.subplots(1, 2, figsize=(11.7, 7.2), gridspec_kw={"width_ratios": [1, 1.05]})

    def dim(ax, p0, p1, text, off, color=ink, vertical=False):
        """Dimension line between two points, offset perpendicular by `off`."""
        (x0, y0), (x1, y1) = p0, p1
        if vertical:
            xa = x0 + off
            ax.plot([x0, xa], [y0, y0], color=color, lw=0.5)
            ax.plot([x1, xa], [y1, y1], color=color, lw=0.5)
            ax.annotate("", (xa, y0), (xa, y1), arrowprops=dict(arrowstyle="<->", color=color, lw=0.8))
            ax.text(xa + (1.2 if off > 0 else -1.2), (y0 + y1) / 2, text, color=color, fontsize=9,
                    rotation=90, va="center", ha="left" if off > 0 else "right")
        else:
            ya = y0 + off
            ax.plot([x0, x0], [y0, ya], color=color, lw=0.5)
            ax.plot([x1, x1], [y1, ya], color=color, lw=0.5)
            ax.annotate("", (x0, ya), (x1, ya), arrowprops=dict(arrowstyle="<->", color=color, lw=0.8))
            ax.text((x0 + x1) / 2, ya + (1.0 if off > 0 else -1.0), text, color=color, fontsize=9,
                    ha="center", va="bottom" if off > 0 else "top")

    # ---- top view (looking at the shaft end) ----
    h = BODY_SIDE / 2
    top.add_patch(Rectangle((-h, -h), BODY_SIDE, BODY_SIDE, fill=False, ec=ink, lw=1.4))
    top.add_patch(Circle((0, 0), BOSS_DIAMETER / 2, fill=False, ec=ink, lw=1.2))
    top.add_patch(Circle((0, 0), SHAFT_DIAMETER / 2, fill=False, ec=ink, lw=1.2))
    s = HOLE_SPACING / 2
    for sx in (-s, s):
        for sy in (-s, s):
            top.add_patch(Circle((sx, sy), HOLE_DIAMETER / 2, fill=False, ec=grey, lw=1.0, ls="--"))
    top.plot([-h - 3, h + 3], [0, 0], color=grey, lw=0.4, ls="-.")
    top.plot([0, 0], [-h - 3, h + 3], color=grey, lw=0.4, ls="-.")
    dim(top, (-h, -h), (h, -h), "%.2f" % BODY_SIDE, -8)
    dim(top, (-h, -h), (-h, h), "%.2f" % BODY_SIDE, -8, vertical=True)
    dim(top, (-s, s), (s, s), "%.1f (assumed)" % HOLE_SPACING, h - s + 6, color=grey)
    top.annotate("boss ⌀ %.0f (approx.)" % BOSS_DIAMETER, (BOSS_DIAMETER / 2 * 0.707, -BOSS_DIAMETER / 2 * 0.707),
                 (9, -27.5), fontsize=9, arrowprops=dict(arrowstyle="->", lw=0.8))
    top.annotate("shaft \u2300 %.0f" % SHAFT_DIAMETER, (-SHAFT_DIAMETER / 2 * 0.707, SHAFT_DIAMETER / 2 * 0.707),
                 (-20, 12.5), fontsize=9, arrowprops=dict(arrowstyle="->", lw=0.8))
    top.annotate("4 × M3\n(assumed)", (s + 1.5, -s), (23, -12), fontsize=9, color=grey,
                 arrowprops=dict(arrowstyle="->", lw=0.8, color=grey))
    top.set_title("Top view (shaft end)", fontsize=11)
    top.set_xlim(-36, 38)
    top.set_ylim(-38, 34)

    # ---- side view (shaft pointing up) ----
    z_boss, z_tip = BOSS_HEIGHT, BOSS_HEIGHT + SHAFT_ABOVE_BOSS
    side.add_patch(Rectangle((-h, -BODY_LENGTH), BODY_SIDE, BODY_LENGTH, fill=False, ec=ink, lw=1.4))
    side.add_patch(Rectangle((-BOSS_DIAMETER / 2, 0), BOSS_DIAMETER, BOSS_HEIGHT, fill=False, ec=ink, lw=1.2))
    side.add_patch(Rectangle((-SHAFT_DIAMETER / 2, z_boss), SHAFT_DIAMETER, SHAFT_ABOVE_BOSS, fill=False, ec=ink, lw=1.2))
    side.plot([0, 0], [-BODY_LENGTH - 3, z_tip + 3], color=grey, lw=0.4, ls="-.")
    dim(side, (-h, -BODY_LENGTH), (h, -BODY_LENGTH), "%.2f" % BODY_SIDE, -8)
    dim(side, (h, -BODY_LENGTH), (h, 0), "%.2f body" % BODY_LENGTH, 7, vertical=True)
    dim(side, (BOSS_DIAMETER / 2, 0), (BOSS_DIAMETER / 2, z_boss), "%.0f" % BOSS_HEIGHT, 17, vertical=True)
    dim(side, (SHAFT_DIAMETER / 2, z_boss), (SHAFT_DIAMETER / 2, z_tip), "%.0f shaft above boss" % SHAFT_ABOVE_BOSS, 14, vertical=True)
    dim(side, (-h, -BODY_LENGTH), (-h, z_tip), "%.2f overall (calculated)" % OVERALL, -9, vertical=True)
    side.plot([-h, -SHAFT_DIAMETER / 2], [z_tip, z_tip], color=ink, lw=0.5)
    dim(side, (-SHAFT_DIAMETER / 2, z_tip), (SHAFT_DIAMETER / 2, z_tip), "\u2300 %.0f" % SHAFT_DIAMETER, 4)
    side.set_title("Side view", fontsize=11, pad=14)
    side.set_xlim(-38, 46)
    side.set_ylim(-BODY_LENGTH - 14, z_tip + 10)

    for ax in (top, side):
        ax.set_aspect("equal")
        ax.axis("off")
    fig.suptitle("Sketch-O-Tron stepper motor (2 pieces) — dimensions in mm", fontsize=13)
    fig.text(0.5, 0.035, "Black: measured by the owner.  Grey / dashed: NEMA 17 standard values, NOT measured on these motors "
             "(mounting holes).\nNot shown because not measured: corner chamfers, shaft flat, connector or cable exit, rear shaft.",
             ha="center", fontsize=8.5, color="#333333")
    fig.subplots_adjust(left=0.03, right=0.97, top=0.9, bottom=0.11, wspace=0.05)
    for ext in ("svg", "png", "pdf"):
        fig.savefig(os.path.join(HERE, "stepper_motor." + ext), dpi=160)


def stl():
    tris = []

    def cyl(r, z0, z1, n=64):
        for i in range(n):
            a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
            p0, p1 = (r * math.cos(a0), r * math.sin(a0)), (r * math.cos(a1), r * math.sin(a1))
            tris.append(((p0[0], p0[1], z0), (p1[0], p1[1], z0), (p1[0], p1[1], z1)))
            tris.append(((p0[0], p0[1], z0), (p1[0], p1[1], z1), (p0[0], p0[1], z1)))
            tris.append(((0, 0, z1), (p0[0], p0[1], z1), (p1[0], p1[1], z1)))
            tris.append(((0, 0, z0), (p1[0], p1[1], z0), (p0[0], p0[1], z0)))

    h = BODY_SIDE / 2
    v = [(x, y, z) for z in (-BODY_LENGTH, 0.0) for (x, y) in ((-h, -h), (h, -h), (h, h), (-h, h))]
    for a, b, c, d in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
        tris.append((v[a], v[b], v[c]))
        tris.append((v[a], v[c], v[d]))
    cyl(BOSS_DIAMETER / 2, 0.0, BOSS_HEIGHT)                               # separate closed shells,
    cyl(SHAFT_DIAMETER / 2, BOSS_HEIGHT, BOSS_HEIGHT + SHAFT_ABOVE_BOSS)   # touching face to face
    with open(os.path.join(HERE, "stepper_motor.stl"), "wb") as f:
        f.write(b"Sketch-O-Tron stepper motor placeholder (mm)".ljust(80, b" "))
        f.write(struct.pack("<I", len(tris)))
        for a, b, c in tris:
            u = [b[i] - a[i] for i in range(3)]
            w = [c[i] - a[i] for i in range(3)]
            n = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
            l = math.sqrt(sum(k * k for k in n)) or 1.0
            f.write(struct.pack("<12fH", n[0] / l, n[1] / l, n[2] / l, *a, *b, *c, 0))
    return len(tris)


if __name__ == "__main__":
    print("stl triangles:", stl())
    drawing()
    print("wrote stepper_motor.svg / .png / .pdf / .stl")
