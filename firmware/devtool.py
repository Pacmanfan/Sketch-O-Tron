#!/usr/bin/env python3
"""Sketch-O-Tron — serial helper for the real device (bring-up and measurement).

    python3 firmware/devtool.py busy                 is the board in use? One line and an exit
                                                     code: 0 idle, 1 in use (drawing, moving,
                                                     processing, or a job is prepared), 2 no
                                                     answer. Run it before every flash.
    python3 firmware/devtool.py cmd "heap"           send one console command
    python3 firmware/devtool.py api GET /status      call the device API over serial
    python3 firmware/devtool.py boot [seconds]       RESTART the board and print the boot log;
                                                     then one line on the libraries the firmware
                                                     names in `ready:`: a WARNING when they are
                                                     not the ones of firmware/device_libraries.txt
    python3 firmware/devtool.py bench                RESTART the board, then run every built-in
                                                     profile on it and report time and heap
    python3 firmware/devtool.py dense [wifi|nowifi] [artwork]
                                                     RESTART the board, then every algorithm
                                                     and style at its densest settings (the
                                                     worst case for memory); switches the
                                                     access point as asked and leaves it so

busy, cmd and api connect to the running board and leave it running (SOT-DIAG-002). boot,
bench and dense restart it; they ask the board first and refuse (exit code 3) while it is in
use or does not answer. --force after the command's name restarts it all the same. A restart
ends a drawing for good: it is never resumed (SOT-PROD-004). Flashing (esptool, `pio run -t
upload`) always restarts the board, whatever this tool does: run `busy` first and flash only
when it says idle.

Needs pyserial (it ships with PlatformIO: ~/.platformio/penv/bin/python).
"""
import json
import os
import re
import sys
import time

PORT = "/dev/ttyUSB0"
BAUD = 115200
RESET_PULSE_S = 0.15     # how long EN is held low for a restart
STATUS_TIMEOUT_S = 20.0  # how long the board is given to answer "are you in use?"
BOOT_MARK = b"rst:0x"    # in the boot ROM's first line, printed whenever the chip leaves reset

# The ESP32's automatic reset circuit: two transistors between the USB-serial
# bridge's DTR and RTS lines and the chip's EN (reset) and IO0 (boot mode) pins.
#
#   DTR asserted, RTS asserted     EN high, IO0 high   runs (an open port)
#   DTR released, RTS released     EN high, IO0 high   runs (a closed port)
#   DTR released, RTS asserted     EN LOW              held in reset
#   DTR asserted, RTS released     IO0 LOW             boot loader at the next reset
#
# Linux asserts both lines when a port is opened and, with HUPCL set (the
# default), releases both when it is closed; each time the driver changes both
# in one request to the bridge, so neither passes through a reset state.
# pyserial then applies its own `dtr` and `rts` settings one after the other,
# DTR first. Until 2026-12-06 this tool set dtr = False and rts = False before
# open(): pyserial released DTR while RTS was still asserted, and the board
# restarted on every open (REQ-CHAT-20261206-003: it ended a drawing). So the
# port is opened with both lines asserted, which changes nothing, and a
# restart is one deliberate pulse on DTR (Device.reset()).


def line_state(dtr, rts):
    """What the reset circuit does for these line settings: "reset", "bootloader" or "run"."""
    if not dtr and rts:
        return "reset"
    if dtr and not rts:
        return "bootloader"
    return "run"


def open_port(port=PORT, serial_module=None):
    """Opens the board's serial port without restarting the board."""
    if serial_module is None:
        import serial as serial_module   # pyserial
    s = serial_module.Serial()
    s.port = port
    s.baudrate = BAUD
    s.timeout = 0.05
    s.dtr = True    # both asserted, as the open itself leaves them: pyserial changes nothing
    s.rts = True
    s.open()
    return s


