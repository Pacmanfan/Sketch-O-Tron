"""Parameters and geometry description of the MCP23017 breakout module placeholder.

Single source of truth for generate_stl.py and generate_step.py (standard
library only).  mcp23017_module.scad repeats the same parameter names and
values by hand -- keep the two in step when you change something.

Coordinate system (units: mm)
    origin  = PCB corner, on the BOTTOM face of the PCB
    X       = along the 21 mm side
    Y       = along the 26 mm side
    Z       = up; PCB occupies z = 0 .. pcb_thickness, components sit on top

Every value is tagged GIVEN / STANDARD / ASSUMED in the comments:
    GIVEN     stated by the requester
    STANDARD  generic package / header dimension, not specific to this board
    ASSUMED   NOT confirmed for this board -- measure the real module
"""

PARAMS = {
    # ---- PCB -------------------------------------------------------------
    "pcb_width": 21.0,          # X  GIVEN
    "pcb_length": 26.0,         # Y  GIVEN
    "pcb_thickness": 1.6,       # Z  ASSUMED (usual FR4 thickness)

    # ---- IC (SSOP-28, 5.3 mm body) ----------------------------------------
    "ic_body_length": 10.2,     # along the pin rows of the IC  STANDARD
    "ic_body_width": 5.3,       # STANDARD
    "ic_body_height": 1.75,     # STANDARD (modelled sitting flat on the PCB)
    "ic_center_x": 10.5,        # ASSUMED (board centre)
    "ic_center_y": 13.0,        # ASSUMED (board centre)
    "ic_long_axis": "y",        # "x" or "y"  ASSUMED

    # ---- pin headers: generic 2.54 mm single-row strip ---------------------
    "headers": "top",           # "top" | "bottom" | "none"  ASSUMED
                                # (side of the PCB carrying the plastic body
                                #  and the long pin ends)
    "header_pitch": 2.54,       # STANDARD
    "header_body_width": 2.54,  # STANDARD
    "header_body_height": 2.5,  # STANDARD
    "pin_size": 0.64,           # square pin  STANDARD
    "pin_length_total": 11.5,   # STANDARD (approx.)
    "pin_length_above_body": 6.0,  # STANDARD (mating length)

    # two rows along the long (Y) edges
    "side_row_pin_count": 10,   # pins per row  ASSUMED
    "side_row_spacing": 17.78,  # X distance between the two rows  ASSUMED
                                # (7 x 2.54; rows symmetric about board centre)
    "side_row_center_y": 13.0,  # Y of the middle of each row  ASSUMED

    # optional extra row along one short (X) edge -- off by default
    "end_row_pin_count": 0,     # ASSUMED (0 = no such row)
    "end_row_edge": "ymax",     # "ymin" | "ymax"  ASSUMED
    "end_row_edge_offset": 1.61,  # edge to pin centre line  ASSUMED
    "end_row_center_x": 10.5,   # ASSUMED

    # ---- mounting holes: none confirmed, so none by default ----------------
    "mount_holes": [],          # list of (x, y) hole centres  ASSUMED (none)
    "mount_hole_diameter": 2.2,  # only used if mount_holes is not empty  ASSUMED
}

HEADER_CHOICES = ("top", "bottom", "none")


def _header_row(parts, p, name, axis, start, fixed, count):
    """Add one header strip.  axis = direction the row runs along ("x"/"y"),
    start = coordinate of the first pin centre along that axis,
    fixed = coordinate of the row centre line on the other axis."""
    side = p["headers"]
    if side == "none" or count <= 0:
        return
    pitch = p["header_pitch"]
    bw = p["header_body_width"]
    bh = p["header_body_height"]
    t = p["pcb_thickness"]
    ps = p["pin_size"]
    above = p["pin_length_above_body"]
    # part of the pin that goes through the board and sticks out the far side
    tail = p["pin_length_total"] - above - bh - t

    lo = start - pitch / 2.0
    hi = start + (count - 1) * pitch + pitch / 2.0
    if side == "top":
        body_z = (t, t + bh)
        long_z = (t + bh, t + bh + above)
        tail_z = (-tail, 0.0)
    else:
        body_z = (-bh, 0.0)
        long_z = (-bh - above, -bh)
        tail_z = (t, t + tail)

    def box(a0, a1, f0, f1, z):
        if axis == "y":
            return ((f0, a0, z[0]), (f1, a1, z[1]))
        return ((a0, f0, z[0]), (a1, f1, z[1]))

    parts.append((name + "_body", "header_body",
                  box(lo, hi, fixed - bw / 2.0, fixed + bw / 2.0, body_z)))
    for i in range(count):
        c = start + i * pitch
        # Only the visible pin segments are modelled, so that no two solids
        # overlap in volume (they only touch face to face).
        parts.append(("%s_pin%d" % (name, i + 1), "pin",
                      box(c - ps / 2.0, c + ps / 2.0,
                          fixed - ps / 2.0, fixed + ps / 2.0, long_z)))
        if tail > 1e-9:
            parts.append(("%s_pin%d_tail" % (name, i + 1), "pin",
                          box(c - ps / 2.0, c + ps / 2.0,
                              fixed - ps / 2.0, fixed + ps / 2.0, tail_z)))


