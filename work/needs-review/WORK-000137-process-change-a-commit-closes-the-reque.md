# WORK-000137: Process change: a commit closes the request's delta in a file several requests hold, and the release counts only the request's own uncommitted work (proposed, for the owner's review)

**Test-Run:** 20261207T231110-376890
**Status:** needs-review
**Type:** process-change
**Request:** requests/processing/2026-12-07-scripts-commit-request-py-and--req-chat-20261207-001.md
**Requirements:** REQ-DEVOPS-042, REQ-DEVOPS-016, REQ-DEVOPS-023
**Decision:** ADR-000230
**Evidence:** VER-000149
**Investigation-Outcome:** ROOT_CAUSE_CONFIRMED (the remedy is a process change and waits for the owner: ADR-000230 PROPOSED)

## Scope

REQ-CHAT-20261207-001 reported that `scripts/commit_request.py` and the release check treat a
document as wholly one request's: after a request committed only its own lines of a document that
another request was also editing, a second commit staged the other request's lines as its own, and
`claim.py --release-request` refused although HEAD held the request's version. Nobody had
reproduced it.

Outcome of this step:

- **Reproduced**, in a throw-away git repository, with the tools as committed at f4f35d8
  (VER-000149). It is a defect of the tools, not a misuse of them: the reporter had registered its
  documents `--concurrent` and recorded its version with `--snapshot --from-file`, as the
  documents tell agents to.
- **Cause found**, two places in `scripts/agent_process.py` (ADR-000230, "The cause").
- **The remedy is a process change** and is not applied. It rewrites two sentences of protected
  requirement text, relaxes a release guard, and changes how every session's commits and releases
  in the shared tree are attributed. `docs/process/process-protection.md` requires the owner's
  review for that. Two steps, as with ADR-000222 / WORK-000117 and ADR-000226 / WORK-000127: the
  rule, the exact wording and the exact code are proposed in ADR-000230; only after the owner's
  answer are the tools and the protected files changed.

## Implementation

Step 1 (this record). Nothing protected is changed. No file under `scripts/` is changed,
`docs/requirements/development_operations.md` and `docs/process/autonomous-operating-model.md`
are as they were, and none of them is registered in the claim.

- `docs/decisions/ADR-000230-a-commit-closes-the-requests-delta-in-a-shared-file.md` (PROPOSED):
  - the report, the reproduction step by step and the cause;
  - the same defect in the `--shared` manifests, and the one commit in this repository's history
    where it acted (b01bd4f);
  - the rule in plain words (sections 1 to 4);
  - the exact text for REQ-DEVOPS-016, REQ-DEVOPS-042, `docs/requirements/requirements.txt` and
    the operating manual (sections 5 and 6);
  - the exact change to the three tools (Appendix A);
  - the choices made and their cost, the residual risk, and the options for the owner.
- `docs/decisions/decisions.txt`: the PROPOSED row.
- The request file: the intent and the traceability lines.
- `evidence/VER-000149-*.md` and `evidence/VER-000149/`: what was run and its logs.
- The prepared change, kept in `evidence/VER-000149/prepared/`. Both files apply to f4f35d8:
  - `tools.patch`, sha256 `5915990c1fb2f124f456896061ec42e2db36cbd94ce86da2568d0cad9b6f40f7`:
    `scripts/agent_process.py`, `scripts/claim.py`, `scripts/commit_request.py`, and 13 new cases
    in `scripts/tests/test_process_concurrency.py`;
  - `docs.patch`, sha256 `54f79d065511cb10dd74bc914cf03772e21a1ff0a10addd6ca7c94977b2ba341`:
    `docs/requirements/development_operations.md`, `docs/requirements/requirements.txt`,
    `docs/process/autonomous-operating-model.md`, `docs/process/recovery.md`, `CI_CD.md`,
    `docs/verification/tests.md`.

The cause, in short:

- After a commit, `commit_request()` sets the path's baseline to the committed content and drops
  the request's recorded version. The next commit of the same request measures "what this request
  changed" as the working copy against that baseline. In a file that also holds another request's
  uncommitted lines, that is exactly the other request's lines.
