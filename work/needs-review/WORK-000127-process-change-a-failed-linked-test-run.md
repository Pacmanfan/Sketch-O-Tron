# WORK-000127: Process change: a failed linked test run stops failing the completion gate once a later full run supersedes it (proposed, for the owner's review)

**Status:** needs-review
**Type:** process-change
**Request:** requests/processing/2026-12-06-process-change-the-completion--req-chat-20261206-008.md
**Requirements:** REQ-DEVOPS-019, REQ-DEVOPS-009, REQ-DEVOPS-046, REQ-DEVOPS-023
**Decision:** ADR-000226
**Evidence:** pending

## Scope

Process change: a linked test run classified FAIL stops failing the completion gate once a later
full run supersedes it (REQ-CHAT-20261206-008; the owner: "go ahead and change the gate rule").
Two steps, as with ADR-000222 / WORK-000117: the wording is proposed in ADR-000226 and the owner
approves, changes or rejects it; only then are the protected files and the gate changed.

The four tickets named in the request are outside this work. No gate waiver is used.

## Implementation

Step 1, prepared for the owner's review (`docs/process/process-protection.md`). Nothing protected
is changed: `AGENTS.md`, `docs/requirements/development_operations.md` and
`scripts/completion_gate.py` are as they were, and none of them is registered in the claim.

- `docs/decisions/ADR-000226-failed-test-run-superseded-by-a-later-full-pass.md` (PROPOSED):
  - why the rule must change (four tickets blocked by a failure that was dealt with; a recorded
    failed run blocks a ticket for good while an unrecorded one does not);
  - the rule in plain words (sections 1 to 4);
  - the exact text for REQ-DEVOPS-009, REQ-DEVOPS-019, `docs/requirements/requirements.txt` and
    the `AGENTS.md` sentence (sections 5 and 6);
  - the exact change to `scripts/completion_gate.py` (Appendix A);
  - how the rule could be misused, with the test for each way, and the residual risk.
- `docs/decisions/decisions.txt`: the PROPOSED row.
- The request file: the intent and the traceability lines.
- Prepared in the scratch area, local and uncommitted (`tmp/gate-rule/`):
  - `gate-rule.patch`, sha256 `b4348e61d54938a4959152af4c0b32ff66a6318e8d86a1540852c1c74e91bd2b`: `scripts/completion_gate.py`, the new
    `scripts/tests/test_completion_gate_superseded_runs.py` (39 cases), one docstring sentence in
    `scripts/tests/test_completion_gate_test_run.py`;
  - `gate-rule-docs.patch`, sha256 `e9df4bb73dcdc1e7a3c9eb335428ae895880ff1f9b68a8446472771d09c4adba`: `AGENTS.md`,
    `docs/requirements/development_operations.md`, `CI_CD.md`, `docs/process/recovery.md`,
    `docs/verification/tests.md`;
  - `requirements-row.txt`: the manifest row of ADR-000226 section 5;
  - `mutate.py` and `results/`: the mutation check and the logs below.

Decisions taken in the ADR that the request left open:

- "Covers" is decided by suite group: the later run contains every group of the failed run, and
  itself ran and passed each group that failed. CACHED, FLAKY and EXPECTED do not count for a
  group that failed.
- The later run's fingerprint must cover the code files the failed run's covered. A released
  ticket that is resumed has a claim with nothing registered; without this condition "on the
  current code" would mean nothing for it.
- TIMEOUT follows the rule for FAIL. A CRASH is superseded only when the request's code also
  differs between the two runs.
- EMPTY and INTERRUPTED linked runs are left as they are; ADR-000226 section 4 asks the owner.

Step 2, after the owner's answer is recorded in the request file: register the paths, apply
exactly what was approved (the two patches, the manifest row, the date in REQ-DEVOPS-019), run
t2 for this request, set ADR-000226 to ACCEPTED, complete through the gate.

## Tests

Run on the prepared change in a scratch worktree of commit 88ac385 (`tmp/gate-rule/wt`, detached,
removed afterwards). The main tree's gate is unchanged, so no run is linked here and none of
this is gate evidence; step 2 runs t2 for the request.

