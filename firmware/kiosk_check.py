#!/usr/bin/env python3
"""Simple-mode check on the real board (REQ-CHAT-20261128-004), through its
serial console only: it drives the touchscreen with the console's `tap` and
`hold` commands, checks the screen after every step (`where`), and reads the
device's own measurements (`heap`, `lvmem`, GET /workspace: convert_ms and
path_ms of every look, GET /job, GET /position, GET /status).

It walks Picture, every look twice, the controls, rapid taps, a full drawing
with the board's simulated motors (Line art), Draw again with Return to start,
a confirmed stop, the upload screen's Wi-Fi switching, the unlock gear and
five round trips, then prints any crash or restart lines.

    ~/.platformio/penv/bin/python firmware/kiosk_check.py      # board on /dev/ttyUSB0, simple mode on

It RESTARTS the board first, so that the walk begins on the Picture screen and
the heap's minimum is this run's own. It asks the board before that and does
nothing while it is in use or does not answer (exit code 3); --force restarts
it all the same (firmware/devtool.py, SOT-DIAG-002).

The log is written to tmp/kiosk_device.log. Results: docs/PERFORMANCE.md.
"""

import json
import sys
import time

sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
from devtool import fresh_or_exit  # noqa: E402

NEXT, LEFT = (239, 214), (81, 213)
PREVIEW, CTL1, CTL2, DETAIL, STYLE_BACK = (100, 100), (258, 73), (258, 123), (116, 213), (35, 213)
STARTPOINT, ERASE = (258, 73), (258, 123)
JOG_RIGHT, JOG_DOWN = (159, 105), (96, 155)
GEAR, OK, SIMPLE = (292, 20), (239, 174), (173, 13)

dev = fresh_or_exit("--force" in sys.argv[1:])   # a restart; refused while the board is in use
log = []


def note(*a):
    s = " ".join(str(x) for x in a)
    print(s, flush=True)
    log.append(s)


def screen():
    w = dev.cmd("where", accept=lambda ln: ln.startswith("screen "))
    return w.split(" ")[1] if w else "?"


def modal():
    return dev.cmd("where", accept=lambda ln: ln.startswith("screen ")).endswith("modal 1")


def expect(name):
    s = screen()
    if s != name:
        note("UNEXPECTED SCREEN", s, "expected", name, "trouble:", dev.trouble())
        open("tmp/kiosk_device.log", "w").write("\n".join(log) + "\n")
        sys.exit(1)


def tap(p, wait=0.5):
    dev.cmd("tap %d %d" % p, accept=lambda ln: ln.startswith("tap "))
    time.sleep(wait)


def hold(p, ms):
    dev.cmd("hold %d %d %d" % (p[0], p[1], ms), accept=lambda ln: ln.startswith("hold "))
    time.sleep(ms / 1000.0 + 0.6)


def lvmem():
    r = dev.cmd("lvmem", accept=lambda ln: ln.startswith("lvmem")).split()
    return {"total": int(r[2]), "free": int(r[4]), "max_used": int(r[6])} if len(r) >= 7 else {}


def ws_done(timeout=120):
    t0 = time.time()
    while time.time() - t0 < timeout:
        code, ws = dev.api("GET", "/workspace")
        if code == 200 and not ws.get("processing"):
            return ws, time.time() - t0
        time.sleep(0.15)
    return {}, timeout


def wifi():
    code, st = dev.api("GET", "/status")
    return bool((st.get("network", {}) if isinstance(st, dict) else {}).get("active"))


def job_state():
    code, j = dev.api("GET", "/job")
    return j.get("state") if isinstance(j, dict) else j


def cycle_looks(label, n):
    out = []
    for i in range(n):
        tap(PREVIEW, 0.2)
        ws, wall = ws_done()
        h = dev.heap()
        p = ws.get("path") or {}
        row = (label, ws.get("settings", {}).get("name"), ws.get("image_width"), ws.get("convert_ms"), p.get("path_ms"), p.get("movements"),
               round(wall, 1), h.get("free"), h.get("min"))
        out.append(row)
        note("look", *row)
    return out


