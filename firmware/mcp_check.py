#!/usr/bin/env python3
"""V3 motor-output check on the real board (REQ-CHAT-20261129-002, ADR-000209),
through the serial console only.

1. `i2cscan` on the motor bus (IO21/IO22). It shows whether the MCP23017
   answers at 0x20, and whether the bus is usable at all: a bus held low,
   for example by IO21 still loaded by a backlight transistor, fails the scan.
2. `mcp`: the output's state and the executor's counters.
3. `mcptest`: the repeatable pulse train at the owner's test rates (250 ...
   3,000 step events/s per axis), for both axes together ("xy", one write per
   event) and interleaved ("alt", independent edges). It runs under these
   conditions:
   * idle;
   * display activity (screen changes);
   * touch activity (taps);
   * Wi-Fi off and on (the access point via the API).

   Without an MCP23017 on the bus, use --model. Each transaction then takes
   its modeled bus time on the device, so the result measures the CYD's
   scheduling (task wake-up, lateness, jitter) under each condition, not the
   chip.

Timestamps are taken on the CYD around each I2C transaction. They are NOT
measurements at the A4988 inputs. The STEP high/low widths and the edges
there need a logic analyzer on STEP_X/STEP_Y/DIR_X/DIR_Y (README section 10
of hardware/electrical/v3/). The drivers stay disabled during mcptest, so
the motors never move.

    ~/.platformio/penv/bin/python firmware/mcp_check.py [--model] [--seconds 3] [--rates 250,500,...]

It RESTARTS the board first: the test changes screens and taps, and that must
not reach a board somebody is using. It asks the board before that and does
nothing while it is in use or does not answer (exit code 3); --force restarts
it all the same (firmware/devtool.py, SOT-DIAG-002).

Writes tmp/mcp_check.tsv and tmp/mcp_check.log. Results: docs/PERFORMANCE.md.
"""
import argparse
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from devtool import fresh_or_exit  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("--model", action="store_true", help="register model instead of the chip (scheduling only)")
ap.add_argument("--seconds", type=int, default=3)
ap.add_argument("--rates", default="250,500,1000,1500,2000,3000")
ap.add_argument("--patterns", default="xy,alt")
ap.add_argument("--force", action="store_true", help="restart the board even when it is in use or does not answer")
args = ap.parse_args()

dev = fresh_or_exit(args.force)   # a restart; refused while the board is in use
log = []


def note(*a):
    s = " ".join(str(x) for x in a)
    print(s, flush=True)
    log.append(s)


def wait_result(mark, timeout):
    """Waits for the "mcptest {...}" line without clearing the input (commands sent meanwhile clear it)."""
    end = time.time() + timeout
    while True:
        text = dev.raw[mark:].decode("utf-8", "replace")
        for ln in text.split("\n")[:-1]:   # complete lines only: the long result line can arrive in pieces
            ln = ln.strip()
            if ln.startswith("mcptest {"):
                try:
                    return json.loads(ln[len("mcptest "):])
                except ValueError:
                    return {"ok": False, "error": ln}
        if time.time() > end:
            return {"ok": False, "error": "no result"}
        dev.raw += dev.s.read(4096)


def start_test(rate, pattern):
    mark = len(dev.raw)
    dev.cmd("mcptest %d %d %s%s" % (rate, args.seconds, pattern, " model" if args.model else ""), accept=lambda ln: ln.startswith("mcptest "))
    return mark


def run_test(rate, pattern):
    return wait_result(start_test(rate, pattern), args.seconds + 20)


def condition(name):
    """Starts a background activity on the device for the next test; returns a stopper."""
    if name == "wifi_on":
        dev.api("PUT", "/settings", {"network": {"ap_enabled": True}})
        return lambda: dev.api("PUT", "/settings", {"network": {"ap_enabled": False}})
    return lambda: None


def busy_display(seconds):
    """Changes screens and taps while a test runs (the console stays responsive)."""
    t0 = time.time()
    k = 0
    while time.time() - t0 < seconds:
        dev.cmd("screen %d" % (k % 4), accept=lambda ln: ln.startswith("screen "))
        dev.cmd("tap 160 120", accept=lambda ln: ln.startswith("tap "))
        k += 1
        time.sleep(0.2)


note("i2cscan:", dev.cmd("i2cscan", accept=lambda ln: ln.startswith("i2cscan")))
note("mcp:", dev.cmd("mcp", accept=lambda ln: ln.startswith("mcp ")))
rows = ["condition\tpattern\trate\tok\tmode\tpulses_x\tpulses_y\texpected\tlost\tinterval_mean\tinterval_min\tinterval_max\tp2p\tsd\tlate_mean\tlate_max\ttx_mean\ttx_max\tbus_pct\tlag_max\tfault"]
for cond in ("idle", "display", "wifi_off", "wifi_on"):
    stop = condition(cond)
    for pattern in args.patterns.split(","):
        for rate in [int(r) for r in args.rates.split(",")]:
            if cond == "display":
                mark = start_test(rate, pattern)
                busy_display(args.seconds)
                r = wait_result(mark, 20)
            else:
                r = run_test(rate, pattern)
            iv = r.get("interval_x_us", {})
            lt = r.get("late_us", {})
            tx = r.get("transaction_us", {})
            row = [cond, pattern, rate, r.get("ok"), r.get("mode"), r.get("pulses_x"), r.get("pulses_y"), r.get("expected"), r.get("lost"),
                   iv.get("mean"), iv.get("min"), iv.get("max"), iv.get("p2p"), iv.get("sd"), lt.get("mean"), lt.get("max"), tx.get("mean"), tx.get("max"),
                   r.get("bus_util_pct"), r.get("lag_max_us"), r.get("fault", r.get("error", ""))]
            rows.append("\t".join(str(x) for x in row))
            note(cond, pattern, rate, json.dumps(r)[:400])
    stop()
note("trouble:", dev.trouble())
os.makedirs("tmp", exist_ok=True)
open("tmp/mcp_check.tsv", "w").write("\n".join(rows) + "\n")
open("tmp/mcp_check.log", "w").write("\n".join(log) + "\n")
print("wrote tmp/mcp_check.tsv")
