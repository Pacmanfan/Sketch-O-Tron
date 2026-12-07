# ADR-000226: A failed linked test run is superseded by a later full pass

**Status:** ACCEPTED (human review 2026-12-06: the owner approved it as written, "approve ADR-000226 as written"; recorded in the request, follow-up 2026-12-07T03:56:19Z)
**Date:** 2026-12-06
**Type:** process change (protected artifacts: `AGENTS.md`, `docs/requirements/development_operations.md`; completion rule: `scripts/completion_gate.py`)
**Requirements:** `docs/requirements/development_operations.md` REQ-DEVOPS-019 (completion gate), REQ-DEVOPS-009 (verification evidence), REQ-DEVOPS-046 (recorded test runs), REQ-DEVOPS-023 (process protection)
**Request:** REQ-CHAT-20261206-008
**Builds on:** ADR-000186 (tiered test execution and run records), ADR-000199 (gate records), ADR-000185 (protected artifacts)

## Context

### The rule before this change

A work record names the test runs its evidence rests on
(`**Test-Run:** <run id>`, written by `scripts/evidence.py`).
`docs/requirements/development_operations.md`, REQ-DEVOPS-009, said:

> `scripts/completion_gate.py` SHALL fail a linked run that failed and a
> request whose code changed after its latest linked run, and SHALL warn
> when no run is linked.

`AGENTS.md`, Build and Tests, said the same:

> `scripts/completion_gate.py` fails a linked run that failed and a request
> whose code changed after its latest linked run.

The gate did exactly that. Every linked run classified FAIL failed the gate,
whatever later runs showed. No tool removes a link. Removing one by hand
would hide the failure.

### What it blocked

Four tickets could not complete. In each, the failure was dealt with long ago.
The runs below were read from their records on 2026-12-06.

| Ticket | Work | Linked failed run | What failed | What became of it |
|---|---|---|---|---|
| REQ-CHAT-20261128-002 (V1 wiring) | WORK-000035 | 20261128T214426-1850025 | `scripts/unit` | two identity tests scanned the git-ignored `auto_ci_cd/` folder; ADR-000211 fixed that |
| REQ-CHAT-20261124-001 (development system set up) | WORK-000002 | 20261124T001640-2782383 | `scripts/unit` | the same |
| REQ-CHAT-20261124-005 (touch calibration) | WORK-000006 | 20261124T195826-1082045 | `sot_web/browser`, two checks | a race in the test, fixed (VER-000007); two later full runs passed and are linked |
| REQ-CHAT-20261129-002 (V3) | WORK-000040 | 20261129T120548-598815 and 20261129T121315-693185 | `scripts/unit` | the same as the first two |

Five more open work records held a linked failed run: WORK-000059,
WORK-000080, WORK-000094, WORK-000095 and WORK-000106. No test crashed in
any of these runs.

### A side effect of the rule as it was

The gate sees only the runs a record links, and the agent chooses which runs
to link (`scripts/evidence.py create --test-run`). An agent that recorded its
failed run blocked its own ticket for good. An agent that linked only its
last, passing run did not. The four tickets were blocked because their
failed runs were recorded.

### The owner's decision

On 2026-12-06 the coordinator offered three options: change the rule, waive
each ticket, or leave them open. The owner answered "go ahead and change the
gate rule" (REQ-CHAT-20261206-008). This is not a waiver for any ticket.

## Decision

### 1. The rule

A linked run classified FAIL fails the gate, as today, unless a later run
**supersedes** it. A run supersedes a failed run only when all of this is
true:

1. **Linked.** It is linked to the same work record: a `**Test-Run:**` line
   of the record or of its evidence.
2. **Later.** It finished after the failed run.
3. **For this request.** It was run with `--request` for the request the
   work record links. A run with `--paths` or `--base`, or for another
   request, does not count.
4. **Passed.** It is classified PASS and was not run with `--allow-stale`.
   A run that is FAIL, EMPTY, INTERRUPTED or BLOCKED (a suite STALE, MISSING
   or ENVIRONMENTAL) does not count.
5. **Same or higher tier.** Its tier includes the failed run's tier. A
   failed t2 run needs a t2 or t3 run. A failed run of a lane (perf, stress,
   soak, live, package) needs a run of that lane.
6. **Covers the failed run.** It contains every suite group the failed run
   contained. It ran each group that failed (FAIL, TIMEOUT or CRASH) again
   itself, and that group passed in it: the group's status is PASS. CACHED,
   FLAKY and EXPECTED do not count for a group that failed.
7. **On the current code.** Its request fingerprint equals the fingerprint
   of the request's registered code now, and that fingerprint covers every
   code file the failed run's fingerprint covered. A request that was
   released and is resumed has to register its code again first. Without a
   claim none of this can be shown, and nothing is superseded.

A failed run whose record does not name the group that failed cannot be
superseded.

### 2. A crash

If a test case crashed in the failed run (CRASH), one more condition
applies:

8. **Changed code.** The request's code differs between the two runs: their
   fingerprints differ.

A crash that does not show again on the same code is intermittent, not
fixed. It keeps failing the gate until the owner decides, as today.

### 3. What the gate reports

* A superseded run is listed under WARN, never under PASS:
  `test run A: FAIL (...) — superseded by later run B (PASS, tier t2, on the
  request's current code), which ran and passed <groups>; the failed run
  stays linked (ADR-000226)`.
* The same line says when the request's code is the same in both runs ("the
  cause was outside it or is intermittent").
* It names a crash in the failed run.
* It names each failed case that the later run does not list as passed.
* The gate record (`evidence/gates/<WORK-ID>.json`) holds the warning and a
  new field, `superseded_test_runs`: the failed run, the run that supersedes
  it and the groups run again. `gate_version` becomes 4.
