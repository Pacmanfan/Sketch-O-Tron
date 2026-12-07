#!/usr/bin/env python3
"""Board check of 1f7d8ff (REQ-CRASH-20261206-002): the Jobs screen a page at a time and the pool floor.
No restart on open; refuses when the board is in use. Never moves the machine; cancels the delete question.
    python3 tmp/memtest/jobscheck.py <label>   -> tmp/memtest/jobscheck-<label>.log"""
import subprocess, sys, time
sys.path.insert(0, "/home/dev/Sketch-O-Tron/firmware"); sys.path.insert(0, "/home/dev/Sketch-O-Tron/tmp/memtest")
LABEL = sys.argv[1] if len(sys.argv) > 1 else "run"
busy = subprocess.run([sys.executable, "/home/dev/Sketch-O-Tron/firmware/devtool.py", "busy"], capture_output=True, text=True)
if busy.returncode != 0:
    sys.exit("the board is not idle (%s). Nothing was done." % busy.stdout.strip()[-160:])
sys.argv = [sys.argv[0], "jobscheck"]
import devtool, memtest, frag  # noqa: E402
from memtest import say  # noqa: E402
memtest.OUT = open("/home/dev/Sketch-O-Tron/tmp/memtest/jobscheck-%s.log" % LABEL, "w")
d = devtool.Device()
crashed = False


def cmd(c, secs=1.5):
    global crashed
    out = frag.lines(d, c, seconds=secs)
    raw = getattr(d, "raw", b"")[-4000:].decode("utf-8", "replace")
    if any(k in raw for k in ("Guru Meditation", "rst:0x", "Backtrace")) and not crashed:
        crashed = True
        say("  !! RESTART / CRASH after `%s`" % c)
    return " | ".join(l.strip() for l in out)[:260]


def look(title):
    say("  %-42s %s | %s" % (title, cmd("where", 1.0), cmd("lvmem", 1.2)))


say("== jobscheck %s %s" % (LABEL, time.strftime("%Y-%m-%d %H:%M:%S")))
c, jobs = d.api("GET", "/jobs", timeout=20)
say("  jobs stored: %s" % len((jobs or {}).get("jobs", [])) if isinstance(jobs, dict) else "  jobs: ?")
look("before")
say("  heap: " + cmd("heap")[:170])
say("  screen 8 -> " + cmd("screen 8", 2.5)); time.sleep(1.5)
look("Jobs, page 1")
for i in range(2, 9):
    cmd("tap 116 221", 1.2); time.sleep(0.8)
    look("Jobs, next page (%d)" % i)
for i in range(3):
    cmd("tap 26 221", 1.2); time.sleep(0.8)
look("Jobs, after 3 x previous page")
cmd("tap 160 106", 1.2); time.sleep(0.8)
look("first row tapped (menu: Load / Delete)")
cmd("tap 156 98", 1.2); time.sleep(0.8)
look("Delete tapped (question)")
cmd("tap 81 175", 1.2); time.sleep(0.8)
look("Cancel tapped")
c, jobs2 = d.api("GET", "/jobs", timeout=20)
say("  jobs stored afterwards: %s" % len((jobs2 or {}).get("jobs", [])) if isinstance(jobs2, dict) else "  jobs: ?")
say("  screen 0 -> " + cmd("screen 0", 2.0)); time.sleep(1.0)
cmd("tap 221 151", 1.2); time.sleep(1.0)
look("Jobs reached by touch from the main screen")
say("  screen 14 -> " + cmd("screen 14", 2.0)); time.sleep(1.5)
look("back on the simple mode's picture screen")
say("  heap: " + cmd("heap")[:170])
for ln in d.trouble():
    say("TROUBLE:", ln[:700])
d.s.close()
say("== done" + (" (WITH A RESTART)" if crashed else ""))
