# Request: The t2 browser test runs the shared simulator whatever build tree the run was gi

**Request ID:** REQ-AUTO-20261208-004
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-08T22:07:58-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The t2 browser test runs the shared simulator whatever build tree the run was given: scripts/test_manifest.json, suite sot_web, has the fixed command `node tests/web/e2e.mjs build/debug/sketch-o-tron-sim`, so `scripts/run_tests.py --tier t2 --request <file> --build --build-dir build/<name>-debug` builds the request's code in its own tree and then tests build/debug/sketch-o-tron-sim, which may be older code or another request's. Observed 2026-12-08: the run 20261208T214809-3465100 of REQ-CHAT-20261206-013 (build tree build/heapmin-debug) passed sot_web against the shared simulator of 2026-12-07, which did not contain the change; the agent ran the browser test by hand on its own build (40 checks passed, no run id) and recorded that in VER-000153. AGENTS.md recommends a per-request build tree, so a passing t2 run does not show that the request's own simulator passes the browser test. Expected: the suite's command uses the run's build directory (as the CMake-built suites do), and a test in scripts/tests holds it.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUILD (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests BUILD: build/compile/link failure in the request statement)
  - evidence: 'fixed' [head]; 'does not' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Reported by the agent of REQ-CHAT-20261206-013 in its hand-back of 2026-12-08 and checked by the coordinator in scripts/test_manifest.json (suite sot_web: the command is node tests/web/e2e.mjs build/debug/sketch-o-tron-sim).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-09T04:23:19.393409+00:00

> Second observation in the same manifest (2026-12-08, REQ-AUTO-20261208-001): the suite sot_simulator lists "ui/**" among its sources, so a change of ui/web/ alone makes its binary sot_simulator_tests STALE ("ui/web/app.js is newer than the binary"), and `--build` cannot clear it: the binary compiles ui/cyd/ only, and its tests serve a web root of their own (tests/simulator/test_simulator.cpp, net_static_files_cannot_escape_the_web_root), never ui/web/. Run 20261208T231827-3951506 was BLOCKED by it; the binary was deleted so that --build relinked it (run 20261208T232142-80748, PASS). Expected: the suite names ui/cyd/** (or what it really compiles), so that a page change selects the browser group and not a stale simulator binary.


## Follow-up Context

Reported by the agent of REQ-CHAT-20261206-013 in its hand-back of 2026-12-08 and checked by the coordinator in scripts/test_manifest.json (suite sot_web: the command is node tests/web/e2e.mjs build/debug/sketch-o-tron-sim).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000145
- Evidence: pending