- `uncommitted_owned_paths()` counts a `concurrent` path as the request's uncommitted work when it
  differs from HEAD in any way. While the other holder is in the middle of its work, it always
  does.

Decisions taken in the ADR that the request left open ("The choices"):

- After a commit the baseline of a `shared` or `concurrent` path is the working copy as the commit
  left it, not the committed content.
- A request that committed a recorded version keeps a recorded version (that same content).
  Moving the baseline alone would not cover what the other holder writes after the commit. The
  cost: a request that changes the same file again must record its version again; the commit names
  the file when it leaves it out.
- A request that never recorded a version goes on as before.
- `exclusive` paths are left as they are.
- A sole holder whose `concurrent` file changed after its recorded version is still refused the
  release, so a forgotten change of its own is not left behind unowned.
- The release, the recovery sweep, the gate's count and the worker's report keep using one
  function.

Step 2, after the owner's answer is recorded in the request file (ADR-000230, "Process"): claim
the request again, move this record back to `active`, check both hashes and `git apply --check`,
register the ten files, apply exactly what was approved, run t2 for the request, make a new
evidence record with that run, set ADR-000230 to ACCEPTED, complete through the gate, and tell
`all` that commits and releases of shared files changed.

## Tests

Nothing below is a run of the applied change, because the change is not applied. Except for the
linked run and the history scan, everything ran in scratch clones of f4f35d8 under `tmp/`, which
were removed afterwards. The logs are in `evidence/VER-000149/`.

