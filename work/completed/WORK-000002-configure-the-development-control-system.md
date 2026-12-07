# WORK-000002: Configure the development-control system for Sketch-O-Tron

**Test-Run:** 20261124T001640-2782383
**Test-Run:** 20261206T232612-786422
**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-11-24-process-change-configure-the-d-req-chat-20261124-001.md
**Requirements:** REQ-DEVOPS-047, REQ-DEVOPS-046
**Decision:** ADR-000205
**Evidence:** VER-000002, VER-000140

## Scope

Configure the development-control system for Sketch-O-Tron (REQ-CHAT-20261124-001, a process
change: `AGENTS.md` and `devsys.json` are protected). The framework had been installed with its
neutral template. This work gives it the project's build, source roots, architecture rules, test
suites and the project-specific sections of the constitution. No lifecycle, completion,
traceability or verification rule of the framework is changed (ADR-000205).

## Implementation

Committed on 2026-11-24 in 86321f1 by agent-dev-20261123212513-b99e01. This section was the
template text until 2026-12-06 and is written from that commit and ADR-000205.

- `devsys.json`: the project name; the source roots (`core`, `ui/cyd`, `firmware/src`,
  `simulator/src`); the build adapter `cmake` with `build/debug`; test selection by globs; four
  architecture rules (`core-portable`, `ui-no-step-generation`, `api-no-step-generation`,
  `no-motor-gpio`); the paths that need no test run (documentation, hardware reference files,
  examples).
- `AGENTS.md`: the title and every project-specific section filled in for Sketch-O-Tron:
  authority of the product requirements and the documented formats, repository constraints,
  test data, the runner commands and the firmware build, deployment by flashing, crash
  diagnostics on the device, user documentation.
- `scripts/test_manifest.json`: the product suites `sot_unit` (t1), `sot_integration`,
  `sot_simulator`, `sot_image_regression`, `sot_web` and `sot_firmware` (t2).
- ADR-000205 and its row in `docs/decisions/decisions.txt`.

Later changes to the same files belong to other requests and have their own decisions (the
motor-hardware rule, ADR-000222; the gate's rule about failed runs, ADR-000226; the suites added
to the registry since).

## Review

A process change needs the owner's review (`docs/process/process-protection.md`). The request
waited in needs-review from 2026-11-24.

On 2026-12-06 the owner was asked whether to approve the setup as configured on 24 November
(ADR-000205) and chose "Approve (Recommended)": the approval is recorded in the ticket and the
ticket closes once its tests pass through the normal gate. The answer is the request's follow-up
of 2026-12-06T23:54:19Z, and ADR-000205 names it. It is not a gate waiver.

## Tests

- No test was added by this work. It registered the product suites, which every later request
  has run.
- Run of 2026-11-24, 20261124T001640-2782383 (VER-000002): t0 passed (structure, drift, doc
  integrity, invariants). `scripts/unit` failed in two cases,
  `test_workers.Identity.test_no_machine_specific_paths` and
  `test_no_vendor_identity_outside_the_documented_exception`. Both scanned the git-ignored
  local `auto_ci_cd/` folder; no project file was among the hits. The run is classified FAIL
  and stays linked.
- The cause was removed on 2026-12-03 by another request: the two checks skip that folder
  (ADR-000211, commit ad80994).
- Run of 2026-12-06 for this request, after it was claimed again and its two code files
  (`devsys.json`, `scripts/test_manifest.json`) were registered again: the whole t2 tier with
  `--no-cache` in a build tree of its own (`build/devsys-setup-debug`). It holds the same five
  groups as the run of 2026-11-24: run 20261206T232612-786422, PASS, 5 of 5 jobs executed, none
  cached (devsys/structure, audits/drift, audits/doc_integrity, audits/invariants and
  scripts/unit, the whole development-system suite, 392.7 s). VER-000140.
- The completion gate lists the run of 2026-11-24 as superseded by that run (REQ-DEVOPS-019,
  ADR-000226). The request's code is not the same in the two runs: other requests changed both
  files in between.

## Regression impact and documentation

- Every request since 2026-11-24 has been built, tested and gated under this configuration.
  Completing the ticket changes no file of the configuration.
- Nothing is changed on 2026-12-06 except records: this work record, ADR-000205 (the owner's
  review), the request file and the new evidence. `devsys.json` and
  `scripts/test_manifest.json` are registered so that the run's fingerprint covers them; they
  are not edited.
- Documentation: `AGENTS.md` is itself the document this work filled in.
  `docs/process/configuration.md` describes `devsys.json`; nothing in it changes.
- No firmware, CAD or printed part is touched; the board was not used.

## Traceability

REQ-CHAT-20261124-001 -> REQ-DEVOPS-047, REQ-DEVOPS-046 -> ADR-000205 (ACCEPTED, the owner's review of 2026-12-06) -> WORK-000002 -> the evidence named in the header

## Transitions

- 2026-11-24T05:04:29.591784+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-24T05:23:36.768665+00:00 active -> needs-review by agent-dev-20261123212513-b99e01: process change: human review required; gate blocked only by two pre-existing environmental framework tests (VER-000002)
- 2026-12-07T04:25:14.721501+00:00 needs-review -> active by agent-dev-20261206225657-dc6526
- 2026-12-07T04:33:08.352978+00:00 active -> completed by agent-dev-20261206225657-dc6526
