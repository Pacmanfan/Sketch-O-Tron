#!/usr/bin/env python3
"""Pixel-exact mockups (320 x 240, the CYD's landscape screen) of the proposed
kiosk screens of docs/ux/KIOSK_UX_AUDIT.md.

Colours, fonts and sizes are the touchscreen's own (ui/cyd/ui.h theme,
Montserrat 12/14/16/20/28 as compiled into lv_conf.h). The two pictures come
from the simulator's screenshots of the current UI and are kept in
kiosk-assets.json, so the mockups can be rebuilt without the simulator:

    python3 docs/ux/mockups/make_mockups.py                 # rebuild the SVGs
    python3 docs/ux/mockups/make_mockups.py --shots DIR     # re-extract the pictures first
        (DIR from: build/debug/sketch-o-tron-sim screenshots --out DIR)

Every tappable element is listed with its size in the audit report (section 5).
"""
import base64
import io
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ASSETS = HERE / "kiosk-assets.json"

BG, PANEL, PANEL_HI = "#17191C", "#24272C", "#30343B"
TEXT, MUTED, ACCENT, ACCENT_DARK = "#F2F2F2", "#9AA0A8", "#FF9A1F", "#B86A0C"
OK, WARN, ERROR, SCREEN = "#4CC38A", "#F2C14E", "#E5484D", "#C9CCC6"
FONT = "Montserrat, 'DejaVu Sans', Arial, sans-serif"


def extract(shots):
    from PIL import Image  # only needed when re-extracting
    crops = {"picture": ("convert-after.png", (6, 32, 174, 152)), "path": ("prepare-ready.png", (6, 32, 174, 152))}
    out = {}
    for key, (name, box) in crops.items():
        im = Image.open(Path(shots) / name).convert("L").crop(box)
        buf = io.BytesIO()
        im.save(buf, "PNG", optimize=True)
        out[key] = base64.b64encode(buf.getvalue()).decode()
    ASSETS.write_text(json.dumps(out, indent=1) + "\n")


class Svg:
    def __init__(self):
        self.parts = []

    def rect(self, x, y, w, h, fill, r=6, stroke=None, sw=0, dash=None, opacity=None):
        s = f' stroke="{stroke}" stroke-width="{sw}"' if stroke else ""
        d = f' stroke-dasharray="{dash}"' if dash else ""
        o = f' opacity="{opacity}"' if opacity is not None else ""
        self.parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}"{s}{d}{o}/>')

    def text(self, x, y, s, size=14, fill=TEXT, anchor="start", weight="normal"):
        s = s.replace("&", "&amp;").replace("<", "&lt;")
        self.parts.append(f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" fill="{fill}" '
                          f'text-anchor="{anchor}" font-weight="{weight}">{s}</text>')

    def image(self, key, assets, x, y, w, h):
        self.parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h}" preserveAspectRatio="none" '
                          f'href="data:image/png;base64,{assets[key]}"/>')

    def raw(self, s):
        self.parts.append(s)

    def button(self, x, y, w, h, label, kind=0, size=16, sub=None):
        fill = {0: PANEL_HI, 1: ACCENT, 2: ERROR, 3: PANEL, 4: "#2A2D33"}[kind]
        fg = "#1A1205" if kind == 1 else ("#5E636B" if kind == 4 else TEXT)
        self.rect(x, y, w, h, fill)
        if sub:
            self.text(x + w / 2, y + h / 2 - 3, sub, 12, MUTED if kind != 1 else "#3A2A0A", "middle")
            self.text(x + w / 2, y + h / 2 + 14, label, size, fg, "middle", "bold")
        else:
            self.text(x + w / 2, y + h / 2 + size * 0.36, label, size, fg, "middle", "bold" if kind == 1 else "normal")

    def svg(self):
        return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 320 240" width="640" height="480">'
                f'<rect width="320" height="240" fill="{BG}"/>' + "".join(self.parts) + "</svg>\n")