note("boot:", screen(), "wifi:", wifi(), "heap:", dev.heap(), "lvmem:", lvmem())
expect("kiosk_picture")
tap((286, 108))
tap((34, 108))
expect("kiosk_picture")
# ---- Style with Wi-Fi as stored on the board
tap(NEXT, 0.3)
expect("kiosk_style")
ws, wall = ws_done()
note("first preview: wall %.1fs" % wall, "look", ws.get("settings", {}).get("name"), "width", ws.get("image_width"), "note:", ws.get("note", ""))
on_rows = cycle_looks("wifi-%s" % ("on" if wifi() else "off"), 8)
# ---- Wi-Fi off through the simple mode: From phone, Cancel
tap(STYLE_BACK, 0.6)
expect("kiosk_picture")
tap(LEFT, 2.5)
expect("kiosk_phone")
code, st = dev.api("GET", "/status")
note("phone screen: wifi", wifi(), json.dumps(st.get("network", {}) if isinstance(st, dict) else st)[:160], "heap", dev.heap())
tap(LEFT, 2.5)
expect("kiosk_picture")
note("after cancel: wifi", wifi(), "heap", dev.heap())
# ---- Style with Wi-Fi off: two full cycles, controls, rapid taps
tap(NEXT, 0.3)
expect("kiosk_style")
ws_done()
off_rows = cycle_looks("wifi-off", 16)
note("lvmem after 24 looks:", lvmem())
for c, name in ((CTL1, "control 1"), (CTL2, "control 2"), (DETAIL, "detail")):
    tap(c, 0.2)
    ws, wall = ws_done()
    note(name, "-> settings", json.dumps({k: ws.get("settings", {}).get(k) for k in ("name", "detail", "contrast", "raster_spacing")}), "wall %.1fs" % wall)
for _ in range(4):
    tap(PREVIEW, 0.05)
ws, _ = ws_done()
time.sleep(1.0)
ws, _ = ws_done()
note("after 4 rapid taps:", ws.get("settings", {}).get("name"), "has_path", ws.get("has_path"), screen(), dev.heap())
# choose Line art (short drawing) for the drawing run
for _ in range(10):
    if ws.get("settings", {}).get("name") == "Line art":
        break
    tap(PREVIEW, 0.2)
    ws, _ = ws_done()
note("look for drawing:", ws.get("settings", {}).get("name"), "est", (ws.get("path") or {}).get("estimated_seconds"))
# ---- Draw with the board's simulated motors
tap(NEXT, 0.6)
expect("kiosk_draw")
tap(STARTPOINT, 0.6)
if screen() == "kiosk_start":
    tap(JOG_RIGHT, 1.5)
    hold(JOG_DOWN, 1500)
    time.sleep(1.5)
    code, pos = dev.api("GET", "/position")
    note("position after tap + hold:", json.dumps(pos.get("physical") if isinstance(pos, dict) else pos))
    tap(NEXT, 0.8)
expect("kiosk_draw")
code, pos = dev.api("GET", "/position")
note("start point:", json.dumps({k: pos.get(k) for k in ("valid", "at_origin")} if isinstance(pos, dict) else pos))
tap(NEXT, 0.6)
note("start before erase:", job_state(), screen())
tap(ERASE, 0.5)
tap(NEXT, 1.0)
expect("kiosk_drawing")
note("drawing:", job_state(), dev.heap(), lvmem())
time.sleep(3)
tap(LEFT, 0.6)
note("pause:", job_state())
tap(LEFT, 0.6)
note("resume:", job_state())
t0 = time.time()
while job_state() == "running" and time.time() - t0 < 600:
    time.sleep(2)
note("ended:", job_state(), "after %.0fs" % (time.time() - t0), screen(), dev.heap())
expect("kiosk_drawing")
tap(NEXT, 1.0)       # Draw again
expect("kiosk_draw")
tap(STARTPOINT, 0.5)  # Return to start
t0 = time.time()
while time.time() - t0 < 60:
    code, pos = dev.api("GET", "/position")
    if isinstance(pos, dict) and pos.get("at_origin"):
        break
    time.sleep(0.5)
note("returned to start:", pos.get("at_origin") if isinstance(pos, dict) else pos)
tap(ERASE, 0.5)
tap(NEXT, 1.0)
expect("kiosk_drawing")
tap(NEXT, 0.6)       # Stop -> dialog
note("stop dialog:", modal())
tap(OK, 0.8)
note("after confirmed stop:", job_state(), screen())
tap(LEFT, 0.8)       # New picture
expect("kiosk_picture")
# ---- Leaving the upload screen by the gear switches Wi-Fi off; unlock and lock
tap(LEFT, 2.5)
expect("kiosk_phone")
note("phone again: wifi", wifi())
tap(GEAR, 0.6)
note("short gear tap: modal", modal())
hold(GEAR, 2400)
note("gear held 2.4 s: modal", modal())
tap(OK, 1.2)
expect("main")
note("full mode: wifi", wifi())
tap(SIMPLE, 0.8)
expect("kiosk_picture")
# ---- memory over repeated use
h0 = dev.heap()
for k in range(5):
    tap(NEXT, 0.3)
    ws_done()
    tap(PREVIEW, 0.2)
    ws_done()
    tap(NEXT, 0.6)
    tap((81, 213), 0.5)    # Draw: Style
    tap(STYLE_BACK, 0.5)   # Style: Back
    tap((286, 108), 0.3)
expect("kiosk_picture")
note("5 round trips: heap before", h0, "after", dev.heap(), "lvmem", lvmem())
note("trouble lines:", dev.trouble())
open("tmp/kiosk_device.log", "w").write("\n".join(log) + "\n")
