#!/bin/bash
# One board round for the project-sdkconfig candidate (REQ-CHAT-20261206-007). Never moves the machine.
#   tmp/memtest/sdkround.sh <label>      runs the comparison scripts on whatever firmware is on the board
# Each script starts only when `devtool.py busy` says idle; the round stops at the first board that is not.
cd /home/dev/Sketch-O-Tron || exit 9
L="$1"; PY=python3
idle() { $PY firmware/devtool.py busy > tmp/memtest/sdkround-busy.txt 2>&1; rc=$?; [ $rc -eq 0 ] && return 0
         sleep 3; $PY firmware/devtool.py busy > tmp/memtest/sdkround-busy.txt 2>&1; }   # the first call after a quiet spell sometimes gets no answer
for step in "audit167.py" "audit167w.py" "qrcheck.py" "looksnew.py"; do
  if ! idle; then echo "STOPPED before $step: $(tail -1 tmp/memtest/sdkround-busy.txt | tr -d '\0' | cut -c1-160)"; nmcli connection up NexusPoint >/dev/null 2>&1; exit 3; fi
  echo "== $step $L $(date +%H:%M:%S)"
  SOT_SKIP_SCREENS="${SKIP:-}" $PY tmp/memtest/$step "$L" > "tmp/memtest/sdkround-$L-${step%.py}.out" 2>&1; echo "   exit $?"
  $PY - <<PYEOF
import sys
sys.path.insert(0, "/home/dev/Sketch-O-Tron/firmware")
import devtool
d = devtool.Device(); d.api("POST", "/job/clear", timeout=20); d.s.close()   # my own conversion's prepared path
PYEOF
done
nmcli connection up NexusPoint >/dev/null 2>&1
echo "== round $L done $(date +%H:%M:%S)"