- Reproduction (`repro.py`, the tools through their command lines, two requests holding one
  document `--concurrent`):
  - tools as committed: DEFECT REPRODUCED in both orders of registration (the dry run of a second
    commit stages the other request's line, exit 0; the release is refused, exit 4, although HEAD
    equals the request's recorded version). Made for real, the second commit carries the other
    request's line under this request's id.
  - with `tools.patch`: NOT REPRODUCED in both orders (the second commit answers "nothing to
    commit", exit 6; the release passes, exit 0, and names the file it leaves in place; the other
    request's line stays uncommitted in the working copy).
- Adjacent cases (`probe_adjacent.py`): a `--shared` manifest behaves the same way before, and is
  fixed with the patch for the rows present at the first commit. A second commit of an `exclusive`
  path that reverts a commit made past the working copy is the same before and after: not part of
  this change (ADR-000230, "Not changed, found while testing").
- History (`history_scan.py`, read-only, the repository itself): 150 commits touch a manifest;
  one of them, b01bd4f, carries four rows of another request.
- 13 new cases in `GitCommitBoundaries` (`scripts/tests/test_process_concurrency.py`), named in
  ADR-000230 section 5. Against the tools as committed: 7 fail (6 failures, 1 error) and 6 pass.
  The six that pass there pin what must not change. With `tools.patch`: the class passes, 34
  cases.
- The whole development-system suite, `python3 -m unittest discover -s scripts/tests`:
  418 cases pass (5 skipped) as committed; 431 pass (5 skipped) with both patches applied.
- Mutation check (`mutate.py`): 16 single changes to the patched tools, each removing or
  weakening one condition of the change; 16 caught by the class, none survived.
- `scripts/run_tests.py --tier t2 --no-cache --paths <the ten files>` in a fresh clone with both
  patch files applied: run 20261207T225826-208248, PASS (the four static and process checks and
  the whole `scripts/unit` group). A scratch run; its record is kept as
  `evidence/VER-000149/scratch/t2-with-the-prepared-change.json` and is not linked here.
- Linked run, the repository itself, this request's records only:
  `python3 scripts/run_tests.py --tier t2 --request <this request>`, run
  20261207T231110-376890, PASS: the four static and process checks. No code of the repository
  changed, so no suite was selected and nothing had to be built (`--build` not used; the run was
  made with a build tree of its own, which holds nothing but its record).
- Not run: the firmware build and the product suites (no product file is touched, now or by the
  prepared change). The board was not used.

## Regression impact and documentation

Now: none. Only records are added.

When the prepared change is applied (ADR-000230, "Consequences" and "Residual risk"):

- A second commit of a request no longer takes what its first commit left out of a `shared` or
  `concurrent` file. It can answer "nothing to commit" where it committed before.
- A request that recorded a version of such a file and changes the file again must record the
  version again. The commit and the release refusal say so.
- A release passes with a `concurrent` file still differing from HEAD by another request's lines,
  and names the file. `--abandon` stays for the request's own work.
- Claims that committed such a path before the change: `--snapshot --rebaseline` once, after
  checking that nothing left in the file is the request's (covered by a case).
- Documents changed with the code, in `docs.patch`: the requirement and its manifest row, the
  operating manual (section 4), `docs/process/recovery.md` ("Release refused"), `CI_CD.md`
  (sections 6.2, 6.3), `docs/verification/tests.md`. `AGENTS.md` and
  `docs/process/state-model.md` need no change.

Left open, not part of this request:

- Manifest rows another request adds between two commits of a request are still taken by the
  fallback when the committing request has no line of its own left to commit (ADR-000230,
  "Residual risk").
- A second commit of an `exclusive` path can revert a commit that HEAD holds and the working copy
  does not. No ticket yet.

## Escalation 2026-12-07

Reason: a change to the development process itself (`docs/process/process-protection.md`,
`docs/process/escalation.md`). The remedy for the reported defect changes protected requirement
text (REQ-DEVOPS-016, REQ-DEVOPS-042), the protected operating manual, and the commit and release
rules of `scripts/agent_process.py`, which every session in the shared tree runs on. One guard
becomes less strict: a release that is refused today passes when the only uncommitted content of
a `concurrent` path is another request's.

Evidence: ADR-000230 (the reproduction, the cause, the exact wording and code); VER-000149 and
`evidence/VER-000149/` (transcripts before and after, the two patch files with their hashes, the
test and mutation logs).

Options:

- (A) Approve ADR-000230 as written. Step 2 applies the two patch files byte for byte.
- (B) Approve with a change. The choices that could go the other way are listed in ADR-000230,
  "Options": drop the recorded version at a commit and move only the baseline; no guard for a
  sole holder; leave the `shared` manifests out, or close their fallback altogether; treat
  `exclusive` paths the same way.
- (C) Reject. The tools stay as they are; a request that shares a document releases with
  `--abandon` and a reason, and names its paths by hand in a second commit.

Also to decide: the request is typed BUG, and step 2 registers two protected artifacts.
`scripts/invariant_check.py` then warns that protected files are touched by a request that is not
typed PROCESS-CHANGE. Either the type is corrected before step 2 (the classifier accepts it) or
the warning is accepted.

A way around the defect until then, for a request that shares a file with another: after its
first commit of that file, run any further commit with `--dry-run` first, and leave the file out
with `--paths` when it is staged without a change of the request's own. The release still needs
`--abandon` with a reason, as REQ-CHAT-20261206-017 did.

## Traceability

REQ-CHAT-20261207-001 -> REQ-DEVOPS-042, REQ-DEVOPS-016, REQ-DEVOPS-023 (amendment of the first two proposed in ADR-000230, not yet made) -> ADR-000230 (PROPOSED) -> WORK-000137 -> VER-000149 (step 1: the reproduction, and the prepared change in scratch)

## Transitions

- 2026-12-08T04:00:45.924245+00:00 created in active by agent-dev-20261207223818-e38829
- 2026-12-08T04:12:03.451153+00:00 active -> needs-review by agent-dev-20261207223818-e38829: Owner's decision needed on a process change: ADR-000230 (PROPOSED). The reported defect of scripts/commit_request.py and the release check is reproduced (VER-000149) and its cause is found in scripts/agent_process.py. The remedy changes protected requirement text (REQ-DEVOPS-016, REQ-DEVOPS-042), the operating manual and the commit and release rules every session runs on; it is prepared as two patch files with recorded hashes (evidence/VER-000149/prepared/) and is NOT applied. Options: (A) approve ADR-000230 as written, (B) approve with a change, (C) reject.
