# Request: I'm getting some errors on the web page now - "not enough memory to fulfill requ

**Request ID:** REQ-CHAT-20261205-005
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-05T01:43:34-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> I'm getting some errors on the web page now - "not enough memory to fulfill request" . I am also getting a motion fault on the manual screen after taking control. also - the manual jog controle are out of order The left arro is appear to the right of the top arrow button. I also am getting a message - "Not enough memory to receive this request" when uploading a photo. use sd storage if needed

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: DOCUMENTATION (confidence medium)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests DOCUMENTATION: request statement is framed as documentation: manual)
  - evidence: 'out of order' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Device log (95c4d37, phone browser over the access point): heap min free fell to 1332 bytes, largest block 25588 with Wi-Fi on; 'The step queue to the MCP23017 overflowed' 14 s after 'Control taken by browser session' (also seen 2026-12-05 00:32 during manual moves). Upload refusal comes from firmware/src/web_server.cpp (body buffer); 'Not enough memory to serve this request' from core/network/api.cpp. The browser manual-jog arrows are laid out wrongly on the phone.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Device log (95c4d37, phone browser over the access point): heap min free fell to 1332 bytes, largest block 25588 with Wi-Fi on; 'The step queue to the MCP23017 overflowed' 14 s after 'Control taken by browser session' (also seen 2026-12-05 00:32 during manual moves). Upload refusal comes from firmware/src/web_server.cpp (body buffer); 'Not enough memory to serve this request' from core/network/api.cpp. The browser manual-jog arrows are laid out wrongly on the phone.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000070
- Evidence: pending
