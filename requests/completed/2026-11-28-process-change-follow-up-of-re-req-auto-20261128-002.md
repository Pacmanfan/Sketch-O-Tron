# Request: Process change, follow-up of REQ-CHAT-20261128-002 (ADR-000206, 'Conflict record

**Request ID:** REQ-AUTO-20261128-002
**Source:** automation
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-11-28T21:43:30-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Process change, follow-up of REQ-CHAT-20261128-002 (ADR-000206, 'Conflict recorded'): AGENTS.md, Repository Constraints, says 'No motor GPIO, driver chip or battery hardware is assigned or assumed anywhere'. The owner has since selected the motor electronics, and hardware/electrical/ documents their wiring and a GPIO plan (SOT-ELEC-001..007; SOT-PROD-003 amended: the software assumes none of it and the firmware assigns no motor pin until a motor-driver request implements and verifies it). Proposed AGENTS.md wording: 'The firmware assigns no motor GPIO and assumes no driver chip or battery hardware until a motor-driver request implements and verifies it; the selected electronics and their wiring plan are documented in hardware/electrical/ (ADR-000206).' Also update the message of the devsys.json invariant no-motor-gpio from 'until the hardware is selected' to 'until a motor-driver request implements it (SOT-ELEC-007)'. Both files are protected: human review required.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests FEATURE: request statement is framed as feature: implements, wiring)
  - evidence: 'Process change' [head]; 'AGENTS.md' [head]; 'AGENTS.md' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate process-change per classification; derive requirement and verify.
Conversational context: Follow-up of REQ-CHAT-20261128-002 (ADR-000206, section 'Conflict recorded'); protected files, needs human review.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-06T22:10:54.021892+00:00

> Owner, 2026-12-06, answering the coordinator's question on ADR-000222. Question: 'The agents' rule "no motor driver chip is assumed anywhere" is out of date since V3 drives the A4988 drivers through the MCP23017. ADR-000222 proposes: the CYD drives no STEP or DIR pin; V3's drivers are driven only by the MCP23017 backend behind the hardware layer; any other motor or battery hardware needs a request that builds and verifies it. Approve this wording for AGENTS.md and devsys.json?' Options offered: 'Approve as written (Recommended)' and 'Reject'. The owner chose: 'Approve as written (Recommended)'. The wording approved is exactly the AGENTS.md bullet and the devsys.json no-motor-gpio message in ADR-000222's 'Decision (proposed)' section; nothing else in either file is approved for change.



### Follow-up 2026-11-29T17:05:32.850908+00:00

> Follow-up from REQ-CHAT-20261129-002 (V3, ADR-000209): the owner's V3 decision has the firmware drive the A4988 drivers through the MCP23017 (only through core/hal/hal.h; the CYD assigns no STEP/DIR GPIO, so the no-motor-gpio invariant still holds and a missing chip reports the motors unavailable). The AGENTS.md sentence 'No motor GPIO, driver chip or battery hardware is assigned or assumed anywhere' now conflicts with implemented, owner-approved code (recorded in ADR-000209). The wording proposed here ('until a motor-driver request implements and verifies it') fits; suggested addition: 'V3 (hardware/electrical/v3/, ADR-000209): the drivers take every signal from an MCP23017; the CYD drives no STEP/DIR pin.' Human review still required.


## Follow-up Context

Follow-up of REQ-CHAT-20261128-002 (ADR-000206, section 'Conflict recorded'); protected files, needs human review.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000117
- Evidence: pending
