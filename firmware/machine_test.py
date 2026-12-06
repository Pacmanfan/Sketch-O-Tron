#!/usr/bin/env python3
"""Sketch-O-Tron — machine tests (SOT-MOT-009), judged by eye and recorded.

The device draws three test patterns (POST /jobs/pattern) that start and end at
the drawing origin with the same corner mark:

    aspect   five circles whose height/width ratio steps around the current
             calibration (the middle one, with a tick below it). You say which
             looks roundest; the script can apply the correction.
    repeat   an eight-spoke star drawn out and back over several rounds. Single
             spokes and a sharp centre mean repeatable motion.
    speed    the same shape (a square with its circle) at a ladder of speeds,
             side by side. A shape that does not close, or a doubled corner
             mark, means steps were lost at that speed.

Every run is appended to a tab-separated record: the settings, the device's
own counters and your verdict.

    ~/.platformio/penv/bin/python firmware/machine_test.py          the board on /dev/ttyUSB0
    python3 firmware/machine_test.py --http http://127.0.0.1:8080    a simulator (sketch-o-tron-sim --wifi --port 8080)

Options:
    --tests aspect,repeat,speed   which tests, in this order (default all three)
    --step 0.05                   aspect: ratio step between neighbouring circles
    --rounds 3                    repeat: rounds of the star
    --speeds 60,90,120,180,240    speed: units/s, one shape each (at most 8)
    --record FILE                 where to append (default docs/measurements/machine_tests.tsv
                                  for the board, tmp/machine_tests.tsv for --http)
    --answers "3,n,y,y,..."       scripted verdicts, in the order asked; pauses are skipped
    --set-origin                  take the stylus position as the origin (simulator; on the
                                  board set it with the touchscreen at the top-left corner)
    --port /dev/ttyUSB0           serial port

The script connects to the running board without restarting it
(firmware/devtool.py, SOT-DIAG-002), so an origin that is set stays set; it asks
for one when there is none. The speed test changes the motion settings for
each shape and restores them at the end.
"""
import argparse
import datetime
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
COLUMNS = ["time", "link", "build", "test", "params", "machine", "motion", "result", "verdict"]
SESSION = "machine-test"


# ---- links -----------------------------------------------------------------------------------------------

class SerialLink:
    """The board's serial console (firmware/devtool.py). Connecting leaves the board running."""

    def __init__(self, port):
        sys.path.insert(0, HERE)
        from devtool import Device
        self.name = "serial " + port
        self.dev = Device(port)
        if self.dev.restarted:
            print("note: the board restarted when the port was opened (it should not: firmware/devtool.py); waiting for it to start")
            self.dev.read_for(12, until=b"ready:")

    def api(self, method, path, body=None, timeout=15.0):
        return self.dev.api(method, path, body, timeout)

    def counters(self):
        ln = self.dev.cmd("mcp", accept=lambda l: l.startswith("mcp {"))
        try:
            return json.loads(ln[4:]) if ln.startswith("mcp {") else {}
        except ValueError:
            return {}


