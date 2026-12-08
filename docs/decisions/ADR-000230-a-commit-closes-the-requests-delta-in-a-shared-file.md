# ADR-000230: A commit closes the request's delta in a file several requests hold, and the release counts only the request's own uncommitted work

**Status:** PROPOSED (needs the owner's review: protected artifacts, and the commit and release rules of the process tools)
**Date:** 2026-12-07
**Type:** process change (protected artifacts: `docs/requirements/development_operations.md`, `docs/process/autonomous-operating-model.md`; commit and release rules: `scripts/agent_process.py`)
**Requirements:** `docs/requirements/development_operations.md` REQ-DEVOPS-042 (change attribution), REQ-DEVOPS-016 (claims and release), REQ-DEVOPS-025 (recovery sweep), REQ-DEVOPS-023 (process protection)
**Request:** REQ-CHAT-20261207-001
**Builds on:** ADR-000090 (concurrent agents, claims), ADR-000199 (release refused while owned work is uncommitted), ADR-000193 (the committed file mode), ADR-000185 (protected artifacts)

Nothing in this record is applied. The tools, the requirement and the
operating manual are as they were. The change is prepared as two patch files
with recorded hashes (section 7) and waits for the owner's answer (Options).

## Context

### The report

The agent that processed REQ-CHAT-20261206-017 (WORK-000135, commit 52e5eb2)
reported three things, and nobody had reproduced them:

1. It edited four documents under `docs/` that REQ-CHAT-20261206-014 was also
   editing and had not committed. Both requests held them `--concurrent`. It
   committed only its own lines with `claim.py --snapshot --from-file`.
2. After that commit, a dry run of `commit_request.py` for the same request
   staged the other request's remaining uncommitted lines in those documents
   as its own.
3. `claim.py --release-request` refused, because the files still differed
   from HEAD, although HEAD held the request's recorded version byte for
   byte. The agent released with `--abandon` and a reason, which records a
   completed request as having left work behind.

### Reproduced

All three reproduce, in a throw-away git repository with two requests that
register one document `--concurrent` and edit different lines of it
(VER-000149, `repro.py`; the tools as committed at f4f35d8, driven through
their command lines). Request A plays the reporter, request B the other
holder:

| Step | Command for A | What it printed |
|---|---|---|
| 1 | `claim.py --snapshot A --paths docs/guide.md --from-file <A's version>`, then `commit_request.py --request A` | `NOTE docs/guide.md: changes in this file that are not this request's left uncommitted`, `COMMITTED`. HEAD holds A's line and not B's, and equals A's recorded file byte for byte. |
| 2 | `commit_request.py --request A --dry-run` (A has changed nothing since) | `Staged for this request only: docs/guide.md`, 1 insertion, 1 deletion: B's line. Exit 0. |
| 2b | the same without `--dry-run` | `COMMITTED`. The commit carries `Request-Id:` A and B's line; no note. |
| 3 | `claim.py --release-request A` | `still has 1 uncommitted owned path(s): docs/guide.md. Commit them ... or release with --abandon`. Exit 4. |

The result is the same whether B's lines were in the file before A
registered it or were written afterwards.

The report is not a misuse of the tools. The archived claim of
REQ-CHAT-20261206-017 (`.agent/state/runtime/claims-history.jsonl`) shows the
four documents registered `concurrent`, their versions recorded with
`--from-file`, and the release as `released+abandoned` with three of the four
documents named. The files it had prepared hash to the blobs of 52e5eb2: HEAD
did hold its recorded version.

### The cause

Two places in `scripts/agent_process.py`.

**After a commit, the claim forgets what the commit knew.** For each
committed path, `commit_request()` sets the path's baseline to the committed
content and drops the request's recorded version. From then on the request's
version is the working copy again. The next commit computes "what this
request changed" as the working copy against that baseline. In a file whose
working copy also holds another request's uncommitted lines, that difference
is exactly the other request's lines. The first commit had printed that these
changes "are not this request's". The second takes them, without a note.

The same archived claim shows this state: for each of the four documents the
baseline is the blob committed in 52e5eb2, and no recorded version is left.

**The release does not attribute a `concurrent` path at all.**
`uncommitted_owned_paths()` counts a path as holding the request's
uncommitted work when it differs from HEAD in any way. Only a `shared`
manifest is attributed (by the request's id tokens). A `concurrent` path is
treated like an exclusive one, although the mode exists so that several
requests can have work in one file. While the other holder is in the middle
of its work, such a path always differs from HEAD, and the request cannot be
released without `--abandon`.

### The manifests have the same defect, and it has acted once

`work/work.txt`, `evidence/evidence.txt` and `docs/decisions/decisions.txt`
are registered `--shared`. A commit takes from them the lines that name the
request's ids. When it finds none, it falls back to the same difference
against the baseline. After a request's first commit that difference is
whatever other requests have added and not committed.

Reproduced the same way (VER-000149, `probe_adjacent.py`, case 1): A commits
its row; A's second commit of `work/work.txt` commits B's uncommitted row.

It is in this repository's history. Commit b01bd4f (REQ-CHAT-20261205-018,
2026-12-05 18:43:28, "VER-000102: correct the head of run ...") followed that
request's commit f58fa37 by 39 seconds. Its own change is a correction in
one evidence record. It also carries two `evidence/evidence.txt` rows
(VER-000099, VER-000100) and two changed `work/work.txt` rows (WORK-000094,
WORK-000095) that belong to REQ-CHAT-20261205-017, which committed its own
work six minutes later (823c05c). The two evidence records were made eight
minutes before f58fa37 (their `recorded:` lines), so the rows were in the
files when that first commit left them out, and the second commit took
them. Nothing was lost; the rows were published early and under another
request's name.

A scan of the history (VER-000149, `history_scan.py`) traced every manifest
row a commit added or changed to the request that owns it: 150 commits, 352
rows, 19 of them not traceable. It found no other case. The two other rows
it reports (db5feed, 30e660c) are a later request amending or superseding an
earlier decision together with that decision's record, which is intended.

### What the requirement says today

REQ-DEVOPS-042 says a commit takes "only that request's delta: the three-way
merge of the baseline, the content committed at HEAD, and the request's own
version (its snapshot, or the working tree when it has none)", and that a
commit "SHALL therefore neither publish another request's uncommitted work
nor revert a commit another session landed in the same file". A second
commit breaks the second sentence. The requirement does not say what the
baseline and the recorded version are after a commit; the code decides it.

REQ-DEVOPS-016 says the release "SHALL be refused while an owned path is
uncommitted". Read by the letter, that is what the code does. It cannot be
met honestly by a request that shares a document: the path stays uncommitted
through no work of its own.

### Why this needs the owner

`docs/process/process-protection.md` requires a process-change work item, a
decision record and human review for a change to the rules the development
process runs on, and `docs/process/escalation.md` lists such a change as a
reason to stop and ask. This change:

* rewrites two sentences of protected requirement text and adds two
  paragraphs (section 5), and three sentences of the protected operating
  manual (section 6);
* relaxes a guard: a release that is refused today will pass in the case
  described in section 2;
* changes, from the moment the tools are changed, how every session's
  commits and releases in this shared tree are attributed. Today two other
  claims exist, and one of them holds nine `concurrent` paths;
* rests on choices that have a cost either way (see "The choices").

The request is typed BUG, and the report is one: the tools break
REQ-DEVOPS-042 as it stands. The remedy is still a process change.

## Decision (proposed)

### 1. After a commit

A commit closes the request's delta in a path that several requests may hold
(`shared`, `concurrent`):

* The request's baseline for the path becomes the working copy as the commit
  left it. What the commit left uncommitted there is someone else's, and
  stays so: the next commit of the same request does not take it.
* A request that committed a version it had recorded (`--snapshot`, with or
  without `--from-file`) keeps a recorded version: that same content. What
  is written into the file afterwards is not its work either, until it
  records a new version.
* A request that committed from the working copy, with no recorded version,
  goes on as before: what the file gains after its commit is its delta.
* An `exclusive` path is not changed. Its baseline is the committed content
  and it keeps no recorded version. Nobody else may register it, so whatever
  it holds is its holder's.

### 2. Whether a path holds uncommitted work of a request

One answer for the release, the recovery sweep, the completion gate's count
and the worker's attempt report (they all call `uncommitted_owned_paths()`),
and it is the commit's own attribution:

* `exclusive`: any difference from HEAD. Unchanged.
* `shared`: the request's own lines, by its id tokens. Unchanged.
* `concurrent`: the path holds the request's uncommitted work when
  1. `commit_request.py` would still commit something for it, or
  2. its file mode was changed and not committed, or
  3. the file changed after the version the request recorded, and no other
     request holds the path. Nobody else can have written that change
     legitimately, so it is taken as the request's own that it forgot to
     record.

  Whatever cannot be decided counts as the request's work: an overlap with
  what was committed since, or a recorded version that can no longer be read.

A `concurrent` path that differs from HEAD only by what is not the request's
does not block the release.

### 3. What the tools print and record

* The release names each such path, `NOTE <path>: still differs from HEAD by
  changes that are not this request's; left in place`, and records the paths
  in the claim history as `left-in-place`. The archived claim then reads
  `released`, not `released+abandoned`.
* A commit that leaves a file out because it changed after the request's
  recorded version says so: `NOTE <path>: changed after this request recorded
  its version of it; nothing of it is staged. If the change is this
  request's, record its version (scripts/claim.py --snapshot ...) and commit
  again`. When nothing at all is staged, the same sentence is part of the
  "nothing to commit" refusal.
* The refusal of a release adds one sentence: a concurrent path that changed
  after the request recorded its version of it is committed only after that
  version is recorded again.

### 4. What does not change

* The first commit of a request. Everything about registration, baselines,
  `--snapshot` and its three variants, and the refusal of an overlap.
* `exclusive` paths, in the commit and in the release.
* The line-level attribution of manifests by id tokens.
* `--abandon`. It remains the way to leave the request's own work behind, and
  it is still required for it.
* The completion gate, apart from the number in its line "Implementation: N
  request-owned changed path(s)", which no longer counts a `concurrent` path
  holding only another request's lines.
* A request that never records a version is not protected from another
  holder's later lines, before or after its commit. That is the documented
  reason to record one.

### 5. The requirement text

`docs/requirements/development_operations.md`, REQ-DEVOPS-016. The sentence

> `--release-request` SHALL be refused while an owned path is uncommitted, unless `--abandon <reason>` records that the changes are left behind unowned (amended 2026-09-24, ADR-000199).

becomes

> `--release-request` SHALL be refused while an owned path holds uncommitted work of the request, unless `--abandon <reason>` records that the changes are left behind unowned (amended 2026-09-24, ADR-000199). Which uncommitted content of an owned path is the request's work is determined, per ownership mode, by REQ-DEVOPS-042 (amended, REQ-CHAT-20261207-001, ADR-000230: the release had counted every difference from HEAD in a `concurrent` path as the request's, so a request whose own part was committed could be released only with `--abandon` while another holder's lines in the same file were uncommitted).

REQ-DEVOPS-042 gains two paragraphs, after the paragraph that ends "a claim
recorded before this requirement (no baseline) SHALL fall back to it.":

> A commit closes the request's delta in a path that several requests may hold (`shared`, `concurrent`). After it, the request's baseline for that path SHALL be the working copy as the commit left it, so that what the commit left uncommitted there is neither taken by a later commit of the same request nor counted as its uncommitted work. A request that committed a version it had recorded (`--snapshot`) SHALL keep a recorded version — that same content — so that what is written into the file afterwards is not its work either until it records a new one; a later commit that leaves a file out for this reason SHALL say so, naming the file. A request that commits from the working copy (no recorded version) keeps doing so: what the file gains after its commit is its delta. An `exclusive` path keeps the committed content as its baseline and no recorded version: nobody else may register it, so what it holds is its holder's.

> Whether an owned path holds uncommitted work of a request (the release of REQ-DEVOPS-016, the recovery sweep of REQ-DEVOPS-025, the completion gate's count and the worker's attempt report) SHALL follow the same attribution as the commit: every difference from HEAD in an `exclusive` path; the request's own lines in a `shared` manifest; and in a `concurrent` path what `scripts/commit_request.py` would still commit for it, an uncommitted change of its file mode, or — when no other request holds the path — any change made after the version the request recorded. A `concurrent` path that differs from HEAD only by what is not the request's SHALL NOT block the release; the release SHALL name each such path and record it in the claim history (`left-in-place`). Whatever cannot be decided — an overlap, a recorded version that can no longer be read — SHALL count as the request's work. A claim that committed before this amendment has the committed content as its baseline, so what remains in the file still counts as its own until the request declares it someone else's (`--snapshot --rebaseline`). (Amended, REQ-CHAT-20261207-001, ADR-000230: after REQ-CHAT-20261206-017 had committed its recorded version of documents it held together with REQ-CHAT-20261206-014, a dry run of a second commit staged the other request's uncommitted lines as its own, and its release was refused although HEAD held its recorded version byte for byte.)

Its `Verification:` list gains, after the file-mode cases:

> after a commit of a file several requests hold (13 cases, REQ-CHAT-20261207-001): `test_a_second_commit_after_a_recorded_version_takes_nothing_of_the_co_holder`, `test_release_after_committing_a_recorded_version_needs_no_abandon`, `test_what_the_co_holder_writes_after_the_commit_is_not_the_committers_either`, `test_a_later_change_of_its_own_is_committed_once_it_is_recorded`, `test_release_is_refused_while_its_own_work_in_a_shared_document_is_uncommitted`, `test_release_is_refused_when_a_sole_holders_document_changed_after_its_recorded_version`, `test_commits_from_the_working_copy_still_take_each_later_change`, `test_shared_manifest_second_commit_leaves_the_other_requests_row`, `test_exclusive_path_recorded_version_then_a_later_change_is_committed_as_before`, `test_a_claim_committed_before_this_rule_is_released_after_rebaseline`, `test_release_is_refused_when_its_change_overlaps_what_was_committed_since`, `test_an_unreadable_recorded_version_counts_as_uncommitted_work`, `test_mode_only_change_of_a_shared_document_still_counts_as_uncommitted`;

`docs/requirements/requirements.txt` gains one row:

> commit-closes-the-delta | development_operations.md | REQ-DEVOPS-042 (amended: a commit closes the request's delta in a path several requests may hold - the baseline becomes the working copy as the commit left it, a recorded version stays recorded, so a later commit of the same request does not take the co-holder's uncommitted lines; whether a path holds uncommitted work of a request follows the commit's attribution), REQ-DEVOPS-016 (amended: the release is refused while an owned path holds uncommitted work of the request; a concurrent path that differs from HEAD only by what is not the request's is named, recorded as left-in-place and does not block it) (ADR-000230, REQ-CHAT-20261207-001) | python3 -m unittest scripts.tests.test_process_concurrency (GitCommitBoundaries, the 13 cases named in REQ-DEVOPS-042)

### 6. The operating manual

`docs/process/autonomous-operating-model.md`, section 4, three additions. To
the bullet "Record your version when an edit round is done", at its end:

> A recorded version of a `--shared` or `--concurrent` path stays recorded after you commit it (as the commit left the file): what is written into that file afterwards is committed by you only once you record a new version, and a commit that leaves the file out for that reason names it (ADR-000230).

In the bullet "Two requests may legitimately hold the same file", the second
sentence becomes:

> `commit_request.py` commits only your delta over the baseline, so another request's uncommitted work stays uncommitted and its committed work is not reverted; it stays the other request's after your commit too — your next commit does not take it.

In the bullet "Finish", the release becomes:

> `claim.py --release-request <file>` (refused while owned work is uncommitted; another request's uncommitted lines in a `--concurrent` file you both hold are not your work — the release names the file and leaves it in place).

`AGENTS.md` and `docs/process/state-model.md` stay as they are. Their
sentences ("Release only when everything you own is committed"; "nothing
owned uncommitted, or --abandon") remain true.

### 7. The code

Appendix A is the whole change to the three tools. It and the tests are in
`tools.patch`; sections 5, 6 and 8 are in `docs.patch`. Both are kept in
`evidence/VER-000149/prepared/`:

| File | sha256 |
|---|---|
| `tools.patch` | `5915990c1fb2f124f456896061ec42e2db36cbd94ce86da2568d0cad9b6f40f7` |
| `docs.patch` | `54f79d065511cb10dd74bc914cf03772e21a1ff0a10addd6ca7c94977b2ba341` |

`tools.patch` changes `scripts/agent_process.py`, `scripts/claim.py` (the
help text and the release note), `scripts/commit_request.py` (its
description and the commit note) and
`scripts/tests/test_process_concurrency.py` (13 new cases). Both apply to
f4f35d8.

### 8. Other documents, changed with the code

In `docs.patch`, none of them protected:

* `docs/process/recovery.md`, "Release refused": what counts as the
  request's work per mode, the release note, and the two cases that are
  still refused with what to do.
* `CI_CD.md`, sections 6.2 and 6.3: one sentence each on `--snapshot` after
  a commit and on the release.
* `docs/verification/tests.md`: the 13 cases.

## The choices

**The baseline after a commit is the working copy, not the committed
content.** The delta is always measured between two states of the working
copy. Measuring it from the committed content turns everything the commit
deliberately left out into "changed since".

**A recorded version stays recorded.** Moving the baseline alone would cover
only the lines that were in the file at the moment of the commit. The other
holder is in the middle of its work and keeps writing. With the baseline
moved and no recorded version, a line it writes five minutes later would
again be the committer's, in a second commit and in the release. A request
that recorded a version has said "my work is what I record". The commit
should not silently withdraw that.

The cost is on the committer's side. If it changes the same file again after
its commit, it has to record the version again before the next commit. The
commit names the file when it leaves it out. A plain `--snapshot` then takes
only what the file gained since the commit, not the other holder's older
lines, because the baseline is the working copy of that moment.

**A request that never recorded a version is left alone.** Its second commit
takes what the file gained since its first, as today. A progress commit
followed by a completion commit of the same document needs nothing new.

**`exclusive` paths are left alone.** The operating manual tells agents to
record their version when an edit round is done (`claim.py --snapshot
<request>`; without `--paths` it records every path the request holds). They
then commit and go on editing their own files: the work record, the
evidence. If a recorded version stayed recorded there, the next commit would
leave those edits out. On an exclusive path nobody else can hold work, so
there is nothing to protect.

**The guard for a sole holder.** Without point 3 of section 2, a request that
recorded a version, committed, changed the file again and forgot to record
it could be released with that change left behind, owned by nobody. That is
what the release rule exists to prevent (ADR-000199). With another holder
present the change is presumed to be that holder's. Without one it is
presumed to be the request's own.

**One function for all callers.** The release, the sweep, the gate's count
and the worker's report ask the same question. Two answers would let a
request be "clean" for one and "dirty" for another.

## Consequences

* The reported sequence ends as the request asked. The second commit takes
  nothing of the other holder's, and the release passes without `--abandon`
  and says which file it left differing from HEAD.
* A second commit no longer publishes another request's manifest rows that
  were in the file at the first commit (the b01bd4f case).
* A commit can now answer "nothing to commit" where it used to commit: when
  everything that differs is another holder's. The message names the file
  and the command, should the change be the request's own after all.
* Claim records gain nothing new except the history entry `left-in-place`.
  `baseline_blob` and `mine_blob` keep their meaning; `mine_from` reads
  `commit <sha>: the working copy as that commit left it` after a commit.

### Residual risk

* **A change of its own that the request did not record, in a file another
  request holds.** After a commit from a recorded version, such a change is
  not committed (the commit says so) and does not block the release (the
  release names the file). It is then the other holder's to commit or to
  question. Before this change the release would have refused. The tools
  cannot tell whose a line in a shared working copy is; a recorded version
  is the only statement they have.
* **Manifest rows another request adds between two commits of a request.**
  The rule fixes what was in the file at the commit. When a later commit of
  the request finds no line naming its ids, the fallback still takes what
  the file gained since, unless the request had recorded a version of the
  manifest. Closing that needs a decision about the fallback itself (should
  a `shared` path ever be committed by its difference after a first
  commit?), which goes beyond this request. Not changed here.
* **A wrongly presumed holder.** "Another request holds the path" is read
  from the claims in the same checkout, parked ones included. A claim that
  stays parked for days keeps counting as a holder.

### Not changed, found while testing

A second commit of an `exclusive` path can revert a commit that HEAD holds
and the working copy does not (VER-000149, `probe_adjacent.py`, case 2; before
and after the prepared change alike). It needs a commit made past the
working copy, which a single shared tree produces only with `--from-file` or
with another worktree. It breaks the same sentence of REQ-DEVOPS-042. It is
outside this request and has no ticket yet.

### Claims that exist when the change is applied

A claim that committed a `shared` or `concurrent` path under the old rule has
the committed content as its baseline. Under the new release check what
remains in such a file still counts as its own, as today. After checking that
nothing left there is the request's:
`claim.py --snapshot <request> --paths <path> --rebaseline`, then the release
passes (covered by a test). Without this change `--rebaseline` does not help
the release. As read on 2026-12-07, none of the nine `concurrent` paths of
REQ-CHAT-20261206-014's claim differs from HEAD, so the release check has
nothing to attribute there. The prepared check was not run against that
claim.

## Options

* **(A) Approve as written.** Step 2 applies `tools.patch` and `docs.patch`
  with the hashes above, byte for byte, and this record becomes ACCEPTED.
* **(B) Approve with a change.** The choices the owner may want otherwise:
  1. a recorded version is dropped by the commit and only the baseline moves
     (smaller; a line the other holder writes after the commit is again the
     committer's);
  2. no guard for a sole holder (point 3 of section 2);
  3. `shared` manifests are left out of the rule (then the b01bd4f case
     stays), or the fallback is closed for them altogether (see Residual
     risk);
  4. `exclusive` paths follow the same rule.
* **(C) Reject.** The tools stay. A request that shares a document releases
  with `--abandon` and a reason, and a second commit must name its paths by
  hand.

Also for the owner or the coordinator: the request is typed BUG. Step 2
registers two protected artifacts. `scripts/invariant_check.py` then reports
PROTECTED_FILES_TOUCHED_WITHOUT_PROCESS_CHANGE for a request that is not
typed PROCESS-CHANGE (a warning; a failure with `--strict`). The completion
gate only needs the work record to be `Type: process-change` with this
decision, which it is. Either the request's type is corrected first
(`scripts/create_request.py --file <request> --reclassify --type
PROCESS-CHANGE`; the classifier accepts that type for this request's text,
checked without changing the record) or the warning is accepted.

## Process

Step 1, 2026-12-07, agent-dev-20261207223818-e38829. Nothing protected was
changed or registered, and no file under `scripts/` was changed in the
repository. Everything below ran in scratch clones of f4f35d8 under `tmp/`,
which were removed afterwards; the logs are in `evidence/VER-000149/`.

* The reproduction, before and after: `repro.py` in both orders of
  registration and with a real second commit; `probe_adjacent.py`. The
  history scan (`history_scan.py`) read the repository itself and changed
  nothing.
* The whole development-system suite
  (`python3 -m unittest discover -s scripts/tests`): 418 cases pass (5 skipped) on
  f4f35d8, 431 pass (5 skipped) with both patches applied.
* The 13 new cases against the tools as they are:
  7 of them fail (6 failures, 1 error) and 6 pass.
  The cases that pass there are the ones that pin what must not change (the
  request's own uncommitted work still refuses the release; commits from the
  working copy; exclusive paths; an overlap; an unreadable recorded version;
  a mode change).
* Mutation check (`mutate.py`): 16 single changes to the prepared
  tools, each removing or weakening one condition; 16 caught,
  none survived.
* `python3 scripts/run_tests.py --tier t2 --no-cache --paths <the ten changed
  files>` in a fresh clone with both patches applied from the patch files:
  run 20261207T225826-208248, PASS (the four static and process checks and the
  whole `scripts/unit` group).
  A `--paths` run in a scratch tree; it is not gate evidence for the applied
  change.
* Not run: the firmware build and the product suites. No product file is
  among the ten. The board was not used.

Step 2, after the owner's answer, by whoever resumes the request:

1. Claim the request again; move the work record back to `active`.
2. Check both hashes; `git apply --check` both patches. If the tree has
   moved in these files, stop and compare before anything is applied.
3. Register the ten files (`scripts/claim.py --own`), the two protected ones
   among them, then apply.
4. `python3 scripts/run_tests.py --tier t2 --request <request> --no-cache`
   in a build tree of its own, a new evidence record with that run, the
   audits, the completion gate, completion, commit, release.
5. Tell `all` (`scripts/msg.py send --to all`) that commits and releases of
   shared files changed, with the two notes to expect.

## Appendix A: the change to the tools

`git diff` of `scripts/agent_process.py`, `scripts/claim.py` and
`scripts/commit_request.py`, as in `tools.patch` (which also holds the
tests):

```diff
diff --git a/scripts/agent_process.py b/scripts/agent_process.py
index dcbe15e..c5f6643 100644
--- a/scripts/agent_process.py
+++ b/scripts/agent_process.py
@@ -19,7 +19,9 @@ shared process state goes through the primitives in this module:
 * ``move_request(...)`` — no-clobber state transitions (link + unlink).
 * ``commit_request(...)`` — commits exactly the paths a request owns, built in
   a private git index and published with a compare-and-swap on HEAD, so the
-  shared index and other agents' changes can never be swept in.
+  shared index and other agents' changes can never be swept in. A commit
+  closes the request's delta in a file several requests may hold: what it
+  left in the working copy is not the request's afterwards either (ADR-000230).
 
 Shared state lives under ``<main worktree>/.agent/state`` (resolved through
 ``git rev-parse --git-common-dir``), so every worktree of a clone sees the same
@@ -1189,15 +1191,65 @@ def completion_status(root: Path, claim: dict) -> tuple[bool, str, list[dict]]:
     return True, f"{len(gates)} linked work record(s) with a current PASS gate record", gates
 
 
-def uncommitted_owned_paths(root: Path, claim: dict, include_request_files: bool = True) -> list[str]:
+def _held_by_other_requests(root: Path, claim: dict) -> set[str]:
+    """Paths that another request's claim in the same checkout has registered."""
+    here = _worktree_key(claim, root)
+    return {p for c in all_claims(root)
+            if c.get("kind", "request") == "request" and c.get("target") != claim.get("target")
+            and _worktree_key(c, root) == here
+            for p in (c.get("files") or {})}
+
+
+def _own_work_uncommitted(root: Path, relpath: str, entry: dict, held_by_another: bool) -> bool:
+    """Does a ``concurrent`` path that differs from HEAD hold uncommitted work
+    of the request whose registration ``entry`` is (REQ-DEVOPS-042, ADR-000230)?
+
+    The answer comes from the same recorded state the commit uses, so the two
+    cannot disagree: the path holds the request's work while
+    ``commit_request()`` would stage something for it. It also does, with
+    nobody to attribute it to, when the file changed after the request
+    recorded its version and no other request holds the path. Whatever cannot
+    be decided -- an overlap, a recorded blob that is gone -- counts as the
+    request's work, so nothing is released on a guess."""
+    try:
+        content, reason = _delta_content(root, relpath, entry.get("baseline_blob") or "", entry.get("mine_blob", ""))
+        head = _blob_bytes(root, head_blob(root, relpath))
+        if content is None and not reason.startswith("unchanged"):
+            return True                 # overlaps what was committed since: the commit would refuse too
+        if content is not None and content != head:
+            return True                 # its delta is not (all) in HEAD
+        committed_mode = _head_mode(root, relpath)
+        if _worktree_mode(root, relpath, committed_mode) != committed_mode:
+            return True                 # a mode-only change (chmod) of this path is not committed
+        mine = entry.get("mine_blob", "")
+        if mine and not held_by_another:
+            try:
+                now = (checkout_root(root) / relpath).read_bytes()
+            except (FileNotFoundError, IsADirectoryError):
+                now = b""
+            if now != _blob_bytes(root, mine):
+                return True             # written after the recorded version, and nobody else holds the path
+        return False
+    except ProcessError:
+        return True
+
+
+def uncommitted_owned_paths(root: Path, claim: dict, include_request_files: bool = True,
+                            left: list | None = None) -> list[str]:
     """Owned paths holding work of this request that is not committed.
 
-    For an ordinary path that is any difference from HEAD. A ``shared``
+    For an ``exclusive`` path that is any difference from HEAD: nobody else
+    may register it, so whatever it holds is the holder's. A ``shared``
     manifest (``work.txt``, ``evidence.txt``) is attributed line by line, so
     only this request's own lines count: other requests' uncommitted rows in
     the same file are theirs, and must not keep this request from releasing
-    its claim once its own rows are committed."""
+    its claim once its own rows are committed. A ``concurrent`` path is
+    attributed by this request's recorded delta (``_own_work_uncommitted``):
+    another request's uncommitted lines in a document both hold are that
+    request's (ADR-000230). Such paths -- different from HEAD, nothing of
+    this request's uncommitted -- are appended to ``left`` when it is given."""
     tokens = [t for t in [claim.get("request_id"), claim.get("target"), *(claim.get("tokens") or [])] if t]
+    held_elsewhere: set[str] | None = None
     out = []
     for p, f in sorted((claim.get("files") or {}).items()):
         if f.get("request_file") and not include_request_files:
@@ -1211,6 +1263,14 @@ def uncommitted_owned_paths(root: Path, claim: dict, include_request_files: bool
                 content, _left = _attributed_content(root, p, tokens)
                 if content is None or content == _blob_bytes(root, head_blob(root, p)):
                     continue            # nothing of this request's is left uncommitted here
+            if (f.get("mode") == "concurrent" and f.get("baseline_blob") is not None
+                    and not (checkout_root(root) / p).is_symlink()):
+                if held_elsewhere is None:
+                    held_elsewhere = _held_by_other_requests(root, claim)
+                if not _own_work_uncommitted(root, p, f, p in held_elsewhere):
+                    if left is not None:
+                        left.append(p)
+                    continue            # what still differs from HEAD here is not this request's
             out.append(p)
         except ProcessError:
             continue
@@ -1342,23 +1402,32 @@ def release_request(root: Path, name: str, agent_id: str, requeue: bool = False,
                     abandon: str | None = None) -> dict:
     """Release the claim after the final commit.
 
-    Refused while an owned path still differs from HEAD (it would be left
-    uncommitted and unowned: CI_CD_ROADMAP COR-04) unless ``abandon`` gives a
-    reason; the abandoned paths are recorded in the claim history. With
-    ``requeue`` a processing request returns to the inbox (its own request
-    files are then not counted)."""
+    Refused while an owned path still holds uncommitted work of this request
+    (it would be left uncommitted and unowned: CI_CD_ROADMAP COR-04) unless
+    ``abandon`` gives a reason; the abandoned paths are recorded in the claim
+    history. What ``uncommitted_owned_paths()`` attributes to this request is
+    its work: every difference from HEAD in a path it holds exclusively, its
+    own lines in a shared manifest, its recorded delta in a concurrent path.
+    Concurrent paths that still differ from HEAD by what is not this
+    request's are recorded in the claim history (``left-in-place``) and
+    returned as ``_left_in_place``. With ``requeue`` a processing request
+    returns to the inbox (its own request files are then not counted)."""
     with exclusive(root, "claims"):
         data = require_owner(root, name, agent_id)
         locs = [s for s, _ in locate_request(root, name)]
         if locs == ["processing"] and not requeue:
             raise ProcessError(BAD_STATE, f"request {name} is still processing; complete/reject/needs-review it "
                                "first, or pass --requeue to return it to the inbox")
-        pending = uncommitted_owned_paths(root, data, include_request_files=not (requeue and locs == ["processing"]))
+        left: list[str] = []
+        pending = uncommitted_owned_paths(root, data, include_request_files=not (requeue and locs == ["processing"]),
+                                          left=left)
         if pending and not (abandon and abandon.strip()):
             raise ProcessError(BAD_STATE, f"request {name} still has {len(pending)} uncommitted owned path(s): "
                                + ", ".join(pending[:10]) + ("…" if len(pending) > 10 else "")
                                + ". Commit them (scripts/commit_request.py) first, or release with "
-                               "--abandon '<reason>' to leave them uncommitted and unowned (recorded).")
+                               "--abandon '<reason>' to leave them uncommitted and unowned (recorded). "
+                               "A concurrent path that changed after this request recorded its version of it "
+                               "is committed only after that version is recorded again (scripts/claim.py --snapshot).")
         if locs == ["processing"]:
             dst = move_request(root, name, "processing", "inbox")
             _set_request_status(dst, "inbox")
@@ -1366,8 +1435,13 @@ def release_request(root: Path, name: str, agent_id: str, requeue: bool = False,
         if pending:
             _history(data, "abandoned", paths=pending, reason=abandon, agent_id=agent_id)
             event += "+abandoned"
+        if left:
+            # Not abandoned: nothing of this request's is in them. Recorded so
+            # the release says which files it left differing from HEAD.
+            _history(data, "left-in-place", paths=left, agent_id=agent_id)
         _archive_claim(root, data, event)
         lock_path(root, name).unlink()
+        data["_left_in_place"] = left
         return data
 
 
@@ -1625,23 +1699,35 @@ def _index_mode(root: Path, relpath: str, env: dict) -> str:
     return entry[0] if entry else "100644"
 
 
-def _commit_mode(root: Path, relpath: str, env: dict) -> str:
-    """The mode a plain `git add` would record for `relpath`: 100755 when the
-    working-tree file has its owner-exec bit, 100644 otherwise. Where git
-    does not trust the executable bit (core.fileMode=false) or the path is
-    not a regular file in the working tree, the indexed mode is kept
-    (REQ-DEVOPS-042, ADR-000193)."""
-    indexed = _index_mode(root, relpath, env)
+def _head_mode(root: Path, relpath: str) -> str:
+    """The mode HEAD records for `relpath` ("" when HEAD does not have it)."""
+    entry = git(root, "ls-tree", "HEAD", "--", relpath, check=False).split()
+    return entry[0] if entry else ""
+
+
+def _worktree_mode(root: Path, relpath: str, recorded: str) -> str:
+    """The mode a plain `git add` would record for `relpath`, given the mode
+    recorded for it so far: 100755 when the working-tree file has its
+    owner-exec bit, 100644 otherwise. Where git does not trust the
+    executable bit (core.fileMode=false) or the path is not a regular file
+    in the working tree, the recorded mode is kept (REQ-DEVOPS-042,
+    ADR-000193)."""
     path = checkout_root(root) / relpath
-    if indexed not in ("100644", "100755") or path.is_symlink() or not path.is_file():
-        return indexed
+    if recorded not in ("100644", "100755") or path.is_symlink() or not path.is_file():
+        return recorded
     trust = subprocess.run(["git", "config", "--type=bool", "core.fileMode"], cwd=str(checkout_root(root)),
                            capture_output=True, text=True).stdout.strip()
     if trust == "false":
-        return indexed
+        return recorded
     return "100755" if path.stat().st_mode & stat.S_IXUSR else "100644"
 
 
+def _commit_mode(root: Path, relpath: str, env: dict) -> str:
+    """The mode this commit records for `relpath`: `_worktree_mode()` of the
+    mode in the commit's index."""
+    return _worktree_mode(root, relpath, _index_mode(root, relpath, env))
+
+
 def _blob_bytes(root: Path, blob: str) -> bytes:
     if not blob:
         return b""
@@ -1811,7 +1897,7 @@ def commit_request(root: Path, name: str, agent_id: str, message: str, paths: li
                 trailers.append(f"Test-Run: {run}")
     tokens = [t for t in [data.get("request_id"), name, *data.get("tokens", [])] if t]
     result = {"request_id": data.get("request_id"), "agent_id": agent_id, "paths": [], "partial": [], "commit": None,
-              "trailers": trailers}
+              "trailers": trailers, "unrecorded": []}
     conflicts: list[str] = []
     with exclusive(root, "git-commit"):
         head = git(root, "rev-parse", "--verify", "HEAD").strip()
@@ -1869,6 +1955,13 @@ def commit_request(root: Path, name: str, agent_id: str, message: str, paths: li
                         indexed, wanted = _index_mode(root, p, env), _commit_mode(root, p, env)
                         if blob and indexed != wanted:
                             git(root, "update-index", "--cacheinfo", f"{wanted},{blob},{p}", env=env)
+                        recorded = data["files"][p].get("mine_blob", "")
+                        if recorded and (top / p).read_bytes() != _blob_bytes(root, recorded):
+                            # The file changed after this request recorded its
+                            # version of it, and that version holds nothing new:
+                            # said aloud, because a change of the request's own
+                            # that it did not record is left out here.
+                            result["unrecorded"].append(p)
                     continue
                 if entry_mode == "shared":
                     # Claims registered before REQ-DEVOPS-042 carry no
@@ -1892,7 +1985,12 @@ def commit_request(root: Path, name: str, agent_id: str, message: str, paths: li
             if outside:
                 raise ProcessError(INVALID, f"internal safety check failed, staged paths outside ownership: {outside}")
             if not staged:
-                raise ProcessError(INVALID, "nothing to commit: owned changes contain no attributable hunks")
+                raise ProcessError(INVALID, "nothing to commit: owned changes contain no attributable hunks"
+                                   + ("".join(f"\n  {p}: changed after this request recorded its version of it; "
+                                              "nothing of it is staged. If the change is this request's, record its "
+                                              f"version (scripts/claim.py --snapshot <request> --paths {p} "
+                                              "[--from-file <prepared>]) and commit again"
+                                              for p in result["unrecorded"])))
             result["paths"] = staged
             result["stat"] = git(root, "diff", "--cached", "--stat", "HEAD", env=env)
             if dry_run:
@@ -1944,7 +2042,26 @@ def commit_request(root: Path, name: str, agent_id: str, message: str, paths: li
                                    capture_output=True, text=True)
                 f["baseline_blob"] = r.stdout.strip() if r.returncode == 0 else ""
                 f["baseline_at"] = now_iso()
-                f.pop("mine_blob", None)
+                recorded = bool(f.pop("mine_blob", None))
+                if f.get("mode") in ("shared", "concurrent") and not (top / p).is_symlink():
+                    # A file several requests may hold (ADR-000230). The
+                    # commit took this request's delta; what the working copy
+                    # holds beyond it is someone else's, and stays so: the
+                    # starting point is the working copy as the commit left
+                    # it, not the committed content. Otherwise the next
+                    # commit of this request would take the co-holder's
+                    # uncommitted lines as "what changed since", and the
+                    # release would count them as this request's.
+                    # A request that committed a version it had recorded
+                    # (--snapshot) keeps a recorded version -- this content --
+                    # so that what is written into the file afterwards is not
+                    # its work either, until it records a new one. A request
+                    # that committed from the working copy keeps doing so.
+                    f["baseline_blob"] = baseline_blob(root, p)
+                    if recorded and f["baseline_blob"]:
+                        f["mine_blob"] = f["baseline_blob"]
+                        f["mine_at"] = now_iso()
+                        f["mine_from"] = f"commit {commit[:12]}: the working copy as that commit left it"
         _touch(data)
         _save_claim(root, data)
     return result
diff --git a/scripts/claim.py b/scripts/claim.py
index c4ece35..35520ae 100755
--- a/scripts/claim.py
+++ b/scripts/claim.py
@@ -35,7 +35,10 @@ Lifecycle (agent id from --agent-id or $AGENT_ID; uid/pid defaults are refused):
                                                           # this request's; --from-file records this request's
                                                           # version of ONE path from another file, for a shared
                                                           # file whose working copy also holds work that is not
-                                                          # this request's
+                                                          # this request's. After a commit of a --shared or
+                                                          # --concurrent path a recorded version stays recorded
+                                                          # (as the commit left the file): record a new one
+                                                          # before committing later changes of that file
   --heartbeat <file>                                      # "still working" (commit/own/claim also refresh it)
   --run <file> [--label L] -- CMD ...                     # run a long step (build, test tier): the claim is ALIVE
                                                           # while it runs and its heartbeat is refreshed
@@ -46,7 +49,10 @@ Lifecycle (agent id from --agent-id or $AGENT_ID; uid/pid defaults are refused):
                                                           # --record); reject needs --reason; --waive-gate is a
                                                           # recorded human override
   --release-request <file> [--requeue] [--abandon TEXT]   # owner-only; after the final commit. Refused while an
-                                                          # owned path is uncommitted, unless --abandon <reason>
+                                                          # owned path holds uncommitted work of this request,
+                                                          # unless --abandon <reason>. Another request's
+                                                          # uncommitted lines in a --concurrent file both hold
+                                                          # are not this request's work: they stay, and are named
   --create-worktree <file> [--worktree-dir DIR]           # optional isolated git worktree + branch for the request
 
 Inspection / recovery:
@@ -334,6 +340,8 @@ def _main():
                 return 0
         if a.release_request:
             d = proc.release_request(root, name(a.release_request), a.agent_id, requeue=a.requeue, abandon=a.abandon)
+            for p in d.get("_left_in_place") or []:
+                print(f"NOTE {p}: still differs from HEAD by changes that are not this request's; left in place")
             print(f"RELEASED {name(a.release_request)}")
             return 0
         if a.recover_request:
diff --git a/scripts/commit_request.py b/scripts/commit_request.py
index 7a374fb..1e8bb8d 100755
--- a/scripts/commit_request.py
+++ b/scripts/commit_request.py
@@ -15,7 +15,12 @@ they capture other agents' uncommitted work. This helper instead:
      three-way merge of the baseline recorded when the path was registered,
      what is committed now, and the working tree. Another request's changes to
      the same file are left uncommitted, and an overlap is refused with the
-     path named rather than resolved by guessing. Claims registered before
+     path named rather than resolved by guessing. In a file several requests
+     may hold (--shared, --concurrent) a commit closes this request's delta:
+     what the commit left in the working copy is not this request's in its
+     next commit either, and a request that committed a recorded version
+     (claim.py --snapshot) commits later changes of that file only after
+     recording a new one (ADR-000230). Claims registered before
      REQ-DEVOPS-042 carry no baseline and fall back to id-token attribution
      for --shared paths;
   5. prints the staged file list/stat (--dry-run stops here);
@@ -89,6 +94,10 @@ def main():
                 print(f"NOTE {part['path']}: {part['left_uncommitted']} left uncommitted")
             else:
                 print(f"NOTE {part['path']}: {part['unattributed_hunks']} hunk(s) not naming this request left uncommitted")
+        for p in res.get("unrecorded", []):
+            print(f"NOTE {p}: changed after this request recorded its version of it; nothing of it is staged. "
+                  f"If the change is this request's, record its version (scripts/claim.py --snapshot <request> "
+                  f"--paths {p} [--from-file <prepared>]) and commit again")
         for p in res.get("index_left_untouched", []):
             print(f"NOTE shared index entry for {p} was staged by someone else and was left as is")
         for p in res.get("index_refresh_failed", []):
```