- `python3 -m unittest scripts.tests.test_completion_gate_superseded_runs scripts.tests.test_completion_gate_test_run scripts.tests.test_completion_gate_checklists`:
  66 tests, OK. 39 are new: 34 run the real gate on written run records, one condition per case;
  5 drive `scripts/run_tests.py`, `scripts/evidence.py` and the gate on a throw-away project,
  through to completion. The 11 and 16 existing gate cases are unchanged and pass.
  Log: `tmp/gate-rule/results/gate-tests-patched.txt`.
- The new module against the gate as it is today: all 39 cases fail
  (`tmp/gate-rule/results/new-tests-on-unpatched-gate.txt`).
- `python3 scripts/run_tests.py --tier t2 --no-cache --paths <the eight changed files>` in the
  scratch worktree: run 20261206T195331-3444340, classification PASS, 5 of 5 jobs executed:
  devsys/structure, audits/drift, audits/doc_integrity, audits/invariants and scripts/unit (the
  whole development-system suite, 384.6 s). A `--paths` run in a scratch tree; its record is kept
  as `tmp/gate-rule/results/run-20261206T195331-3444340.json`.
- An earlier scratch run, 20261206T194347-3343393, is INTERRUPTED. It was stopped to add the
  code-file condition and is not a result.
- Mutation check, `python3 tmp/gate-rule/mutate.py tmp/gate-rule/wt`: 20 single changes to the
  patched gate, each removing or weakening one condition or one report. Each made at least one
  records case fail; none survived (`tmp/gate-rule/results/mutation.txt`).
- `git apply --check` of both patches against the main tree at b009a66: both apply.
- Main tree, after the records were written: `scripts/drift_detect.py` 0 FAIL (7 WARN, none
  about this request), `scripts/doc_integrity.py` PASS, `scripts/invariant_check.py --strict`
  PASS (4 rules).
- The prepared gate, run read-only against WORK-000035, WORK-000002, WORK-000006 and WORK-000040
  (no `--record`, nothing written): each still fails, with the reason named above.
- Not run: the firmware build and the product suites. No product file is among the eight.

## Regression impact and documentation

- Step 1 changes records only. No code, test, protected artifact, firmware, CAD or printed part
  is touched; the board was not used.
- After approval the change affects every work record with a linked failed run: the four tickets
  of the request and, as read on 2026-12-06, WORK-000059, WORK-000080, WORK-000094, WORK-000095
  and WORK-000106. For each the gate keeps failing until a full later run for its request passes
  on its current code and is linked.
- Gate records gain `superseded_test_runs` and `gate_version` 4. Nothing reads the new field
  except people and the tests.
- Documentation prepared with the change: `AGENTS.md`, REQ-DEVOPS-009 and REQ-DEVOPS-019,
  `CI_CD.md`, `docs/process/recovery.md`, `docs/verification/tests.md`. ADR-000186 keeps its
  text; ADR-000226 names it as what it builds on.

## The four tickets after the rule is in (reported, nothing done)

Read on 2026-12-06. All four requests are in `requests/needs-review/` and their claims were
released. Run read-only against them, the prepared gate reports for each linked failed run
"not superseded: the request has no claim, so its current code cannot be compared".

Each ticket needs, in this order:

1. its request claimed again (`scripts/claim.py --claim-request`); the new claim has no
   registered path;
2. its work record back in `active` (WORK-000035, WORK-000002, WORK-000040; WORK-000006 is in
   `work/active/` already);
3. its code files registered again (`scripts/claim.py --own`), as the failed run's record lists
   them under `request_code_paths`; where another request holds one, a path-request or a wait;
4. a full run for the request, `scripts/run_tests.py --tier t2 --request <file> --no-cache`
   (with `--build` where a binary is STALE): PASS, with every group of the failed run in it;
5. that run linked in a new VER record (`scripts/evidence.py create --test-run`);
6. the gate, which then lists the failed run as superseded; completion, commit, release.

Per ticket:

- **REQ-CHAT-20261128-002, WORK-000035 (V1 wiring reference).** Failed run
  20261128T214426-1850025: `scripts/unit` failed; the run also held `sot_electrical/wiring` and
  the four t0 groups. Code file to register: `scripts/test_manifest.json`, held today by
  REQ-CHAT-20261206-006. The gate fails today on the work state (needs-review) and on the
  failed run, on nothing else. Its escalation section offers a waiver or moving `auto_ci_cd/`;
  ADR-000211 made both unnecessary, which the resuming agent records.