* A failed run that is not superseded fails the gate as today. Its FAIL line
  now says why, for example `not superseded: run B did not contain
  scripts/unit`.
* The failed run stays linked. Nothing removes a link.

### 4. What does not change

* A failed run with no superseding run fails the gate.
* A request whose code changed after its latest linked run fails the gate.
* A linked EMPTY or INTERRUPTED run fails the gate. A later run does not
  supersede it. The owner's decision was about failed runs; say so if these
  two should follow the same rule.
* A code change still needs a linked run that passed and includes tier
  `completion.min_tier`.
* The waiver (`--waive-gate`) is not widened. The quarantine
  (`scripts/test_quarantine.json`) is untouched. No other gate check
  changes.

### 5. The requirement text

`docs/requirements/development_operations.md`, REQ-DEVOPS-009, the sentence
quoted above becomes:

> `scripts/completion_gate.py` SHALL fail a linked run that failed unless a
> later linked run supersedes it (REQ-DEVOPS-019, ADR-000226), SHALL fail a
> request whose code changed after its latest linked run, and SHALL warn
> when no run is linked.

REQ-DEVOPS-019 gains this paragraph after its present text. `DATE-APPLIED`
is replaced by the date of the change:

> *Amended DATE-APPLIED (ADR-000226, REQ-CHAT-20261206-008): superseded
> failed runs.* A linked run classified FAIL SHALL fail the gate unless a
> later run supersedes it. A run supersedes a failed run only when all of
> the following hold: it is linked to the same work record; it finished
> later; it was run with `--request` for the work record's request; it is
> classified PASS and was not run with `--allow-stale`; its tier includes
> the failed run's tier; it contains every suite group the failed run
> contained; it executed each group that failed (FAIL, TIMEOUT or CRASH) and
> that group passed there (PASS; CACHED, FLAKY and EXPECTED do not count);
> its request fingerprint equals the request's current fingerprint; and that
> fingerprint covers every code path the failed run's fingerprint covered (a
> claim that was released and resumed has to register the request's code
> again). When a case CRASHED in the failed run, the two runs' request
> fingerprints SHALL also differ: a crash that does not show again on the
> same code is intermittent, not fixed. Without a claim, or when the failed
> run's record does not name the group that failed, no run supersedes it.
> The failed run SHALL stay linked. The gate SHALL report every superseded
> run as a warning
> that names both runs and the groups run again, says when the request's
> code is the same in both runs, names a crash, and names the failed cases
> the later run does not list as passed; it SHALL write the superseded runs
> to the gate record (`superseded_test_runs`). EMPTY and INTERRUPTED linked
> runs SHALL NOT be superseded. The rule about code changed after the latest
> linked run, the waiver (`--waive-gate`) and the quarantine are unchanged.
> Verification: `scripts/tests/test_completion_gate_superseded_runs.py`.

`docs/requirements/requirements.txt` gains one row:

