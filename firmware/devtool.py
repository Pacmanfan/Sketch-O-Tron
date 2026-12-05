#!/usr/bin/env python3
"""Sketch-O-Tron — serial helper for the real device (bring-up and measurement).

    python3 firmware/devtool.py boot                 reset and print the boot log
    python3 firmware/devtool.py cmd "heap"           send one console command
    python3 firmware/devtool.py api GET /status      call the device API over serial
    python3 firmware/devtool.py bench                run every built-in profile on the
                                                     device and report time and heap
    python3 firmware/devtool.py dense [wifi|nowifi] [artwork]
                                                     every algorithm and style at its
                                                     densest settings (the worst case for
                                                     memory); switches the access point as
                                                     asked and leaves it that way

Needs pyserial (it ships with PlatformIO: ~/.platformio/penv/bin/python).
"""
import json
import sys
import time

import serial

PORT = "/dev/ttyUSB0"


class Device:
    def __init__(self, port=PORT, reset=False):
        # Open with DTR/RTS released: asserting them resets the ESP32.
        self.s = serial.Serial()
        self.s.port = port
        self.s.baudrate = 115200
        self.s.timeout = 0.05
        self.s.dtr = False
        self.s.rts = False
        self.s.open()
        if reset:
            self.s.rts = True
            time.sleep(0.15)
            self.s.rts = False
        else:
            time.sleep(0.2)
            self.s.reset_input_buffer()

    def read_for(self, seconds, until=None):
        end, buf = time.time() + seconds, b""
        while time.time() < end:
            buf += self.s.read(4096)
            if until and until in buf:
                time.sleep(0.15)
                buf += self.s.read(4096)
                break
        return buf.decode("utf-8", "replace")

    def cmd(self, line, timeout=8.0, accept=None):
        """Sends a console command and returns its reply line (log and boot lines are skipped)."""
        if accept is None:
            accept = lambda ln: not ln.startswith(("[", "E (", "W (", "I ("))
        self.s.reset_input_buffer()
        self.s.write((line + "\n").encode())
        end, buf = time.time() + timeout, b""
        while time.time() < end:
            chunk = self.s.read(4096)
            buf += chunk
            self.raw = (getattr(self, "raw", b"") + chunk)[-200000:]   # kept for crash diagnosis
            for ln in buf.decode("utf-8", "replace").split("\n")[:-1]:
                ln = ln.strip()
                if ln and accept(ln):
                    return ln
        return ""

    def trouble(self):
        """Lines of the captured serial text that indicate a crash or restart."""
        text = getattr(self, "raw", b"").decode("utf-8", "replace")
        return [ln.strip() for ln in text.split("\n") if any(k in ln for k in ("abort()", "Guru", "FATAL", "Backtrace", "rst:0x", "assert"))]

    def api(self, method, path, body=None, timeout=10.0):
        line = "api %s %s" % (method, path) + ((" " + json.dumps(body, separators=(",", ":"))) if body is not None else "")
        reply = self.cmd(line, timeout, accept=lambda ln: len(ln) > 3 and ln[:3].isdigit() and ln[3] == " ")
        code, _, rest = reply.partition(" ")
        try:
            return int(code), json.loads(rest)
        except ValueError:
            return (int(code) if code.isdigit() else 0), rest

    def heap(self):
        parts = self.cmd("heap", accept=lambda ln: ln.startswith("heap free")).split()
        return {"free": int(parts[2]), "largest": int(parts[4]), "min": int(parts[6])} if len(parts) >= 7 else {}

    def wait_processing(self, timeout=180):
        t0 = time.time()
        while time.time() - t0 < timeout:
            code, ws = self.api("GET", "/workspace")
            if code == 200 and not ws.get("processing"):
                return ws, time.time() - t0
            time.sleep(0.2)
        return None, timeout


def bench(dev):
    code, device = dev.api("GET", "/device")
    print("device:", device.get("hardware"), device.get("version"), "limits:", device.get("limits"))
    print("heap at start:", dev.heap())
    code, arts = dev.api("GET", "/artworks")
    code, profiles = dev.api("GET", "/profiles", timeout=20)
    names = [p["name"] for p in profiles["profiles"] if p.get("builtin")]
    print("| Artwork | Profile | Result | Movements | Est. time | Convert (ms) | Path (ms) | Wall (s) | Min free heap |")
    print("|---|---|---|---:|---:|---:|---:|---:|---:|")
    for art in arts["artworks"]:
        dev.api("POST", "/workspace/select", {"artwork_id": art["id"]})
        for name in names:
            dev.api("POST", "/workspace/profile", {"name": name})
            code, reply = dev.api("POST", "/workspace/convert", {"path": True})
            if code != 202:
                print("| %s | %s | refused: %s | | | | | | |" % (art["name"], name, reply))
                continue
            ws, wall = dev.wait_processing()
            heap = dev.heap()
            if ws is None:
                print("| %s | %s | TIMEOUT | | | | | | |" % (art["name"], name))
            elif ws.get("error"):
                print("| %s | %s | %s | | | | | %.1f | %d |" % (art["name"], name, ws["error"]["code"], wall, heap.get("min", 0)))
            elif "path" not in ws:
                print("| %s | %s | NO RESULT (device restarted?) %s | | | | | %.1f | %d |" % (art["name"], name, json.dumps(ws)[:80], wall, heap.get("min", 0)))
            else:
                p = ws["path"]
                print("| %s | %s | ok | %d | %ds | %.0f | %.0f | %.1f | %d |" % (art["name"], name, p["movements"], p["estimated_seconds"], ws["convert_ms"], p["path_ms"], wall, heap.get("min", 0)))
    print("heap at end:", dev.heap())
    for ln in dev.trouble():
        print("TROUBLE:", ln[:200])


