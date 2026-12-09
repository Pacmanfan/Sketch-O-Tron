# Request: firmware/sdk_build.py: with --source worktree a failed build leaves the previous

**Request ID:** REQ-AUTO-20261208-003
**Source:** automation
**Type:** BUG
**Priority:** LOW
**Created:** 2026-12-08T22:07:58-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> firmware/sdk_build.py: with --source worktree a failed build leaves the previous image where upload finds it, and a pio failure without text is reported without a cause. Observed 2026-12-08: `python3 firmware/sdk_build.py build --source worktree --items accepted` ended with exit 1 after 9 s (pio run -e cyd-i2c100-sdk: 62 compile lines, then FAILED, no error line in build.log); build/sdk/out/worktree/all/firmware.bin was then still the image built on 2026-12-07 from other code (sha256 e7822196...), and `python3 firmware/sdk_build.py upload --source worktree --dry-run` passed its checks on it and printed the write command. The same build passed on the second and third try (2,226,336 bytes); the cause of the first failure was not found (two other builds were running on the PC). With --source <commit> the output directory is per commit, so the case needs --source worktree. Expected: a build that fails removes or marks the image of its output directory so that upload refuses it ("the last build of this directory failed"), and the tool says when pio ended without an error line (and keeps the failed log beside the next one). Not a defect of the device.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: LOW
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: FAILED, defect, failed, failure
  - evidence: 'failed' [head]; 'failure' [head]; 'FAILED' [head]; 'failed' [head]; 'defect' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Seen by the coordinator on 2026-12-08 while recording the adoption of the rebuilt libraries (REQ-CHAT-20261206-007, WORK-000128 "Fourth part"). Logs: tmp/adopt/build-accepted.log (the failed try), build-accepted-2.log, build-accepted-3.log.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Seen by the coordinator on 2026-12-08 while recording the adoption of the rebuilt libraries (REQ-CHAT-20261206-007, WORK-000128 "Fourth part"). Logs: tmp/adopt/build-accepted.log (the failed try), build-accepted-2.log, build-accepted-3.log.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000143
- Evidence: pending