> gate-superseded-failed-runs | development_operations.md | REQ-DEVOPS-019, REQ-DEVOPS-009 (amended: a linked test run classified FAIL no longer fails the completion gate once a later linked run supersedes it - run with --request for the same request, same or higher tier, PASS without --allow-stale, every group of the failed run present, each failed group executed and PASS (not CACHED / FLAKY / EXPECTED), on the request's current code with a fingerprint covering the failed run's code paths; a crash also needs changed request code; the failed run stays linked and the gate reports and records the supersession; EMPTY / INTERRUPTED runs, the code-changed rule, the waiver and the quarantine unchanged; ADR-000226, WORK-000127, REQ-CHAT-20261206-008; process-change, owner's review) | scripts/tests/test_completion_gate_superseded_runs.py, scripts/tests/test_completion_gate_test_run.py

### 6. AGENTS.md

In Build and Tests, the sentence quoted above becomes:

> `**Test-Run:** <run id>` — `scripts/completion_gate.py` fails a linked run that
> failed, unless a later linked run supersedes it: a run with `--request` for
> the same request, of the same or a higher tier, that passed on the request's
> current code, contains every group of the failed run and itself ran and
> passed the groups that failed (not CACHED, FLAKY or EXPECTED). A crash is
> superseded only if the request's code also changed between the two runs. The
> failed run stays linked and the gate reports it (REQ-DEVOPS-019). The gate
> also fails a request whose code changed after its latest linked run.

No other line of `AGENTS.md` changes. The sentence is a summary; the full
conditions are the REQ-DEVOPS-019 paragraph above, and the gate's FAIL line
names the condition that was not met.

### 7. The code

* `scripts/completion_gate.py`: the change is Appendix A, word for word. It
  adds `superseding_run()` and four small readers of a run record, decides
  the FAIL runs after all linked records are read, and writes
  `superseded_test_runs`. Nothing else in the gate is touched.
* `scripts/tests/test_completion_gate_superseded_runs.py` (new, 39 cases):
  see "Ways to misuse the rule" below.
* `scripts/tests/test_completion_gate_test_run.py`: one sentence of its
  docstring. Its 11 cases are unchanged and pass.

### 8. Other documents, changed with the code

Not protected; updated in the same change so that they describe the gate
as it is:

* `CI_CD.md`, the list "The gate FAILs when";
* `docs/process/recovery.md`, "Failed Tests": how to get a failed run
  superseded;
* `docs/verification/tests.md`: the new test module.

`docs/process/autonomous-operating-model.md` section 7 stays as it is: its
summary of the gate remains true.

## Why the conditions are these

* **"Covers" is decided by suite group, in both directions.** The later run
  must contain every group of the failed run, so that it is a full run and
  not `--suite <the one that failed>`. And it must have run the group that
  failed, so that a pass of other suites clears nothing.
* **CACHED does not count for the group that failed.** CACHED means the
  group passed in some other run with the same binary and inputs. That run
  may be older than the failure: the two `scripts/unit` identity tests
  failed because of a folder, not because of an input. And it may be a run
  nobody linked. The later run has to run the group itself; `--no-cache`
  does that.
* **FLAKY and EXPECTED do not count for the group that failed.** FLAKY means
  the case failed again and passed only when run alone. EXPECTED means it
  still fails and is listed in the quarantine. In both, the failure showed
  again.
* **Cases are reported, not required.** A stricter rule would demand that
  each failed case is listed as passed in the later run. Case names are not
  stable enough for that. In the touch-calibration run the web suite named
  the failed check "refusal"; the later passing run prints other words for
  the same check and lists no case of that name. The stricter rule would
  keep that ticket blocked for a test that was fixed. The gate names such
  cases in its warning instead.
* **TIMEOUT follows the rule for FAIL.** The test orchestrator already
  treats the two alike: a case that timed out may be reported FLAKY when it
  passes alone.
* **CRASH needs changed code.** `AGENTS.md` and REQ-DEVOPS-046 say a crash
  is never FLAKY or quarantined, and the orchestrator's own words for a
  crash that passes when run alone are "passing alone only shows it is
  intermittent". A later pass on the same code is the same thing one level
  up. After a change of the request's code, the later pass is the normal
  "fixed, tested again" case, and the warning asks the reader to check that
  the change is the fix.
* **Stricter and looser choices for a crash**, each one line of the code:
  never supersede a run with a crash (then a crash that was really fixed
  needs a waiver); or treat a crash like any failure (then a crash that
  merely did not show again closes the ticket).
* **The current code.** The gate already requires the latest linked run to
  match the request's current code. The rule requires it of the superseding
  run itself, so that an old pass followed by a small later run cannot
  clear a failure.
* **The fingerprint must cover the failed run's code files.** "The
  request's code" is what its claim has registered. All four tickets were
  released; a claim that takes one up again starts with nothing registered.
  Its fingerprint is then that of no file, which equals "the current code"
  whatever the code is, and condition 7 would mean nothing for exactly
  these tickets. So the later run's fingerprint must cover at least the
  files the failed run's did. The agent that resumes a ticket registers
  them again (`scripts/claim.py --own`; the failed run's record lists them).

## Ways to misuse the rule

Each line is a test in
`scripts/tests/test_completion_gate_superseded_runs.py`. "Records" cases run
the real gate on written run records; "real" cases drive
`scripts/run_tests.py`, `scripts/evidence.py` and the gate on a throw-away
project.

| Attempt | Outcome | Test |
|---|---|---|
| Re-run only the suite that passes (`--suite`) | still FAIL | `test_a_later_pass_without_the_suite_that_failed_does_not_clear_it`; real: `test_a_rerun_narrowed_with_suite_does_not_clear_the_failure` |
| Re-run only the suite that failed | still FAIL | `test_a_later_pass_of_only_the_suite_that_failed_does_not_clear_it` |
| Re-run at a lower tier, or a tier run for a failed lane run | still FAIL | `test_a_later_run_of_a_lower_tier_does_not_clear_it`, `test_a_failed_lane_run_is_not_cleared_by_a_tier_run` |
| Re-run with `--paths`, or for another request | still FAIL | `test_a_later_paths_run_does_not_clear_it`, `test_a_later_run_of_another_request_does_not_clear_it`; real: `test_a_paths_rerun_does_not_clear_the_failure` |
| Pass the group elsewhere, then link a run that only has it CACHED | still FAIL, "re-run with --no-cache" | `test_a_cached_pass_of_the_group_that_failed_does_not_clear_it`; real: `test_a_pass_taken_from_the_cache_needs_a_real_rerun` |
| A later run in which the case fails again and passes alone (FLAKY) | still FAIL | `test_a_flaky_pass_of_the_group_that_failed_does_not_clear_it` |
| Put the failing case into the quarantine (EXPECTED) | still FAIL | `test_a_quarantined_failure_does_not_clear_it` |
| A later run that is EMPTY, INTERRUPTED, BLOCKED (STALE, ENVIRONMENTAL, MISSING) or FAIL | still FAIL | `test_runs_that_prove_nothing_do_not_clear_it` |
| A later run with `--allow-stale` | still FAIL | `test_an_allow_stale_run_does_not_clear_it` |
| Change the code after the passing run | still FAIL, twice | `test_a_pass_on_other_code_than_the_current_code_does_not_clear_it` |
| Resume a released ticket and run with nothing registered | still FAIL, "register the request's code again" | `test_a_fingerprint_that_covers_less_code_than_the_failed_run_does_not_clear_it`; real: `test_a_resumed_request_must_register_its_code_again` |
| Rely on a pass from before the failure | still FAIL | `test_a_pass_before_the_failure_does_not_clear_it` |
| Rely on a later pass that is not linked | still FAIL | `test_a_later_pass_that_is_not_linked_does_not_count` |
| No claim on the request | still FAIL | `test_without_a_claim_nothing_is_superseded` |
| Fail again after the superseding pass | FAIL again | `test_a_failure_after_the_superseding_pass_fails_the_gate_again` |
| A crash, then a pass on the same code | still FAIL | `test_a_crash_is_not_cleared_by_a_pass_on_the_same_code`, `test_a_crash_in_a_run_without_a_fingerprint_is_not_cleared`, `test_a_crashed_shard_beside_a_failed_one_counts_as_a_crash` |
| A linked EMPTY or INTERRUPTED run, then a full pass | still FAIL (unchanged) | `test_empty_and_interrupted_linked_runs_are_not_superseded` |
| **Re-run the same code until it passes** | **accepted, with a warning** | `test_a_rerun_on_unchanged_code_is_accepted_and_flagged` |
| **Rename, remove or exclude the case that failed** | **accepted, the case is named** | `test_a_failed_case_the_later_run_does_not_list_is_accepted_and_named` |

The rule itself: `test_a_later_full_pass_on_the_current_code_supersedes_the_failed_run`,
`test_one_later_pass_supersedes_several_failed_runs`,
`test_a_higher_tier_supersedes`, `test_a_timeout_is_superseded_like_a_failure`,
`test_a_crash_is_cleared_when_the_code_changed_and_the_warning_names_it`,
`test_a_cached_group_that_had_passed_is_accepted`,
`test_a_fingerprint_that_covers_more_code_supersedes`,
`test_a_path_still_registered_but_no_longer_counted_as_code_is_not_missing`,
`test_a_failed_case_that_passed_later_is_not_named`,
`test_a_failed_run_with_no_later_run_still_fails`,
`test_a_failed_run_whose_record_names_no_group_is_not_superseded`; real, through
to completion: `test_fix_rerun_and_complete_with_the_failed_run_still_linked`.

## Consequences

* A ticket whose failed run was recorded can complete through the gate once
  a full run for it passes on its current code. No waiver is involved. The
  record keeps both runs, and the gate record says which run superseded
  which.
* Recording a failed run no longer costs more than leaving it out.

### Residual risk

The two bold lines of the table are accepted by the rule. Stated plainly:

1. **Re-running until it passes.** If a test fails now and then, an agent
   can run the full tier again on the same code until it passes, link that
   run, and the gate accepts it. The gate cannot tell "the cause was outside
   this request and is gone" from "it passed this time". The first is the
   case of the four tickets, so the rule has to accept it. What the gate
   does: it requires the whole run to pass, not the one case alone; it
   requires the group to be run, not taken from the cache; and it writes
   "the request's code is the same in both runs: the cause was outside it or
   is intermittent" into the gate record. Nothing forces an agent to
   explain the cause.
2. **Changing the test instead of the code.** If the failing case is
   removed, renamed, excluded from its group, or its check is weakened, the
   group passes and the gate accepts the run. When the old record names the
   case, the warning names it as not listed. A weakened check is invisible
   to the gate. It is visible in the commit that changed the test file or
   `scripts/test_manifest.json`.
3. **A crash and a token edit.** Any change to the request's registered
   code makes the fingerprints differ, so an unrelated edit followed by a
   lucky run clears a crash. The warning names the crash and asks for the
   check.
4. **What the gate has never seen.** A run that is not linked is not
   checked, and run records are plain files. This rule changes neither. It
   removes the reason to leave a failed run out.
5. **The fingerprint covers the request's registered code only**, as it
   does today. Code of other requests may differ between the two runs.

### Where the rule stays strict and a person is still needed

* A group of the failed run that no longer exists (suite removed or
  renamed): the later run cannot contain it.
* A crash that was fixed outside the request's code, so that the
  fingerprints are equal.
* A failed run from an old record that names no groups.

In these cases the gate keeps failing and the owner decides, as today.

One more cost falls on a resumed ticket. It has to register its code files
again before the new run. Another request may hold one of them at that
moment (today `scripts/test_manifest.json` and the `ui/cyd/` files are
held). The resuming agent then asks the holder or waits; this is the normal
path-request route. Dropping this condition would remove the wait, and
"on the current code" would then mean nothing for a resumed ticket.

### Other effects

* Gate records written before the change have no `superseded_test_runs`
  field. Nothing reads the field except people and the tests.
* The framework copy in the git-ignored `auto_ci_cd/` folder is not
  changed.

## Process

* Process-change work record WORK-000127, `Type: process-change`, with this
  ADR as its decision.
* Nothing protected was changed while this ADR was PROPOSED:
  `AGENTS.md`, `docs/requirements/development_operations.md` and
  `scripts/completion_gate.py` stayed as they were. The request waited in
  needs-review for the owner to approve, change or reject the wording of
  the section above, then headed "Decision (proposed)"
  (`docs/process/process-protection.md`).
* **Approved 2026-12-06.** The owner's words: "approve ADR-000226 as
  written". Earlier the same day the owner had said "go ahead and change the
  gate rule" and had answered the question on the wording with "Approve as
  written". The approval covers the ADR as proposed in commit 7dbee69 with
  the three choices it had left to the owner: the superseding run's
  fingerprint must cover every code file the failed run's covered; a crash
  is superseded only if the request's code also changed; EMPTY and
  INTERRUPTED linked runs stay as they were (the question at the end of
  that bullet in section 4 is answered: they do not follow the rule). It is
  recorded in the request (REQ-CHAT-20261206-008, follow-up
  2026-12-07T03:56:19Z). It is an approval of the rule, not a waiver for
  any ticket.
* The change was prepared before the approval as two patches in the scratch
  area (local, not committed): `tmp/gate-rule/gate-rule.patch` (the gate and its tests,
  sha256 `b4348e61d54938a4959152af4c0b32ff66a6318e8d86a1540852c1c74e91bd2b`) and `tmp/gate-rule/gate-rule-docs.patch` (sections
  5, 6 and 8 without the manifest row, sha256 `e9df4bb73dcdc1e7a3c9eb335428ae895880ff1f9b68a8446472771d09c4adba`). Appendix A is
  the gate's part of the first patch. If the scratch area is lost, the
  tests are rewritten from the table above.
* Before the approval both were applied to a scratch worktree of commit
  88ac385 and run there:
  * `python3 -m unittest scripts.tests.test_completion_gate_superseded_runs
    scripts.tests.test_completion_gate_test_run
    scripts.tests.test_completion_gate_checklists`: 66 tests, OK (39 new, 11
    and 16 existing).
  * The new module against the gate as it was then: all 39 cases fail.
  * `scripts/run_tests.py --tier t2 --no-cache --paths <the eight changed
    files>`: run 20261206T195331-3444340, PASS, 5 of 5 jobs executed
    (devsys/structure, audits/drift, audits/doc_integrity, audits/invariants
    and scripts/unit, the whole development-system suite, 384.6 s). This is
    a `--paths` run in a scratch tree. It is not linked and is not gate
    evidence; the t2 run for the request is in WORK-000127.
  * An earlier scratch run, 20261206T194347-3343393, is INTERRUPTED: it was
    stopped to add the code-file condition of rule 7. It is not a result.
  * A mutation check (`tmp/gate-rule/mutate.py`): 20 single changes to the
    patched gate, each removing or weakening one condition or one report.
    Each made at least one case of the new module fail; none survived.
  * `git apply --check` of both patches against the main tree at b009a66:
    both apply.
* Applied after the approval, on 2026-12-06 (the tree had moved from
  b009a66 to a03d272 by then), in this order:
  1. the protected files and the other paths registered
     (`scripts/claim.py --own`);
  2. the edits of sections 5 to 8 made: the two patches, whose sha256 are
     the ones above and which applied without change; the manifest row;
     `DATE-APPLIED` written as 2026-12-06. The gate's part of the first
     patch was compared with Appendix A before it was applied: identical.
     The sentences in REQ-DEVOPS-009, REQ-DEVOPS-019 and `AGENTS.md` were
     compared with sections 5 and 6 after it: identical;
  3. the t2 tier run for the request and linked;
  4. this ADR set to ACCEPTED with the approval recorded;
  5. WORK-000127 completed through the gate (the run and the gate record
     are in WORK-000127 and its evidence).
* **Applied stricter than Appendix A in one place.** The patches were read
  against sections 1 to 4 before they were applied, with the question
  whether the code lets anything through that the rule does not. One case
  was found. A failed run whose record names no tier met condition 5
  ("its tier includes the failed run's tier") with a later run of any tier:
  the gate read "no tier" as "no tier to include". No record written by
  `scripts/run_tests.py` is like that (all 321 run records in the
  repository on that day name their tier), so no ticket is affected. The
  gate as applied returns "not superseded: its record does not name its
  tier" for such a run, as it does for a record that does not name the
  group that failed. This is four lines in `superseding_run()` that
  Appendix A does not have, and one more case in the test module
  (`test_a_failed_run_whose_record_names_no_tier_is_not_superseded`, 40
  cases in all). The change can only keep a failed run failing; it lets
  nothing more through. Sections 1 to 6 are applied word for word.
* Two lines of `CI_CD.md` beyond section 8, so that the document describes
  the gate record as it is: the record's field list names
  `superseded_test_runs`, and the tool table says gate version 4.
* Checked again at application, on the gate as applied:
  `scripts/tests/test_completion_gate_superseded_runs.py` (40 cases),
  `test_completion_gate_test_run.py` (11) and
  `test_completion_gate_checklists.py` (16) pass; the new module fails on
  the gate as it was (every case); the mutation check, with one mutant
  added for the tier condition, leaves no survivor (21 of 21). 18 more
  cases on written records were tried by hand. 13 were refused (a run
  without a time, a later run without a tier or a fingerprint, a group
  without a status, shards PASS and CACHED, a truthy `allow_stale`, a crash
  named only in the group row or only in a case line, a STALE group left
  out, an odd classification). 4 are cases the rule accepts: a FLAKY case
  in a group that had not failed; a failed run made without `--request`,
  whose fingerprint covered no file; a full pass followed by a narrower
  run; the links listed in another order. One was the tier case above.
* The four tickets are not touched by this request. Each needs its own
  resumed claim, its code registered again and a new full run (WORK-000127
  lists what each needs).
* Rejected: a tool that unlinks a run. It removes the failure from the
  record, which is what the rule is meant to avoid.
* Rejected: counting only the latest linked run. A small later run (one
  suite, a lower tier, `--paths`) would then clear any failure.
* Rejected: a time limit after which a failed run stops counting. Age says
  nothing about whether the failure was fixed.

## Appendix A: the change to `scripts/completion_gate.py`

As approved. The gate as applied has these lines more, after the check that
the failed run's record names the group that failed (see "Applied stricter
than Appendix A in one place" above):

```python
    if not failed.get("tier"):
        # Stricter than ADR-000226's Appendix A, added when the rule was applied:
        # without the failed run's tier, "the later run's tier includes it"
        # cannot be shown, and a run of any tier would count.
        return None, "its record does not name its tier"
```

```diff
diff --git a/scripts/completion_gate.py b/scripts/completion_gate.py
index b5b42a2..9aa3379 100755
--- a/scripts/completion_gate.py
+++ b/scripts/completion_gate.py
@@ -16,8 +16,9 @@ FAIL (each rule configurable under "completion" in devsys.json):
     row has a status outside passing_evidence_statuses; Status / Work missing
   * the request changed code and no linked test run (**Test-Run:**) of at
     least min_tier passed on the current code: a missing run record, a run
-    that FAILED, was EMPTY (executed nothing) or INTERRUPTED, or code changed
-    after the latest request-scoped run                   (require_test_run)
+    that FAILED and is not superseded (below), was EMPTY (executed nothing)
+    or INTERRUPTED, or code changed after the latest request-scoped run
+                                                           (require_test_run)
   * an open checklist item / not-done phase that is not waived
   * a protected artifact registered without process-change + ADR
   * drift_detect / doc_integrity report FAIL findings
@@ -26,7 +27,23 @@ FAIL (each rule configurable under "completion" in devsys.json):
   * require_audit_profile set and no audit run of that profile on HEAD without FAIL
 
 WARN: keyword guidance (regression impact, documentation, traceability,
-blockers), no request-owned change, unowned changes in the tree.
+blockers), no request-owned change, unowned changes in the tree, a failed
+linked run that a later run supersedes.
+
+Superseded failed runs (REQ-DEVOPS-019, ADR-000226). A linked run classified
+FAIL does not fail the gate when a LATER run linked to the same work record
+  * was run with --request for this request,
+  * is classified PASS and did not use --allow-stale,
+  * is of the same or a higher tier,
+  * contains every suite group the failed run contained, and itself ran and
+    passed (PASS, not CACHED, FLAKY or EXPECTED) each group that failed, and
+  * ran on the request's current code: its fingerprint is the current one
+    and covers every code path the failed run's fingerprint covered.
+If a case CRASHED in the failed run, the request's code must also differ
+between the two runs: a crash that does not show again on the same code is
+intermittent, not fixed. The failed run stays linked; the gate reports the
+supersession as a warning and writes it into the gate record. EMPTY and
+INTERRUPTED linked runs are not superseded.
 
 --record writes the verdict to evidence/gates/<WORK-ID>.json (appending to its
 history) and registers that file in the request's claim when the caller owns
@@ -52,7 +69,8 @@ import process_protection  # noqa: E402
 
 # AGENT_PROCESS_ROOT overrides the repository root (tests use synthetic trees).
 ROOT = cfgmod.repo_root()
-GATE_VERSION = 3   # 3: records the request code paths (devsys.py verify-commit)
+GATE_VERSION = 4   # 3: records the request code paths (devsys.py verify-commit)
+                   # 4: records superseded failed runs (ADR-000226)
 
 # Open items (REQ-DEVOPS-044, ADR-000155): an unchecked or partial checklist
 # item, or a phase / item explicitly marked not done, blocks completion unless
@@ -172,9 +190,119 @@ def _evidence_checks(work_id, ws, policy, passes, warns, fails):
     return sorted(set(ids))
 
 
-def _test_run_checks(ws, ev_files_text, claim, policy, passes, warns, fails) -> list:
+# -- superseded failed runs (REQ-DEVOPS-019, ADR-000226)
+_FAILED_STATUSES = ("FAIL", "TIMEOUT", "CRASH")     # run_tests.FAILING
+
+
+def _run_groups(record) -> dict:
+    """{"suite/group": row} of a run record; {} when it carries no group rows."""
+    return {f"{g.get('suite')}/{g.get('group')}": g for g in record.get("groups") or [] if isinstance(g, dict)}
+
+
+def _group_statuses(row) -> set:
+    """Every status a group's shards ended with."""
+    return set(row.get("statuses") or ([row["status"]] if row.get("status") else []))
+
+
+def _group_jobs(record, key) -> list:
+    """The jobs of one group ("suite/group", or "suite/group[n/m]" per shard)."""
+    return [j for j in record.get("jobs_detail") or []
+            if j.get("label") == key or str(j.get("label", "")).startswith(key + "[")]
+
+
+def _crashed(record) -> list:
+    """What CRASHED in a run: the cases its jobs name, else the jobs, else the groups."""
+    jobs = record.get("jobs_detail") or []
+    cases = [c.split(" ", 2)[-1] for j in jobs for c in j.get("cases") or [] if str(c).startswith("CRASH ")]
+    if cases:
+        return cases
+    labels = [str(j.get("label")) for j in jobs if j.get("status") == "CRASH"]
+    return labels or [key for key, row in _run_groups(record).items() if "CRASH" in _group_statuses(row)]
+
+
+def superseding_run(failed, linked, request, current, tiers_of):
+    """The later linked run that supersedes ``failed`` (a run record classified
+    FAIL), as ``(record, facts)``; ``(None, reason)`` when there is none.
+
+    ``linked``: every run record linked to the work record. ``request``: the
+    file name of the request the work record links. ``current``: the request's
+    current fingerprint, None without a claim. ``tiers_of``: the tiers a tier
+    includes. ``facts``: the groups that failed and were run again, whether
+    the request's code is the same in both runs, what crashed, and the failed
+    cases the later run does not list as passed."""
+    if current is None:
+        return None, "the request has no claim, so its current code cannot be compared"
+    groups = _run_groups(failed)
+    failed_groups = [key for key, row in groups.items() if _group_statuses(row) & set(_FAILED_STATUSES)]
+    if not failed_groups:
+        return None, "its record does not name the group that failed"
+    crashed = _crashed(failed)
+    later = sorted((r for r in linked if r is not failed and failed.get("started_at")
+                    and str(r.get("started_at") or "") > str(failed["started_at"])),
+                   key=lambda r: str(r.get("started_at")), reverse=True)
+    if not later:
+        return None, "no later linked run"
+    reasons = []
+    for run in later:
+        rid = run.get("run_id")
+        classification = str(run.get("classification", ""))
+        theirs = _run_groups(run)
+        missing = [key for key in groups if key not in theirs]
+        # A group that failed must have been run again by this run and have
+        # passed there: CACHED rests on an earlier pass, FLAKY and EXPECTED
+        # mean the failure showed again.
+        not_passed = [f"{key} ({'/'.join(sorted(_group_statuses(theirs[key]))) or 'no status'})"
+                      for key in failed_groups if key in theirs and _group_statuses(theirs[key]) != {"PASS"}]
+        # "The request's code" must be at least the code the failed run was
+        # fingerprinted on: a claim that was released and taken up again
+        # starts with no registered path, and its fingerprint proves nothing.
+        # (A path this run lists as registered but no longer as code was
+        # reclassified by tests.no_test_patterns; it is not missing.)
+        uncovered = sorted(set(failed.get("request_code_paths") or [])
+                           - set(run.get("request_code_paths") or []) - set(run.get("changed") or []))
+        if (classification.split() or [""])[0] != "PASS":
+            reasons.append(f"run {rid} is {classification or 'unclassified'}")
+        elif run.get("allow_stale"):
+            reasons.append(f"run {rid} ran with --allow-stale")
+        elif run.get("request") != request or not run.get("request_fingerprint"):
+            reasons.append(f"run {rid} was not scoped to this request (--request)")
+        elif not tiers_of(failed.get("tier")) <= tiers_of(run.get("tier")):
+            reasons.append(f"run {rid} is tier {run.get('tier')}, which does not include tier {failed.get('tier')}")
+        elif missing:
+            reasons.append(f"run {rid} did not contain {', '.join(missing)}")
+        elif not_passed:
+            reasons.append(f"run {rid} did not itself run and pass {', '.join(not_passed)}"
+                           + (" — re-run with --no-cache" if "CACHED" in " ".join(not_passed) else ""))
+        elif run["request_fingerprint"] != current:
+            reasons.append(f"run {rid} ran on other code than the request's current code")
+        elif uncovered:
+            reasons.append(f"the fingerprint of run {rid} does not cover {', '.join(uncovered[:4])}"
+                           f"{' ...' if len(uncovered) > 4 else ''}, which the failed run's did: register "
+                           "the request's code again (scripts/claim.py --own) and re-run")
+        elif crashed and (not failed.get("request_fingerprint")
+                          or failed["request_fingerprint"] == run["request_fingerprint"]):
+            reasons.append(f"a case crashed in it ({', '.join(crashed[:3])}) and the request's code is not shown "
+                           f"to differ in run {rid}: a crash that does not show again on the same code is "
+                           "intermittent, not fixed")
+        else:
+            # Named for the reviewer, not a condition: case names are not
+            # stable in every suite (a line-reporting suite names a check by
+            # its first word, and a failing check may print other words).
+            unlisted = []
+            for key in failed_groups:
+                passed = {str(c).split(" ", 2)[-1] for j in _group_jobs(run, key) for c in j.get("cases") or []
+                          if str(c).startswith("PASS ")}
+                unlisted += [c for c in groups[key].get("failed") or [] if c not in passed]
+            return run, {"groups": failed_groups, "crashed": crashed, "unlisted_cases": unlisted,
+                         "same_code": bool(failed.get("request_fingerprint"))
+                         and failed["request_fingerprint"] == run["request_fingerprint"]}
+    return None, "; ".join(reasons[:2])      # why the latest later run(s) do not supersede it
+
+
+def _test_run_checks(ws, ev_files_text, claim, policy, passes, warns, fails) -> tuple:
     """Linked **Test-Run:** records: returns the ids of runs that cover the
-    request (PASS, tier >= min_tier, something executed)."""
+    request (PASS, tier >= min_tier, something executed) and the failed runs
+    a later run supersedes ([{"run", "by", "groups"}])."""
     import agent_process
     import run_tests
     code_paths = agent_process.request_code_paths(ROOT, claim) if claim else None
@@ -188,7 +316,7 @@ def _test_run_checks(ws, ev_files_text, claim, policy, passes, warns, fails) ->
             "No recorded test run linked (**Test-Run:** <run id> from scripts/run_tests.py)"
             + (" but the request changed code: " + ", ".join(code_paths[:5]) if needs_run else
                " — evidence is prose only (REQ-DEVOPS-046)"))
-        return []
+        return [], []
     try:
         manifest = run_tests.load_manifest()
     except (OSError, ValueError):
@@ -196,8 +324,16 @@ def _test_run_checks(ws, ev_files_text, claim, policy, passes, warns, fails) ->
         manifest = {"tiers": {"t0": {"includes": []}, "t1": {"includes": ["t0"]},
                               "t2": {"includes": ["t0", "t1"]}, "t3": {"includes": ["t0", "t1", "t2"]}}}
     min_tier = policy["min_tier"]
+
+    def tiers_of(tier) -> set:
+        try:
+            return run_tests.tier_set(manifest, tier) if tier else set()
+        except SystemExit:
+            return {tier}
     records_ = []
     covering = []
+    failed_runs = []     # (record, summary) of linked runs classified FAIL: decided after the loop
+    superseded = []
     for rid in run_ids:
         path = run_tests.find_run_record(rid, ROOT)
         if path is None:
@@ -216,13 +352,12 @@ def _test_run_checks(ws, ev_files_text, claim, policy, passes, warns, fails) ->
         summary = f"test run {rid}: {classification} (tier {tier}, {record.get('scope')} scope)"
         jobs = record.get("jobs_detail")
         executed = jobs is None or any(j.get("status") in ("PASS", "CACHED", "FLAKY", "EXPECTED") for j in jobs)
-        try:
-            tiers = run_tests.tier_set(manifest, tier) if tier else set()
-        except SystemExit:
-            tiers = {tier}
+        tiers = tiers_of(tier)
         head = classification.split()[0] if classification else ""
-        if head in ("FAIL", "EMPTY", "INTERRUPTED"):
-            fails.append(summary + " — a linked run " + {"FAIL": "failed", "EMPTY": "executed nothing",
+        if head == "FAIL":
+            failed_runs.append((record, summary))
+        elif head in ("EMPTY", "INTERRUPTED"):
+            fails.append(summary + " — a linked run " + {"EMPTY": "executed nothing",
                                                         "INTERRUPTED": "was interrupted"}[head])
         elif head == "BLOCKED":
             warns.append(summary + " — some suites could not run; it does not cover the request")
@@ -235,6 +370,27 @@ def _test_run_checks(ws, ev_files_text, claim, policy, passes, warns, fails) ->
             covering.append(rid)
         if record.get("allow_stale"):
             warns.append(f"test run {rid} ran with --allow-stale (binaries possibly older than their sources)")
+    # A linked run that failed fails the gate unless a later linked run
+    # supersedes it (REQ-DEVOPS-019, ADR-000226). It stays linked either way.
+    current = agent_process.request_fingerprint(ROOT, claim)[0] if claim is not None else None
+    for record, summary in failed_runs:
+        by, facts = superseding_run(record, records_, (claim or {}).get("target"), current, tiers_of)
+        if by is None:
+            fails.append(summary + f" — a linked run failed (not superseded: {facts})")
+            continue
+        note = (f" — superseded by later run {by['run_id']} ({by.get('classification')}, tier {by.get('tier')}, "
+                f"on the request's current code), which ran and passed {', '.join(facts['groups'])}; "
+                "the failed run stays linked (ADR-000226)")
+        if facts["same_code"]:
+            note += "; the request's code is the same in both runs: the cause was outside it or is intermittent"
+        if facts["crashed"]:
+            note += (f"; a case crashed in the failed run ({', '.join(facts['crashed'][:3])}) and the request's "
+                     "code has changed since: check that the change fixed it")
+        if facts["unlisted_cases"]:
+            note += ("; failed case(s) the later run does not list as passed: "
+                     + ", ".join(facts["unlisted_cases"][:5]))
+        warns.append(summary + note)
+        superseded.append({"run": record.get("run_id"), "by": by["run_id"], "groups": facts["groups"]})
     if needs_run and not covering:
         fails.append(f"no linked test run that passed and includes tier {min_tier} "
                      f"(python3 scripts/run_tests.py --tier {min_tier} --request <file>)")
@@ -244,18 +400,17 @@ def _test_run_checks(ws, ev_files_text, claim, policy, passes, warns, fails) ->
             (fails if needs_run else warns).append(
                 "no linked test run was scoped to the request (--request): cannot prove it ran on the "
                 "request's current code")
-        return covering
+        return covering, superseded
     latest = fingerprinted[-1]
     if claim is None:
         warns.append(f"test run {latest['run_id']}: the request's claim is gone — fingerprint not re-checked")
-        return covering
-    current, _ = agent_process.request_fingerprint(ROOT, claim)
+        return covering, superseded
     if current != latest["request_fingerprint"]:
         fails.append(f"the request's code changed after test run {latest['run_id']}: re-run "
                      f"scripts/run_tests.py --request <file> and link the new run (REQ-DEVOPS-046)")
     else:
         passes.append(f"test run {latest['run_id']} exercised the request's current code (fingerprint match)")
-    return covering
+    return covering, superseded
 
 
 def _repository_checks(policy, passes, warns, fails):
@@ -299,7 +454,8 @@ def check(work_id: str, agent_id=None):
     import agent_process
     policy = cfgmod.load(ROOT)["completion"]
     fails, warns, passes = [], [], []
-    info = {"work": work_id, "claim": None, "request": None, "test_runs": [], "evidence": []}
+    info = {"work": work_id, "claim": None, "request": None, "test_runs": [], "superseded_test_runs": [],
+            "evidence": []}
 
     wfs = _find_work_files(work_id)
     if not wfs:
@@ -393,7 +549,8 @@ def check(work_id: str, agent_id=None):
     # -- evidence and test runs
     info["evidence"] = _evidence_checks(work_id, ws, policy, passes, warns, fails)
     _, ev_files = _evidence_for_work(work_id, ws)
-    info["test_runs"] = _test_run_checks(ws, [_read(f) for f in ev_files], claim, policy, passes, warns, fails)
+    info["test_runs"], info["superseded_test_runs"] = _test_run_checks(
+        ws, [_read(f) for f in ev_files], claim, policy, passes, warns, fails)
 
     # -- open items
     items = open_items(ws)
@@ -451,6 +608,7 @@ def write_record(work_id, verdict, fails, warns, passes, info, agent_id) -> Path
              "work": work_id, "request": info.get("request"), "request_id": (claim or {}).get("request_id"),
              "request_fingerprint": fingerprint, "request_code_paths": code_paths,
              "test_runs": info.get("test_runs", []),
+             "superseded_test_runs": info.get("superseded_test_runs", []),
              "evidence": info.get("evidence", []), "head": head or None, "agent_id": agent_id,
              "fails": fails, "warns": warns, "passes": len(passes)}
     if claim is not None and agent_process.rel(ROOT, path) not in (claim.get("files") or {}):
@@ -484,7 +642,9 @@ def main():
             return e.code
     if args.json:
         print(json.dumps({"work": args.work, "verdict": verdict, "fails": fails, "warns": warns, "passes": passes,
-                          "test_runs": info.get("test_runs"), "record": str(recorded) if recorded else None}, indent=2))
+                          "test_runs": info.get("test_runs"),
+                          "superseded_test_runs": info.get("superseded_test_runs"),
+                          "record": str(recorded) if recorded else None}, indent=2))
     else:
         print(f"Completion gate for {args.work}")
         print(f"  PASS checks: {len(passes)}")
```