class Device:
    def __init__(self, port=PORT, reset=False, opener=None):
        """Connects to the board. It keeps running unless reset is asked for.

        `restarted` says whether the board was seen starting just after the
        port was opened without a reset: it never should be (line_state())."""
        self.raw = b""   # what cmd() read, kept for crash diagnosis (trouble())
        self.restarted = False
        self.s = (opener or open_port)(port)
        if reset:
            self.reset()
        else:
            time.sleep(0.2)
            self.restarted = BOOT_MARK in self.s.read(4096)   # the boot ROM's first line
            self.s.reset_input_buffer()

    def reset(self):
        """Restarts the board, whatever it is doing. The only place this tool
        does: EN is held low (DTR released while RTS stays asserted), then let
        go with IO0 high, so the firmware starts, not the boot loader. What the
        board prints while starting stays in the input for read_for()."""
        self.s.rts = True
        self.s.dtr = False
        time.sleep(RESET_PULSE_S)
        self.s.dtr = True

    def close(self):
        """Closes the port. The operating system releases both lines together: the board keeps running."""
        self.s.close()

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
            self.raw = (self.raw + chunk)[-200000:]
            for ln in buf.decode("utf-8", "replace").split("\n")[:-1]:
                ln = ln.strip()
                if ln and accept(ln):
                    return ln
        return ""

    def trouble(self):
        """Lines of the captured serial text that indicate a crash or restart."""
        text = self.raw.decode("utf-8", "replace")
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


# GET /status values that mean nothing is lost by a restart. Everything else,
# and a value this tool does not know, counts as in use.
IDLE_JOB_STATES = ("empty", "completed", "stopped", "fault", "interrupted")
IDLE_MOTION_STATES = ("idle", "uninitialized", "fault")


class BoardInUse(Exception):
    """A restart was asked for while the board is in use or does not answer."""


def in_use(status):
    """Why a restart would cost something now: a list of reasons, empty when
    the board is idle. `status` is the reply to GET /status. A job that is
    being imported, converted, prepared, ready, drawn or paused, a moving
    machine and a conversion in progress count; so does no answer."""
    if not isinstance(status, dict):
        return ["no answer"]
    job, motion, ws = (status.get(k) if isinstance(status.get(k), dict) else {} for k in ("job", "motion", "workspace"))
    reasons = []
    if job.get("state") not in IDLE_JOB_STATES:
        reasons.append("job %s" % job.get("state", "state unknown"))
    if motion.get("state") not in IDLE_MOTION_STATES:
        reasons.append("motion %s" % motion.get("state", "state unknown"))
    if ws.get("processing") is not False:
        reasons.append("processing" if ws.get("processing") is True else "processing unknown")
    return reasons


def ask_status(dev, timeout=None):
    """GET /status, as the browser polls it: (the document or None, seconds the answer took)."""
    t0 = time.time()
    code, status = dev.api("GET", "/status", timeout=STATUS_TIMEOUT_S if timeout is None else timeout)
    return (status if code == 200 and isinstance(status, dict) else None), time.time() - t0


def busy(dev, timeout=None, out=print):
    """Says in one line whether the board is in use. Returns the exit code: 0 idle, 1 in use, 2 no answer."""
    status, took = ask_status(dev, timeout)
    opened = "THE BOARD RESTARTED WHEN THE PORT WAS OPENED" if dev.restarted else "no restart seen on open"
    if status is None:
        out("NO ANSWER from the board in %.0f s: treat it as in use | %s" % (took, opened))
        return 2
    reasons = in_use(status)
    job, motion, ws = (status.get(k) if isinstance(status.get(k), dict) else {} for k in ("job", "motion", "workspace"))
    progress = job.get("progress") if isinstance(job.get("progress"), dict) else {}
    out("%s | job %s %r %s%% | motion %s | processing %s | first call %.2f s%s | %s" % (
        "IN USE (%s)" % ", ".join(reasons) if reasons else "idle", job.get("state"), job.get("name"), progress.get("percent"),
        motion.get("state"), {True: "yes", False: "no"}.get(ws.get("processing"), "unknown"), took,
        " (slow: did the board restart?)" if took > 2 else "", opened))
    return 1 if reasons else 0


def fresh(port=PORT, force=False, wait=14.0, until=b"ready:", opener=None):
    """A connection to the board just after a restart, for a run that has to
    start from power-on. The board is asked first: BoardInUse is raised, and
    the board left alone, while it is in use or does not answer, unless
    `force`. What it printed while starting is in `boot_log`."""
    dev = Device(port, opener=opener)
    if not force:
        reasons = in_use(ask_status(dev)[0])
        if reasons:
            dev.close()
            raise BoardInUse(", ".join(reasons))
    dev.reset()
    dev.boot_log = dev.read_for(wait, until=until)
    return dev


