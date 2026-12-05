# Request: The root README.md is 97 lines, over the 80-line limit its test checks (scripts/

**Request ID:** REQ-AUTO-20261205-001
**Source:** automation
**Type:** DOCUMENTATION
**Priority:** NORMAL
**Created:** 2026-12-05T18:26:59-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The root README.md is 97 lines, over the 80-line limit its test checks (scripts/tests/test_root_readme.py test_it_exists_and_is_short, failing since c208062/ed9de0f). The failure blocks the completion gate of WORK-000080, WORK-000094 and WORK-000095. Bring the README within the limit by re-wrapping it, keeping every statement, link, picture and command.

## Classification

- Type: DOCUMENTATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: DOCUMENTATION (override)
  - final_type: DOCUMENTATION
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: override DOCUMENTATION accepted (text alone suggests BUG: request statement is framed as bug: failing, failure)
  - evidence: 'README' [head]; 'README' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate documentation per classification; derive requirement and verify.
Conversational context: Kestrel: the owner was offered a waiver or a README fix and has not asked for a waiver; re-wrapping keeps the rendered content the same.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Kestrel: the owner was offered a waiver or a README fix and has not asked for a waiver; re-wrapping keeps the rendered content the same.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000096
- Evidence: pending
