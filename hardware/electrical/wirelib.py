"""Shared engine of the Sketch-O-Tron wiring references (SOT-ELEC-001, SOT-ELEC-008).

Each revision keeps its own data and drawing in its own source:
`hardware/electrical/wiring.py` (V1) and `hardware/electrical/v2/wiring.py`
(V2). This module holds what they share: the SVG drawing primitives, the
wire list built from a revision's nets, the connectivity proof of that wire
list, the pin index, the reading of the firmware's board.h, the Markdown
tables and the PNG rendering.

A revision passes its own data to every function. The defaults reproduce
exactly what V1 generated before this module existed.

Standard library only.
"""
import html
import re
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


# ---------------------------------------------------------------------------
# Data helpers
# ---------------------------------------------------------------------------
def pin_index(components):
    """Every pin of every component, as 'REF.PIN'."""
    idx = {}
    for ref, c in components.items():
        for p in c["pins"]:
            idx[f"{ref}.{p}"] = None
    return idx


def net_of(pin, nets):
    for n in nets:
        if pin in n["members"]:
            return n
    return None


def board_used_pins(board_h):
    """GPIOs the firmware's board.h assigns to the board's own functions."""
    used = {}
    for m in re.finditer(r"#define\s+(SOT_\w+)\s+(-?\d+)\b", Path(board_h).read_text()):
        name, val = m.group(1), int(m.group(2))
        if 0 <= val <= 39 and re.search(r"TFT_(SCK|MOSI|MISO|CS|DC|BACKLIGHT2?)|TOUCH_(SCK|MOSI|MISO|CS|IRQ|SDA|SCL|RST|INT)|SD_(CS|SCK|MISO|MOSI)|CAP_TFT_BACKLIGHT", name):
            used.setdefault(val, []).append(name)
    return used


def _is_lead(ref_pin, lead_refs):
    return ref_pin[0] in lead_refs and ref_pin[1].isdigit()


def wire_list(nets, landing, own_wires, lead_refs="CR"):
    """[(from, to, net, kind)]: kind 'wire', 'lead' (a part's own lead, at the module) or 'jumper' (on one module).

    A net with a terminal block (TBn) is wired as a star: one wire from each
    pin to the block, except the pins in `landing`, whose wire goes to the pin
    named there, and the pins mapped to None, which are only the far end of
    another wire. Other nets are wired as listed in `own_wires` (pairs, or
    triples whose third element is the kind), else pin to pin in member order.
    A wire that starts at a part whose reference begins with one of
    `lead_refs` is that part's own lead.
    """
    out = []
    for net in nets:
        ms = net["members"]
        hub = next((m.split(".")[0] for m in ms if m.startswith("TB")), None)
        if hub:
            for m in ms:
                if m.startswith(hub + "."):
                    continue
                dest = landing.get(m, hub)
                if dest is None:
                    continue
                kind = "lead" if _is_lead(m, lead_refs) else ("jumper" if dest != hub and dest.split(".")[0] == m.split(".")[0] else "wire")
                out.append((m, dest, net["name"], kind))
        else:
            pairs = own_wires.get(net["name"]) or list(zip(ms, ms[1:]))
            for w in pairs:
                a, b = w[0], w[1]
                kind = w[2] if len(w) > 2 else ("lead" if _is_lead(a, lead_refs) else "wire")
                out.append((a, b, net["name"], kind))
    return out


def wiring_errors(nets, landing, own_wires, internal, lead_refs="CR"):
    """Prove that the wire list joins every pin of every net (union-find per net)."""
    errors = []
    wires = wire_list(nets, landing, own_wires, lead_refs)
    for net in nets:
        ms = set(net["members"])
        hub = next((m.split(".")[0] for m in ms if m.startswith("TB")), None)
        nodes = {hub if (hub and m.startswith(hub + ".")) else m for m in ms}
        parent = {n: n for n in nodes}

        def find(x):
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x
        for a, b, name, _ in wires:
            if name != net["name"]:
                continue
            for e in (a, b):
                if e not in nodes:
                    errors.append(f"wire {a} - {b}: {e} is not a pin of net {name}")
            if a in nodes and b in nodes:
                parent[find(a)] = find(b)
        for a, b, _ in internal:
            if a in nodes and b in nodes:
                parent[find(a)] = find(b)
        roots = {find(n) for n in nodes}
        if len(roots) > 1:
            errors.append(f"net {net['name']}: its wires leave {len(roots)} separate groups")
    for p in list(landing) + [p for ws in own_wires.values() for w in ws for p in w[:2]]:
        if net_of(p, nets) is None:
            errors.append(f"wiring data names {p}, which is in no net")
    return errors