def build_parts(p):
    """Return (parts, warnings).

    parts is a list of (name, kind, ((x0, y0, z0), (x1, y1, z1))) axis-aligned
    boxes for everything except the PCB itself (the PCB is described by
    pcb_width / pcb_length / pcb_thickness / mount_holes)."""
    if p["headers"] not in HEADER_CHOICES:
        raise ValueError("headers must be one of %r" % (HEADER_CHOICES,))
    if p["ic_long_axis"] not in ("x", "y"):
        raise ValueError("ic_long_axis must be 'x' or 'y'")
    if p["end_row_edge"] not in ("ymin", "ymax"):
        raise ValueError("end_row_edge must be 'ymin' or 'ymax'")

    parts = []
    warnings = []
    w, l, t = p["pcb_width"], p["pcb_length"], p["pcb_thickness"]

    il, iw = p["ic_body_length"], p["ic_body_width"]
    sx, sy = (il, iw) if p["ic_long_axis"] == "x" else (iw, il)
    cx, cy = p["ic_center_x"], p["ic_center_y"]
    parts.append(("ic_body", "ic",
                  ((cx - sx / 2.0, cy - sy / 2.0, t),
                   (cx + sx / 2.0, cy + sy / 2.0, t + p["ic_body_height"]))))

    n = p["side_row_pin_count"]
    pitch = p["header_pitch"]
    start_y = p["side_row_center_y"] - (n - 1) * pitch / 2.0
    for name, x in (("row_xmin", w / 2.0 - p["side_row_spacing"] / 2.0),
                    ("row_xmax", w / 2.0 + p["side_row_spacing"] / 2.0)):
        _header_row(parts, p, name, "y", start_y, x, n)

    m = p["end_row_pin_count"]
    if m > 0:
        y = (p["end_row_edge_offset"] if p["end_row_edge"] == "ymin"
             else l - p["end_row_edge_offset"])
        start_x = p["end_row_center_x"] - (m - 1) * pitch / 2.0
        _header_row(parts, p, "row_end", "x", start_x, y, m)

    # sanity checks: solids must not overlap in volume, and should stay on the board
    eps = 1e-9
    for i in range(len(parts)):
        (a0, a1) = parts[i][2]
        if (a0[0] < -eps or a0[1] < -eps or a1[0] > w + eps or a1[1] > l + eps):
            warnings.append("%s overhangs the PCB outline" % parts[i][0])
        for j in range(i + 1, len(parts)):
            (b0, b1) = parts[j][2]
            if all(a0[k] < b1[k] - eps and b0[k] < a1[k] - eps for k in range(3)):
                raise ValueError(
                    "parts %s and %s overlap -- reduce pin counts or move them"
                    % (parts[i][0], parts[j][0]))
    return parts, warnings


def apply_overrides(p, items):
    """items: iterable of 'name=value' strings (value parsed as a Python literal,
    falling back to a plain string)."""
    import ast
    out = dict(p)
    for item in items or ():
        key, sep, val = item.partition("=")
        if not sep or key not in out:
            raise SystemExit("unknown parameter %r (known: %s)"
                             % (key, ", ".join(sorted(out))))
        try:
            out[key] = ast.literal_eval(val)
        except (ValueError, SyntaxError):
            out[key] = val
    return out
