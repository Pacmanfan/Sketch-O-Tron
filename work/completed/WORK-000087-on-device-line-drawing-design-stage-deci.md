# WORK-000087: On-device line drawing: design stage decided by measurement (resolution, defaults, substitutes, input, routing, budgets)

**Test-Run:** 20261205T153103-890829
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-IMG-006, SOT-GAL-007, SOT-STO-003, SOT-PERF-001
**Decision:** ADR-000215
**Evidence:** VER-000090

## Scope

Design stage of REQ-CHAT-20261205-017 (the PC vectorizer on the board, line drawing the default look for every picture; a picture with an SVG keeps it). Answer by measurement on the 24 owner's pictures: (1) working resolution K = 0.31 ... 2; (2) fixed defaults and cheap rules against the per-picture search; (3) device substitutes (Zhang-Suen on a 1-bit mask, contour tracing, streaming hatching, banded integer Gaussian for XDoG, bitset opening, speck removal without labels, routes: postman, bounded alternatives, today's planner) with accuracy and the paper crossed; (4) input: stored 160 px copy or re-decoding; (5) memory per stage with Wi-Fi off and on, and flash. Choose the design, write the plan around the stroke IR (audit step 4.1). No change in core/ in this stage (instruction of the main session).

## Implementation

- `docs/audits/line-drawing-on-device.md` (new): the measured tables, the chosen design (tone method with fixed defaults from the 160 px canvas; five memory tiers K = 1 / 1 / 0.75 / 0.5 / 0.31 needing about 44 / 31 / 19 / 13 / 7 KB; stages A-E; tiled postman route into an ordered stroke IR; Lines the default look, Vector kept for SVG pictures), memory per stage, budgets with Wi-Fi off and on, flash estimate, expected accuracy with intervals, implementation plan in 7 steps, open questions.
- `docs/decisions/ADR-000215-on-device-line-drawing.md` (new) and its row in `docs/decisions/decisions.txt`.
- `docs/README.md`: link to the report.
- No product code changed. The prototypes (Python, labelled PROTOTYPE) and the measurement aid `pathdump.cpp` are evidence, not product code (evidence directory of this work's VER record).

## Tests

- No test added: no code changed. The measurements are the prototype runs scored by `sot-art-lab score-svg` (C++ core, built from 8240941 in a separate worktree) and listed with their commands in the evidence README; the C++ references were reproduced first (PC drawings 94.55 = measures.tsv; today's best raster look 74.30).
- `scripts/run_tests.py --tier t2 --request ...` selects the t0 checks for these documentation paths (structure, drift, doc integrity, invariants); the run is linked below as **Test-Run:**.

## Regression impact and documentation

- None on behaviour: documents and records only. Documentation: the report and the ADR are new; `docs/README.md` links the report. The requirements are unchanged in this stage; step 5 of the plan changes SOT-UI-012, SOT-IMG-006 (or a new SOT-IMG requirement), SOT-GAL-003 and SOT-STO-003 together with the code.

## Traceability

REQ-CHAT-20261205-017 -> SOT-IMG-006, SOT-GAL-007, SOT-STO-003, SOT-PERF-001 -> ADR-000215 -> WORK-000087 -> evidence (pending)

## Transitions

- 2026-12-05T20:14:04.261853+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-05T20:32:49.778891+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