def stage_strip(d, active, done=()):
    d.rect(0, 0, 320, 28, PANEL, r=0)
    names = ["Picture", "Style", "Draw"]
    x = 8
    for i, n in enumerate(names):
        mark = "✓" if i in done else str(i + 1)
        col = ACCENT if i == active else (OK if i in done else MUTED)
        d.text(x, 19, f"{mark}  {n}", 14, col, weight="bold" if i == active else "normal")
        if i == active:
            d.rect(x, 24, 62, 3, ACCENT, r=1)
        x += 82
    # Advanced: discreet, press and hold
    d.text(298, 20, "⚙", 18, "#5E636B", "middle")


def picture_screen(a):
    d = Svg()
    stage_strip(d, 0)
    d.button(4, 32, 60, 132, "◀", 0, 28)
    d.button(256, 32, 60, 132, "▶", 0, 28)
    d.rect(69, 29, 182, 138, "none", r=4, stroke=ACCENT, sw=3)
    d.image("picture", a, 72, 32, 176, 132)
    d.rect(212, 36, 32, 22, ACCENT, r=11)
    d.text(228, 52, "✓", 15, "#1A1205", "middle", "bold")
    d.text(160, 183, "Sphere", 16, TEXT, "middle", "bold")
    d.text(250, 183, "2 / 5", 12, MUTED, "middle")
    d.button(4, 188, 120, 48, "From phone", 0, 14, sub="↗ Wi-Fi")
    d.button(130, 188, 186, 48, "Next: Style  ▶", 1, 16)
    return d.svg()


def phone_screen(a):
    d = Svg()
    stage_strip(d, 0)
    d.rect(4, 32, 312, 150, PANEL)
    d.text(14, 54, "Send a picture from your phone", 16, ACCENT, weight="bold")
    d.text(14, 80, "1  Join the Wi-Fi network", 14, TEXT)
    d.text(36, 98, "Sketch-O-Tron", 16, TEXT, weight="bold")
    d.text(14, 122, "2  Open in the browser", 14, TEXT)
    d.text(36, 140, "http://192.168.4.1", 16, TEXT, weight="bold")
    d.text(14, 168, "Waiting for a picture…", 12, MUTED)
    d.rect(150, 162, 156, 8, PANEL_HI, r=4)
    d.rect(150, 162, 52, 8, ACCENT, r=4)
    d.button(4, 188, 120, 48, "◀  Back", 0, 16)
    d.button(130, 188, 186, 48, "Done (Wi-Fi off)", 0, 16)
    return d.svg()


def style_screen(a):
    d = Svg()
    stage_strip(d, 1, done=(0,))
    d.rect(2, 30, 196, 141, "none", r=4, stroke=ACCENT, sw=2)
    d.image("path", a, 4, 32, 192, 137)
    d.rect(4, 145, 192, 24, "#000000", r=0, opacity=0.62)
    d.text(10, 162, "Outline + shading", 13, TEXT, weight="bold")
    d.text(191, 163, "›", 18, ACCENT, "end")
    for i in range(8):
        cx = 100 - 3.5 * 14 + i * 14
        d.raw(f'<circle cx="{cx}" cy="179" r="{4 if i == 7 else 3}" fill="{ACCENT if i == 7 else "#4A4F57"}"/>')
    labels = [("Detail", "High"), ("Lines", "Normal"), ("Shading", "Light")]
    for i, (k, v) in enumerate(labels):
        y = 32 + i * 51
        d.rect(202, y, 114, 47, PANEL_HI)
        d.text(210, y + 17, k, 12, MUTED)
        d.text(210, y + 38, v, 16, TEXT, weight="bold")
        d.text(306, y + 38, "›", 18, ACCENT, "end")
    d.button(4, 188, 96, 48, "◀  Picture", 0, 14)
    d.button(106, 188, 210, 48, "Next: Draw  ▶", 1, 16)
    return d.svg()


