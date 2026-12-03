# Request: docs/decisions/decisions.txt lists ADR-000209 twice after commit db5feed: the sh

**Request ID:** REQ-AUTO-20261202-001
**Source:** automation
**Type:** DOCUMENTATION
**Priority:** NORMAL
**Created:** 2026-12-02T21:37:14-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> docs/decisions/decisions.txt lists ADR-000209 twice after commit db5feed: the shared-manifest commit of REQ-CHAT-20261202-004 added the corrected row but left the old row's removal uncommitted. Remove the stale row.

## Classification

- Type: DOCUMENTATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: DOCUMENTATION (override)
  - final_type: DOCUMENTATION
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override DOCUMENTATION accepted (text alone suggests BUG: request statement is framed as bug: stale)
  - evidence: 'docs' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate documentation per classification; derive requirement and verify.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000051
- Evidence: pending
