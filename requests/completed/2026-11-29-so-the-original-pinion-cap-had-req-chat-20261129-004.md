# Request: so - the original pinion cap had a cylinder that 'plugged into' the main body. T

**Request ID:** REQ-CHAT-20261129-004
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-11-29T22:12:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> so - the original pinion cap had a cylinder that 'plugged into' the main body. This version does not. Compare the previous version to this one and restore. (follows REQ-CHAT-20261129-003)

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: does not
  - evidence: 'does not' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: The pinion (shaft) cap of REQ-CHAT-20261129-003 (commit 9020b6b) is a 25.8 mm cylinder pressed into a 26 mm opening in the gear cover, with no shoulder. The original cap had a 21.8 mm spigot that plugged 2 mm into a 22 mm opening, and a 26 mm body seated on the cover's roof. Restore the plug and shoulder, keeping the domed top that is never wider than the cylinder.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

The pinion (shaft) cap of REQ-CHAT-20261129-003 (commit 9020b6b) is a 25.8 mm cylinder pressed into a 26 mm opening in the gear cover, with no shoulder. The original cap had a 21.8 mm spigot that plugged 2 mm into a 22 mm opening, and a 26 mm body seated on the cover's roof. Restore the plug and shoulder, keeping the domed top that is never wider than the cylinder.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000042
- Evidence: pending
