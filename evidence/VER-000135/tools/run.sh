#!/bin/bash
# run.sh <tag> <picture file> <order> [settings]   -> appends to trace/out-<weights>.txt
# run in a scratch directory that holds weights.py, the disassembly and the instrumented build under trace/build
W=${WEIGHTS:-trace/w.txt}
SOT_TRACE_WEIGHTS=$W SOT_TRACE_OUT=${OUT:-trace/out.txt} SOT_TRACE_TAG="$1" SOT_MEMLAB_FILE="$2" SOT_MEMLAB_ORDER="$3" SOT_MEMLAB_SET="$4" SOT_MEMLAB_IDLE=103328 SOT_MEMLAB=1 SOT_MEMLAB_NOTES=1 \
  trace/build/sot_unit_tests memory_lab_runs_a_given_sequence_on_the_model 2>&1 | grep -E "LAB model look|LAB note|FAIL|failed" | cut -c1-200
