# Request: scripts/commit_request.py and the release check treat a document as wholly one r

**Request ID:** REQ-CHAT-20261207-001
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-07T01:25:44-05:00
**Status:** needs-review
**Attachments:** - none

## Original User Statement

> scripts/commit_request.py and the release check treat a document as wholly one request's, so two requests that edit different lines of the same file cannot each commit and release cleanly. Reported by the agent that processed REQ-CHAT-20261206-017 (WORK-000135, commit 52e5eb2), not yet reproduced by anyone else: (1) documents under docs/ (the work record WORK-000135 names them) were edited by that request and by REQ-CHAT-20261206-014, which is still uncommitted. It committed only its own lines with --snapshot --from-file. (2) After the commit, a dry run of commit_request.py for the same request showed it would stage the other request's remaining uncommitted lines in those documents as its own: existing behaviour is incorrect, a second commit would have taken work that is not the request's. (3) claim.py --release-request then refused because those files still differ from HEAD, although HEAD equals the request's recorded version byte for byte; the agent had to release with --abandon and a recorded reason, which misstates a completed request. Wanted: find the cause in the commit and release tools, make a completed request with shared documents commit exactly its recorded content and release without --abandon when HEAD holds that content, and add tests in scripts/tests with two requests sharing one file. This is a change to the process tools (docs/process/process-protection.md applies).

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: DOCUMENTATION (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests DOCUMENTATION: request statement is framed as documentation: docs, document, documents)
  - evidence: 'cannot' [head]; 'incorrect' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: find out whether the reported behaviour of `scripts/commit_request.py` and the release check is a defect of the tools, and if it is, repair it with a regression test in which two requests share one file.

- Step 1 (2026-12-07, agent-dev-20261207223818-e38829): reproduced first, in a throw-away git repository with two requests that hold one document `--concurrent` (VER-000149). It is a defect, not a misuse: the cause is in `scripts/agent_process.py` (ADR-000230, "The cause"). The remedy rewrites protected requirement text (REQ-DEVOPS-016, REQ-DEVOPS-042), relaxes a release guard and changes how every session's commits and releases are attributed, so it is a change to the process itself (`docs/process/process-protection.md`). ADR-000230 is written as PROPOSED. It holds the rule in plain words, the exact requirement and manual text, and the exact code. The change and its 13 cases are prepared and run in the scratch area and kept as two patch files with recorded hashes (`evidence/VER-000149/prepared/`). No tool and no protected document is changed. The request then waits in needs-review for the owner to approve, change or reject ADR-000230.
- Step 2 (after the owner's answer is recorded in this file): apply exactly what was approved, run t2, complete WORK-000137 through the gate (ADR-000230, "Process").
- Not part of this request: the two things ADR-000230 names as left open (manifest rows another request adds between two commits of a request; a second commit of an `exclusive` path that reverts a commit made past the working copy).

## Observed / Unknown

- Observed: see original statement above. All three reported points reproduce with the tools as committed at f4f35d8, in both orders of registration (VER-000149, `repro-before-*.txt`). The reporter's archived claim shows the documents registered `concurrent` and their versions recorded with `--from-file`.
- Also observed: the `--shared` manifests have the same defect, and it acted once in this repository's history (commit b01bd4f carries four manifest rows of another request).
- Unknown at intake, decided in ADR-000230 for the owner's review: what the baseline and the recorded version of a path are after a commit; which uncommitted content of a `concurrent` path counts as the request's own at the release; whether `shared` and `exclusive` paths follow the same rule.
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: recorded above (Inferred Intent)
- Requirement: REQ-DEVOPS-042 and REQ-DEVOPS-016 (amendment proposed in ADR-000230, not yet made); REQ-DEVOPS-025, REQ-DEVOPS-023
- Decision: ADR-000230 (PROPOSED)
- Work: WORK-000137
- Evidence: VER-000149 (step 1: the reproduction, and the prepared change in scratch; the change as applied is not verified)