- **REQ-CHAT-20261124-001, WORK-000002 (development system configured, a process change).**
  Failed run 20261124T001640-2782383: `scripts/unit` failed; the run also held the four t0
  groups. Code files to register: `devsys.json` and `scripts/test_manifest.json`. `devsys.json`
  is protected; the work record is `Type: process-change` with ADR-000205, so the gate's
  protection check is met. Beyond the gate:
  - the work record's Implementation, Tests and Regression sections are still the template
    text; the gate does not fail on that, and the record has to be written before completion;
  - ADR-000205 has read ACCEPTED since 2026-11-24; the owner's approval of 2026-12-06 is a
    follow-up in the request file, uncommitted in the working tree (the request has no claim).
    It is committed with the request when it is resumed, and ADR-000205 and the work record
    then name it.
- **REQ-CHAT-20261124-005, WORK-000006 (touch calibration).** Failed run
  20261124T195826-1082045: `sot_web/browser` failed (checks named "refusal" and "motion"). Two
  later full runs of the ticket passed and are linked (20261124T200346-1097616,
  20261124T200440-1100197), but they ran on the code of 2026-11-24; the 17 code files have
  changed since, so a new run is needed. Several of them (`ui/cyd/`) are held today by
  REQ-CRASH-20261206-002. The warning will name "refusal" as a failed case the later run does
  not list; VER-000007 explains it (the passing check prints other words). Beyond the gate:
  - the work record's body is still the template text;
  - VER-000006 says the calibration has not been carried out by a person on the board. The
    gate reads open items in the work record only, so it will pass without that. The ticket
    still needs the owner at the screen, or the owner's word that it is out of scope.
- **REQ-CHAT-20261129-002, WORK-000040 (V3).** Failed runs 20261129T120548-598815 and
  20261129T121315-693185: `scripts/unit` failed in both. One later run can supersede both. It
  has to hold all 14 groups, among them `sot_firmware/build` (PlatformIO on the PATH) and
  `sot_web/browser`. 33 code files to register, several held today. `sot_simulator/gui` was
  FLAKY in both runs (the kiosk rapid-tap case); FLAKY there again does not stop the
  supersession, a plain failure does. Beyond the gate: the request's definition of done names
  hardware tests (the device timing with `firmware/mcp_check.py`, the logic-analyzer waveforms,
  the safe start-up and motor tests of `hardware/electrical/v3/README.md` section 10, a
  measured step-rate limit in place of the provisional 1,000 events/s). VER-000042 lists them
  as outstanding. Which of them later tickets have covered has to be checked before this one
  is completed.

## Escalation 2026-12-06

Reason: a change of the completion rule and of protected artifacts (`AGENTS.md`,
`docs/requirements/development_operations.md`) needs the owner's review
(`docs/process/process-protection.md`, `docs/process/escalation.md`).

Evidence: ADR-000226, "Decision (proposed)" and "Residual risk".

Options:

* (A) Approve as written. Step 2 applies sections 5 to 8 of ADR-000226 word for word.
* (B) Approve with a change. The ADR names the choices it made that the owner may want
  otherwise: a crash (never superseded, or treated like any failure); EMPTY and INTERRUPTED
  linked runs (follow the same rule); the code-file condition for a resumed ticket (drop it).
* (C) Reject. The rule stays; each blocked ticket needs a waiver or stays open.

## Traceability

REQ-CHAT-20261206-008 -> REQ-DEVOPS-019, REQ-DEVOPS-009, REQ-DEVOPS-046, REQ-DEVOPS-023 -> ADR-000226 -> WORK-000127 -> evidence (pending, after the owner's review)

## Transitions

- 2026-12-07T00:42:22.070901+00:00 created in active by agent-dev-20261206191914-427fbe
- 2026-12-07T01:03:35.265652+00:00 active -> needs-review by agent-dev-20261206191914-427fbe: Process change prepared (ADR-000226, PROPOSED): the completion rule, AGENTS.md and development_operations.md change only after the owner approves, changes or rejects the wording in ADR-000226