def draw_screen(a):
    d = Svg()
    stage_strip(d, 2, done=(0, 1))
    d.rect(4, 32, 192, 137, SCREEN, r=2)
    d.image("path", a, 4, 32, 192, 137)
    d.rect(4, 32, 192, 137, "none", r=2, stroke="#6B7078", sw=1, dash="3 3")
    d.text(8, 184, "✓ Fits the drawing area", 12, OK)
    rows = [("1  Start point", "Set ✓", OK, 0), ("2  Shake to erase", "Done ✓", OK, 0), ("Time", "about 4 min", TEXT, 3)]
    for i, (k, v, c, kind) in enumerate(rows):
        y = 32 + i * 51
        d.rect(202, y, 114, 47, PANEL_HI if kind == 0 else PANEL)
        d.text(210, y + 17, k, 12, MUTED)
        d.text(210, y + 38, v, 16 if kind == 0 else 14, c, weight="bold")
    d.button(4, 188, 96, 48, "◀  Style", 0, 14)
    d.button(106, 188, 210, 48, "▶  Start drawing", 1, 18)
    return d.svg()


def start_point_screen(a):
    d = Svg()
    stage_strip(d, 2, done=(0, 1))
    d.text(8, 46, "Move the dot to the top-left corner", 14, TEXT, weight="bold")
    d.button(66, 52, 60, 46, "▲", 0, 20)
    d.button(4, 102, 60, 46, "◀", 0, 20)
    d.button(66, 102, 60, 46, "■", 2, 18)
    d.button(128, 102, 60, 46, "▶", 0, 20)
    d.button(66, 152, 60, 46, "▼", 0, 20)
    d.text(4, 218, "Tap: a little.", 12, MUTED)
    d.text(4, 233, "Hold: keep moving.", 12, MUTED)
    # the toy's screen, dot at the top-left corner
    d.rect(202, 54, 112, 82, SCREEN, r=4)
    d.rect(199, 51, 118, 88, "none", r=8, stroke=ERROR, sw=4)
    d.raw(f'<circle cx="210" cy="62" r="4" fill="#202225"/>')
    d.text(258, 104, "here", 12, "#55595F", "middle")
    d.raw('<path d="M 246 98 L 214 68" stroke="#55595F" stroke-width="1.5" fill="none"/>')
    d.button(200, 146, 116, 46, "Start here ✓", 1, 15)
    d.button(200, 196, 116, 40, "Cancel", 0, 14)
    return d.svg()


def drawing_screen(a):
    d = Svg()
    d.rect(0, 0, 320, 28, PANEL, r=0)
    d.text(8, 19, "Drawing…", 16, ACCENT, weight="bold")
    d.text(298, 20, "⚙", 18, "#5E636B", "middle")
    d.rect(4, 32, 192, 137, SCREEN, r=2)
    d.image("path", a, 4, 32, 192, 137)
    d.text(208, 72, "53%", 28, ACCENT, weight="bold")
    d.text(208, 98, "about 2 min left", 12, MUTED)
    d.text(208, 124, "Drawing", 16, OK, weight="bold")
    d.text(208, 146, "Keep the toy still.", 12, MUTED)
    d.rect(4, 176, 312, 10, PANEL_HI, r=5)
    d.rect(4, 176, 165, 10, ACCENT, r=5)
    d.button(4, 190, 154, 46, "❚❚  Pause", 1, 16)
    d.button(162, 190, 154, 46, "■  Stop", 2, 16)
    return d.svg()


def main():
    if "--shots" in sys.argv:
        extract(sys.argv[sys.argv.index("--shots") + 1])
    a = json.loads(ASSETS.read_text())
    for name, fn in [("kiosk-1-picture", picture_screen), ("kiosk-1b-phone", phone_screen), ("kiosk-2-style", style_screen),
                     ("kiosk-3-draw", draw_screen), ("kiosk-3b-start-point", start_point_screen), ("kiosk-3c-drawing", drawing_screen)]:
        (HERE / f"{name}.svg").write_text(fn(a))
        print("wrote", (HERE / f"{name}.svg").relative_to(HERE.parent.parent.parent))


if __name__ == "__main__":
    main()
