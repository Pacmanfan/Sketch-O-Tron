#!/usr/bin/env python3
"""Sketch-O-Tron — builds the firmware as a test step.

The firmware is built by PlatformIO, not by CMake, so a change under core/,
ui/cyd/ or firmware/ is only verified for the device when this passes.
First it runs the tests of the firmware's host tools (firmware/tests: the
partition table, the size check and the LittleFS move, ADR-000214); the
build itself then fails when firmware.bin does not fit its partition
(firmware/size_check.py). PLATFORMIO_BUILD_DIR, when set, keeps the build out
of the shared build/pio tree.
Exit codes: 0 built, 1 a tool test or the build failed, 3 PlatformIO is not
installed (the check did not run: BLOCKED / ENVIRONMENTAL, never a pass).
"""
import os
import shutil
import subprocess
import sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
pio = shutil.which("pio") or os.path.expanduser("~/.platformio/penv/bin/pio")
if not os.path.isfile(pio):
    print("BLOCKED: PlatformIO (pio) was not found; the firmware build did not run")
    sys.exit(3)
env = sys.argv[1] if len(sys.argv) > 1 else "cyd"
tools = subprocess.run([sys.executable, "-m", "unittest", "discover", "-s", os.path.join(root, "firmware", "tests"), "-v"],
                       cwd=root, capture_output=True, text=True)
print("\n".join((tools.stdout + tools.stderr).strip().splitlines()[-30:]))
if tools.returncode != 0:
    print("FAIL firmware tool tests (firmware/tests)")
    sys.exit(1)
res = subprocess.run([pio, "run", "-e", env], cwd=root, capture_output=True, text=True)
tail = (res.stdout + res.stderr).strip().splitlines()[-25:]
print("\n".join(tail))
if res.returncode == 0:
    print("PASS firmware build (%s)" % env)
sys.exit(0 if res.returncode == 0 else 1)