class HttpLink:
    """A device or simulator over HTTP (the browser API)."""

    def __init__(self, base):
        self.name = "http " + base
        self.base = base.rstrip("/") + "/api/v1"

    def api(self, method, path, body=None, timeout=15.0):
        data = json.dumps(body).encode() if body is not None else None
        req = urllib.request.Request(self.base + path, data=data, method=method,
                                     headers={"X-SOT-Session": SESSION, "Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(req, timeout=timeout) as r:
                code, text = r.status, r.read().decode("utf-8", "replace")
        except urllib.error.HTTPError as e:
            code, text = e.code, e.read().decode("utf-8", "replace")
        try:
            return code, json.loads(text) if text else {}
        except ValueError:
            return code, text

    def counters(self):
        return {}   # the step-output counters are on the serial console only


# ---- the session -----------------------------------------------------------------------------------------

class Session:
    def __init__(self, link, args):
        self.link, self.args = link, args
        self.answers = [a.strip() for a in args.answers.split(",")] if args.answers is not None else None
        self.record = args.record or os.path.join(REPO, "tmp/machine_tests.tsv" if args.http else "docs/measurements/machine_tests.tsv")
        self.build = self._build()

    # -- talking to the owner --
    def pause(self, text):
        if self.answers is None:
            input(text + " Press Enter. ")
        else:
            print(text + " (scripted: continuing)")

    def ask(self, text, default=""):
        if self.answers is None:
            reply = input(text + " ").strip()
        else:
            reply = self.answers.pop(0) if self.answers else default
            print(text, reply, "(scripted)")
        return reply or default

    # -- the device --
    def call(self, method, path, body=None, ok=(200, 201)):
        code, reply = self.link.api(method, path, body)
        if code not in ok:
            raise RuntimeError(f"{method} {path} -> {code} {reply}")
        return reply

    def control(self):
        self.call("POST", "/control/acquire", {"force": True})

    def settings(self):
        s = self.call("GET", "/settings")
        return s.get("machine", {}), s.get("motion", {})

    def _build(self):
        try:
            head = subprocess.run(["git", "-C", REPO, "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
        except OSError:
            head = ""
        return head

    def ensure_origin(self):
        pos = self.call("GET", "/position")
        if not pos.get("valid"):
            if self.args.set_origin:
                self.control()
                self.call("POST", "/manual/origin")
            else:
                self.pause("No drawing origin is set. Drive the stylus to the top-left corner (touchscreen arrows) "
                           "and press Set Origin.")
            pos = self.call("GET", "/position")
            if not pos.get("valid"):
                raise RuntimeError("the position is still not valid: set the origin at the top-left corner first")
        if not pos.get("at_origin"):
            self.control()
            self.call("POST", "/manual/goto-origin")
            self.wait_idle()

    def wait_idle(self, limit=120):
        t0 = time.time()
        while time.time() - t0 < limit:
            if self.call("GET", "/status").get("motion", {}).get("state") == "idle":
                return
            time.sleep(0.3)
        raise RuntimeError("the machine did not come to rest")

    def run_pattern(self, body):
        """Creates the pattern job, draws it from the origin and returns what the device reports."""
        job = self.call("POST", "/jobs/pattern", body)
        self.call("POST", "/jobs/%s/load" % job["id"])
        self.ensure_origin()
        self.drawn_with = self.settings()   # recorded with the run, before any correction is applied
        self.control()
        before = self.link.counters()
        t0 = time.time()
        self.call("POST", "/job/start")
        estimate = float(job.get("estimated_seconds") or 0)
        state = "running"
        while time.time() - t0 < max(120.0, 4 * estimate):
            st = self.call("GET", "/status")
            state = st.get("job", {}).get("state", "")
            if state not in ("running", "paused", "ready", "prepared"):
                break
            time.sleep(0.3)
        duration = time.time() - t0
        after = self.link.counters()
        pos = self.call("GET", "/position")
        length = float(job.get("path_length") or 0)
        result = {"job": job.get("id"), "points": job.get("point_count"), "length": round(length, 1),
                  "estimate_s": round(estimate, 1), "duration_s": round(duration, 1),
                  "avg_speed": round(length / duration, 1) if duration > 0 else None,
                  "end_state": state, "at_origin": pos.get("at_origin"), "physical": pos.get("physical")}
        if before or after:
            result.update({"steps_x": after.get("steps_x", 0) - before.get("steps_x", 0),
                           "steps_y": after.get("steps_y", 0) - before.get("steps_y", 0),
                           "lost": after.get("lost"), "fault": after.get("fault"),
                           "late_max_us": after.get("late_max_us"), "lag_max_us": after.get("lag_max_us")})
        print("  drawn:", json.dumps(result))
        if state != "completed":
            raise RuntimeError(f"the test drawing ended as '{state}'")
        return result

    def write(self, test, params, result, verdict):
        machine, motion = self.drawn_with
        m = {k: machine.get(k) for k in ("steps_per_unit_x", "steps_per_unit_y", "swap_xy", "invert_x", "invert_y",
                                         "travel_max_x", "travel_max_y", "draw_width", "draw_height", "calibrated")}
        mo = {k: motion.get(k) for k in ("max_speed", "default_speed", "acceleration", "deceleration", "smoothing")}
        row = [datetime.datetime.now().isoformat(timespec="seconds"), self.link.name, self.build, test,
               json.dumps(params, separators=(",", ":")), json.dumps(m, separators=(",", ":")),
               json.dumps(mo, separators=(",", ":")), json.dumps(result, separators=(",", ":")),
               json.dumps(verdict, separators=(",", ":"))]
        new = not os.path.exists(self.record)
        os.makedirs(os.path.dirname(self.record), exist_ok=True)
        with open(self.record, "a", encoding="utf-8") as f:
            if new:
                f.write("\t".join(COLUMNS) + "\n")
            f.write("\t".join(c.replace("\t", " ").replace("\n", " ") for c in row) + "\n")
        print("  recorded in", os.path.relpath(self.record, REPO))

    # -- the tests --
    def aspect(self):
        step = self.args.step
        print(f"\n== Aspect ratio: five circles, height/width {1 - 2 * step:.3f} .. {1 + 2 * step:.3f} (step {step})")
        self.pause("Shake the screen clean (the stylus stays where it is).")
        result = self.run_pattern({"pattern": "aspect", "step": step})
        pick = self.ask("Which circle looks roundest? 1-5 from the left (3, with the tick, is the current setting; "
                        "0 = cannot tell):", "0")
        choice = int(pick) if pick.isdigit() and 0 <= int(pick) <= 5 else 0
        ratio = 1 + (choice - 3) * step if choice else None
        verdict = {"roundest": choice, "ratio": ratio}
        machine, _ = self.settings()
        if choice and choice != 3:
            old = float(machine["steps_per_unit_y"])
            new = round(old * ratio, 4)
            ty, dh = int(machine["travel_max_y"] / ratio), int(machine["draw_height"] / ratio)
            ans = self.ask(f"Apply it: Y steps per unit {old} -> {new}, Y travel {machine['travel_max_y']} -> {ty}, "
                           f"drawing height {machine['draw_height']} -> {dh} units (the same distance on the screen)? [y/N]", "n")
            if ans.lower().startswith("y"):
                self.control()
                self.call("PUT", "/settings", {"machine": {"steps_per_unit_y": new, "travel_max_y": ty, "draw_height": max(50, dh)}})
                # The scale changed, so the origin was cleared; the stylus is back on it.
                self.call("POST", "/manual/origin")
                verdict["applied"] = {"steps_per_unit_y": [old, new], "travel_max_y": [machine["travel_max_y"], ty],
                                      "draw_height": [machine["draw_height"], max(50, dh)]}
                print("  applied; the origin is set again at the same place")
            if choice in (1, 5):
                print("  The roundest is at the end of the row: run the test again, the true ratio may lie further out.")
            else:
                print(f"  For a finer setting, run it again with --step {step / 2:g}.")
        self.write("aspect", {"step": step}, result, verdict)

    def repeat(self):
        rounds = self.args.rounds
        print(f"\n== Repeatability: an eight-spoke star, {rounds} rounds, each spoke out and back")
        self.pause("Shake the screen clean.")
        result = self.run_pattern({"pattern": "repeat", "rounds": rounds})
        spokes = self.ask("Is every spoke a single line, with a sharp centre? [y/n]", "")
        mark = self.ask("Is the corner mark at the origin still a single mark? [y/n]", "")
        notes = self.ask("Notes (optional):", "")
        self.write("repeat", {"rounds": rounds}, result, {"single_spokes": spokes, "single_mark": mark, "notes": notes})

    def speed(self):
        speeds = [float(s) for s in self.args.speeds.split(",") if s.strip()]
        if not 1 <= len(speeds) <= 8:
            raise RuntimeError("--speeds takes 1 to 8 values")
        print(f"\n== Speed: the same shape at {', '.join('%g' % s for s in speeds)} units/s, left to right")
        self.pause("Shake the screen clean.")
        _, motion = self.settings()
        saved = {"max_speed": motion["max_speed"], "default_speed": motion["default_speed"]}
        try:
            for i, s in enumerate(speeds):
                print(f"-- shape {i + 1}: {s:g} units/s")
                self.control()
                self.call("PUT", "/settings", {"motion": {"max_speed": max(saved["max_speed"], s), "default_speed": s}})
                result = self.run_pattern({"pattern": "speed", "slot": i, "slots": len(speeds)})
                clean = self.ask(f"Shape {i + 1}: closed and clean (square corners, round circle)? [y/n]", "")
                mark = self.ask("Is the corner mark at the origin still a single mark? [y/n]", "")
                notes = self.ask("Notes (optional):", "")
                self.write("speed", {"speed": s, "slot": i + 1, "slots": len(speeds)}, result,
                           {"clean": clean, "single_mark": mark, "notes": notes})
                if mark.lower().startswith("n"):
                    print("  Steps were lost: the counted position no longer matches the stylus. Stopping the ladder; "
                          "set the origin again at the top-left corner before the next test.")
                    break
        finally:
            self.control()
            self.call("PUT", "/settings", {"motion": saved})
            print("  motion settings restored:", saved)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("--port", default="/dev/ttyUSB0")
    p.add_argument("--http")
    p.add_argument("--tests", default="aspect,repeat,speed")
    p.add_argument("--step", type=float, default=0.05)
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--speeds", default="60,90,120,180,240")
    p.add_argument("--record")
    p.add_argument("--answers")
    p.add_argument("--set-origin", action="store_true")
    args = p.parse_args()
    link = HttpLink(args.http) if args.http else SerialLink(args.port)
    s = Session(link, args)
    st = s.call("GET", "/status")
    motion = st.get("motion", {})
    print("machine:", motion.get("driver"), "| state", motion.get("state"), "| calibrated", motion.get("calibrated"))
    if not motion.get("available"):
        sys.exit("motion is not available: " + (motion.get("fault") or motion.get("state", "")))
    s.ensure_origin()
    for name in [t.strip() for t in args.tests.split(",") if t.strip()]:
        if name not in ("aspect", "repeat", "speed"):
            sys.exit("unknown test: " + name)
        getattr(s, name)()
    s.ensure_origin()
    print("\ndone; the record is", os.path.relpath(s.record, REPO))


if __name__ == "__main__":
    main()