def md_table(head, rows):
    out = ["| " + " | ".join(head) + " |", "|" + "---|" * len(head)]
    out += ["| " + " | ".join(str(c).replace("|", "/") for c in r) + " |" for r in rows]
    return "\n".join(out)


# ---------------------------------------------------------------------------
# Schematic drawing
# ---------------------------------------------------------------------------
class Drawing:
    def __init__(self, w, h, nets, classes):
        self.w, self.h = w, h
        self.nets, self.classes = nets, classes
        self.items = []          # (z, svg)
        self.wires = []          # (net, cls, [(x, y), ...])
        self.dots = []
        self.labels = []

    def add(self, s, z=1):
        self.items.append((z, s))

    def text(self, x, y, s, size=12, anchor="start", weight="normal", fill="#1b2430", family="sans", z=5, italic=False):
        fam = "'DejaVu Sans Mono', monospace" if family == "mono" else "'DejaVu Sans', Arial, sans-serif"
        st = ' font-style="italic"' if italic else ""
        self.add(f'<text x="{x}" y="{y}" font-family="{fam}" font-size="{size}" text-anchor="{anchor}" font-weight="{weight}" fill="{fill}"{st}>{html.escape(s)}</text>', z)

    def wire(self, net, pts):
        cls = next(n["cls"] for n in self.nets if n["name"] == net)
        self.wires.append((net, cls, pts))

    def dot(self, x, y, net):
        cls = next(n["cls"] for n in self.nets if n["name"] == net)
        self.dots.append((x, y, self.classes[cls][0]))

    def render_wires(self):
        segs = []
        for wi, (net, cls, pts) in enumerate(self.wires):
            for a, b in zip(pts, pts[1:]):
                segs.append((wi, net, a, b))
        for wi, (net, cls, pts) in enumerate(self.wires):
            color, width, _ = self.classes[cls]
            d = f"M {pts[0][0]} {pts[0][1]}"
            for a, b in zip(pts, pts[1:]):
                if a[1] == b[1] and a[0] != b[0]:            # horizontal: hop over other nets' verticals
                    y = a[1]
                    lo, hi = sorted((a[0], b[0]))
                    xs = sorted({s[2][0] for s in segs if s[1] != net and s[2][0] == s[3][0] and lo + 6 < s[2][0] < hi - 6
                                 and min(s[2][1], s[3][1]) < y < max(s[2][1], s[3][1])}, reverse=a[0] > b[0])
                    for x in xs:
                        r = 5
                        if b[0] > a[0]:
                            d += f" L {x - r} {y} A {r} {r} 0 0 1 {x + r} {y}"
                        else:
                            d += f" L {x + r} {y} A {r} {r} 0 0 0 {x - r} {y}"
                d += f" L {b[0]} {b[1]}"
            self.add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round"/>', 2)
        for x, y, color in self.dots:
            self.add(f'<circle cx="{x}" cy="{y}" r="4.5" fill="{color}" stroke="#ffffff" stroke-width="1"/>', 3)

    def svg(self):
        self.render_wires()
        body = "\n".join(s for _, s in sorted(self.items, key=lambda t: t[0]))
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.w} {self.h}" width="{self.w}" height="{self.h}">\n'
                f'<rect x="0" y="0" width="{self.w}" height="{self.h}" fill="#ffffff"/>\n{body}\n</svg>\n')


