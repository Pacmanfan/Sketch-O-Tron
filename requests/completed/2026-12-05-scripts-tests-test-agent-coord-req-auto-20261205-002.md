# Request: scripts/tests/test_agent_coordination.py WebPanel test_the_event_stream_sends_a_

**Request ID:** REQ-AUTO-20261205-002
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-05T18:35:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> scripts/tests/test_agent_coordination.py WebPanel test_the_event_stream_sends_a_snapshot_and_again_when_a_message_arrives fails with 'TimeoutError: timed out' at line 558 (2 of 3 runs alone at load 7.5; also in the REQ-017 t2 run). The test raises the stream's interval to 60 s and then sends 'settle' without announcing it; when the server has already begun its 60 s wait, no snapshot arrives within the 20 s read timeout. Announce the settle message too, so the test no longer depends on which wait is running.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: fails
  - evidence: 'fails' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Kestrel: found while clearing the scripts/unit failures that block WORK-000080, WORK-000094 and WORK-000095; web_panel.py sends a snapshot only when it changed, so an extra announcement cannot produce a second settle snapshot.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Kestrel: found while clearing the scripts/unit failures that block WORK-000080, WORK-000094 and WORK-000095; web_panel.py sends a snapshot only when it changed, so an extra announcement cannot produce a second settle snapshot.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000097
- Evidence: pending
