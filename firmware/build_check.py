#!/usr/bin/env python3
"""Sketch-O-Tron — builds the firmware as a test step.

The firmware is built by PlatformIO, not by CMake, so a change under core/,
ui/cyd/ or firmware/ is only verified for the device when this passes.
Exit codes: 0 built, 1 build failed, 3 PlatformIO is not installed (the
check did not run: BLOCKED / ENVIRONMENTAL, never a pass).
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
res = subprocess.run([pio, "run", "-e", env], cwd=root, capture_output=True, text=True)
tail = (res.stdout + res.stderr).strip().splitlines()[-25:]
print("\n".join(tail))
if res.returncode == 0:
    print("PASS firmware build (%s)" % env)
sys.exit(0 if res.returncode == 0 else 1)