# Every setting at the value that produces the most marks and strokes.
DENSE = {"detail": 10, "simplify": 0, "quality": 0, "raster_spacing": 1, "raster_amplitude": 100, "hatch_layers": 4,
         "hatch_spacing": 2, "hatch_adaptive": 0, "sketch_passes": 4, "sketch_irregularity": 100, "outline_density": 100,
         "shading_density": 100, "contour_simplify": 0, "contour_min_length": 2, "edge_threshold": 5, "edge_blur": 0,
         "halftone_spacing": 3, "halftone_dot": 150, "stipple_density": 100, "stipple_spacing": 1, "bayer_size": 0}
# The index is the value of the "algorithm" parameter. "vector" needs a picture with its own SVG and
# is not swept; "line_drawing" (ADR-000215) takes no density setting: its tier follows the free heap.
ALGORITHMS = ["threshold", "floyd", "bayer", "halftone", "stipple", "contour", "grayscale", "vector", "line_drawing"]
STYLES = ["raster", "connected", "outline", "crosshatch", "sketch", "outline_shade"]
# The combinations the interfaces offer (isCompatible() in core/image/settings.cpp).
COMPATIBLE = {("threshold", "raster"), ("threshold", "connected"), ("threshold", "outline"), ("floyd", "raster"),
              ("floyd", "connected"), ("bayer", "raster"), ("bayer", "connected"), ("halftone", "raster"),
              ("halftone", "connected"), ("stipple", "connected"), ("contour", "outline"), ("contour", "sketch"),
              ("contour", "outline_shade"), ("grayscale", "raster"), ("grayscale", "crosshatch"),
              ("grayscale", "sketch"), ("grayscale", "outline_shade"), ("line_drawing", "outline")}


def dense(want_wifi=True, pick=""):
    """Converts every artwork with every algorithm and style at the densest settings."""
    d = Device(reset=True)
    d.read_for(14, until=b"ready:")
    time.sleep(1.5)
    if bool(d.api("GET", "/status")[1].get("network", {}).get("active")) != want_wifi:
        d.api("PUT", "/settings", {"network": {"ap_enabled": want_wifi}}, timeout=20)
        time.sleep(4)
        d.s.close()
        d = Device(reset=True)          # from a fresh start, so the minimum heap is this run's own
        d.read_for(14, until=b"ready:")
        time.sleep(6)
    print("access point:", d.api("GET", "/status")[1].get("network", {}).get("active"), "heap:", d.heap())
    fails = restarts = 0
    for art in [a for a in d.api("GET", "/artworks")[1]["artworks"] if pick.lower() in a["name"].lower()]:
        d.api("POST", "/workspace/select", {"artwork_id": art["id"]})
        for a, alg in enumerate(ALGORITHMS):
            for s, sty in enumerate(STYLES):
                if (alg, sty) not in COMPATIBLE:
                    continue
                d.api("PUT", "/workspace/settings", dict(DENSE, algorithm=a, style=s))
                d.api("POST", "/workspace/convert", {"path": True})
                t0, ws = time.time(), None
                while time.time() - t0 < 900:
                    code, reply = d.api("GET", "/workspace", timeout=20)
                    if not isinstance(reply, dict):          # a log line ran into the reply: ask again
                        if len(d.trouble()) > restarts:      # the device restarted
                            restarts = len(d.trouble())
                            print("   RESTARTED:", d.trouble()[-2:])
                            d.read_for(14, until=b"ready:")
                            time.sleep(5)
                            d.api("POST", "/workspace/select", {"artwork_id": art["id"]})
                            break
                        time.sleep(0.5)
                        continue
                    if code == 200 and not reply.get("processing"):
                        ws = reply
                        break
                    time.sleep(0.2)
                wall, heap = time.time() - t0, d.heap()
                if ws is None:
                    result = "TIMEOUT or RESTART"
                elif ws.get("error"):
                    result = "ERROR %s: %s" % (ws["error"].get("code", ""), ws["error"].get("message", ""))
                elif "path" not in ws:
                    result = "NO RESULT"
                else:
                    result = "ok %d mov" % ws["path"]["movements"]
                fails += not result.startswith("ok")
                print("%-14s %-9s %-13s %-40s %5.1fs min %6s free %6s note=%s" % (
                    art["name"][:14], alg, sty, result[:40], wall, heap.get("min"), heap.get("free"), (ws or {}).get("note", "")), flush=True)
    print("FAILS:", fails)
    for ln in d.trouble():
        print("TROUBLE:", ln[:200])
    return fails


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    what = sys.argv[1]
    if what == "boot":
        print(Device(reset=True).read_for(float(sys.argv[2]) if len(sys.argv) > 2 else 8))
    elif what == "cmd":
        print(Device().cmd(sys.argv[2]))
    elif what == "api":
        body = json.loads(sys.argv[4]) if len(sys.argv) > 4 else None
        code, reply = Device().api(sys.argv[2], sys.argv[3], body)
        print(code, json.dumps(reply, indent=1) if isinstance(reply, (dict, list)) else reply)
    elif what == "bench":
        bench(Device())
    elif what == "dense":
        return 1 if dense((sys.argv[2] if len(sys.argv) > 2 else "wifi") == "wifi", sys.argv[3] if len(sys.argv) > 3 else "") else 0
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