def fresh_or_exit(force=False, **kw):
    """fresh() for a command line: a refusal is printed and ends the program with exit code 3."""
    try:
        return fresh(force=force, **kw)
    except BoardInUse as e:
        print("NOT RESTARTED: the board %s. A restart would end what it is doing for good.\n"
              "Wait until `devtool.py busy` says idle, or add --force to restart it all the same."
              % ("does not answer" if str(e) == "no answer" else "is in use (%s)" % e))
        sys.exit(3)


# The firmware is built either with the libraries the framework ships or with
# ones compiled again by firmware/sdk_build.py; `pio run -t upload` always
# writes the first. The firmware says which it has at the end of its `ready:`
# line (firmware/src/library_set.h), and firmware/device_libraries.txt names
# the ones the device is to have (ADR-000225).
LIBRARIES_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "device_libraries.txt")


def libraries_named(boot_log):
    """The libraries a firmware names in its `ready:` line: their name; ""
    when the line has none (a firmware from before it did); None when the
    log has no `ready:` line."""
    named = None
    for line in boot_log.splitlines():
        if line.startswith("ready:"):
            found = re.search(r"\blibraries ([a-z][a-z+-]*)\s*$", line)
            named = found.group(1) if found else ""
    return named


def accepted_libraries(path=LIBRARIES_FILE):
    """The one name in firmware/device_libraries.txt, as sdk_build.py reads
    it; None with the reason when it cannot be read."""
    import sdk_build   # beside this file; the standard library only
    try:
        return sdk_build.read_accepted(path), None
    except sdk_build.Refused as refusal:
        return None, str(refusal)


def library_check(boot_log, accepted, problem=None):
    """(warning?, one line) about the libraries of the firmware whose start is in `boot_log`."""
    named = libraries_named(boot_log)
    if accepted is None:
        return True, "WARNING: the libraries of this board are not checked: %s" % problem
    if named is None:
        return True, ("WARNING: the libraries of this board are not checked: the log has no `ready:` line "
                      "(the device's firmware is to have `%s`)" % accepted)
    if named == "":
        return True, ("WARNING: this firmware does not name its libraries (it was built before it could): "
                      "whether the board has `%s`, as the device's firmware is to, cannot be told" % accepted)
    if named != accepted:
        return True, ("WARNING: this board runs a firmware built with the libraries `%s`; the device's firmware is to have `%s` "
                      "(firmware/device_libraries.txt). Unless this is a measurement, write the accepted image: "
                      "python3 firmware/sdk_build.py upload" % (named, accepted))
    return False, "libraries: `%s`, as the device's firmware is to have (firmware/device_libraries.txt)" % named


def connect():
    """A connection for a command that leaves the board running; says so if it did not."""
    dev = Device()
    if dev.restarted:
        print("WARNING: the board restarted when the port was opened (the reset circuit: line_state() in firmware/devtool.py)", file=sys.stderr)
    return dev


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


def dense(want_wifi=True, pick="", force=False):
    """Converts every artwork with every algorithm and style at the densest settings."""
    d = fresh_or_exit(force)
    time.sleep(1.5)
    if bool(d.api("GET", "/status")[1].get("network", {}).get("active")) != want_wifi:
        d.api("PUT", "/settings", {"network": {"ap_enabled": want_wifi}}, timeout=20)
        time.sleep(4)
        d.reset()                       # from a fresh start, so the minimum heap is this run's own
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


def main(argv=None):
    args = list(sys.argv[1:] if argv is None else argv)
    force = "--force" in args
    args = [a for a in args if a != "--force"]
    if not args:
        print(__doc__)
        return 2
    what = args[0]
    if what == "busy":
        dev = Device()
        code = busy(dev)
        dev.close()
        return code
    elif what == "cmd":
        print(connect().cmd(args[1]))
    elif what == "api":
        body = json.loads(args[3]) if len(args) > 3 else None
        code, reply = connect().api(args[1], args[2], body)
        print(code, json.dumps(reply, indent=1) if isinstance(reply, (dict, list)) else reply)
    elif what == "boot":
        log = fresh_or_exit(force, wait=float(args[1]) if len(args) > 1 else 8, until=None).boot_log
        print(log)
        print(library_check(log, *accepted_libraries())[1])
    elif what == "bench":
        dev = fresh_or_exit(force)      # from a fresh start, so the minimum heap is this run's own
        time.sleep(1.5)
        bench(dev)
    elif what == "dense":
        return 1 if dense((args[1] if len(args) > 1 else "wifi") == "wifi", args[2] if len(args) > 2 else "", force) else 0
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