def box(d, x0, y0, x1, y1, ref, title, sub="", provisional=False):
    d.add(f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="{y1 - y0}" rx="6" fill="#f6f8fb" stroke="#33415c" stroke-width="1.6"/>', 1)
    d.text(x0 + 8, y0 + 18, ref, 13, weight="bold")
    d.text(x0 + 16 + 10 * len(ref), y0 + 18, title, 12, weight="bold")
    if sub:
        d.text(x0 + 8, y0 + 33, sub, 10.5, fill="#5a6675")
    if provisional:
        warn(d, x1 - 16, y0 + 14)


def warn(d, x, y):
    d.add(f'<path d="M {x} {y - 9} L {x + 9} {y + 6} L {x - 9} {y + 6} Z" fill="#ffd43b" stroke="#a37a00" stroke-width="1.2"/>', 6)
    d.text(x, y + 4, "!", 10, anchor="middle", weight="bold", fill="#5c4400", z=7)


def pin(d, x, y, side, label, length=18, num=None, nc=False):
    """A pin stub at (x, y) on the box edge; returns the stub's outer end."""
    dx = -length if side == "L" else length
    d.add(f'<line x1="{x}" y1="{y}" x2="{x + dx}" y2="{y}" stroke="#33415c" stroke-width="1.4"/>', 1)
    tx = x + 6 if side == "L" else x - 6
    d.text(tx, y + 4, label, 11, anchor="start" if side == "L" else "end", family="mono")
    if nc:
        e = x + dx
        d.add(f'<path d="M {e - 4} {y - 4} L {e + 4} {y + 4} M {e - 4} {y + 4} L {e + 4} {y - 4}" stroke="#868e96" stroke-width="1.6"/>', 4)
    return (x + dx, y)


def ground(d, x, y):
    """Ground symbol hanging below (x, y)."""
    d.add(f'<line x1="{x}" y1="{y}" x2="{x}" y2="{y + 10}" stroke="#111" stroke-width="2.4"/>'
          f'<line x1="{x - 9}" y1="{y + 10}" x2="{x + 9}" y2="{y + 10}" stroke="#111" stroke-width="2.4"/>'
          f'<line x1="{x - 6}" y1="{y + 14}" x2="{x + 6}" y2="{y + 14}" stroke="#111" stroke-width="2.2"/>'
          f'<line x1="{x - 3}" y1="{y + 18}" x2="{x + 3}" y2="{y + 18}" stroke="#111" stroke-width="2"/>', 3)


def port(d, x, y, label, cls="3V3", up=True):
    """Power port: a short stub ending in a bar with the rail's name (all ports of one name are one net)."""
    color = d.classes[cls][0]
    y2 = y - 14 if up else y + 14
    d.add(f'<line x1="{x}" y1="{y}" x2="{x}" y2="{y2}" stroke="{color}" stroke-width="2.4"/>'
          f'<line x1="{x - 8}" y1="{y2}" x2="{x + 8}" y2="{y2}" stroke="{color}" stroke-width="3"/>', 3)
    d.text(x, y2 - 5 if up else y2 + 13, label, 10.5, anchor="middle", weight="bold", fill="#c92a2a")


def port_left(d, x, y, label, cls="3V3"):
    """Power port drawn to the left of (x, y)."""
    color = d.classes[cls][0]
    d.add(f'<line x1="{x}" y1="{y}" x2="{x - 12}" y2="{y}" stroke="{color}" stroke-width="2.4"/>'
          f'<line x1="{x - 12}" y1="{y - 8}" x2="{x - 12}" y2="{y + 8}" stroke="{color}" stroke-width="3"/>', 3)
    d.text(x - 16, y + 4, label, 10.5, anchor="end", weight="bold", fill="#c92a2a")


def resistor_v(d, x, y0, y1, ref, val, net_lo, net_hi):
    """Vertical resistor between y0 (bottom, net_lo) and y1 (top, net_hi)."""
    mid0, mid1 = y0 - 8, y1 + 8
    d.wire(net_lo, [(x, y0), (x, mid0)])
    d.wire(net_hi, [(x, mid1), (x, y1)])
    zig = " ".join(f"L {x + (5 if i % 2 else -5)} {mid0 - (i + 0.5) * (mid0 - mid1) / 6}" for i in range(6))
    d.add(f'<path d="M {x} {mid0} {zig} L {x} {mid1}" fill="none" stroke="#33415c" stroke-width="1.6"/>', 3)
    d.text(x - 8, (mid0 + mid1) / 2 + 4, f"{ref}", 10, anchor="end", fill="#33415c", weight="bold")
    if val:
        d.text(x - 8, (mid0 + mid1) / 2 + 16, val, 9, anchor="end", fill="#33415c")


def cap_v(d, x, y_top, y_bot, ref, val):
    """Polarized capacitor, + at the top."""
    m = (y_top + y_bot) / 2
    d.add(f'<line x1="{x - 11}" y1="{m - 4}" x2="{x + 11}" y2="{m - 4}" stroke="#33415c" stroke-width="2"/>'
          f'<path d="M {x - 11} {m + 6} Q {x} {m + 1} {x + 11} {m + 6}" fill="none" stroke="#33415c" stroke-width="2"/>', 3)
    d.text(x - 15, m - 7, "+", 11, fill="#33415c")
    d.text(x + 15, m + 2, f"{ref} {val}", 10, fill="#33415c")
    return (x, m - 4), (x, m + 4)


def render_png(svg_path, png_path, w, h):
    chrome = shutil.which("google-chrome") or shutil.which("chromium") or shutil.which("chromium-browser")
    if not chrome:
        print("no headless browser: PNG not written")
        return False
    tmp = svg_path.parent / f".{svg_path.stem}.html"
    tmp.write_text(f"<html><body style='margin:0'><img src='{svg_path.name}' width='{w}' height='{h}'></body></html>")
    r = subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", f"--window-size={w},{h}",
                        f"--screenshot={png_path}", "--force-device-scale-factor=1", tmp.as_uri()], capture_output=True, text=True)
    tmp.unlink(missing_ok=True)
    ok = png_path.exists()
    print(("wrote " if ok else "PNG failed: ") + str(png_path.relative_to(ROOT)))
    return ok
