# Request: the MCP23017 has power - confirmed. The MCP23017 is held high. the motors appear

**Request ID:** REQ-CHAT-20261202-002
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-02T11:26:31-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> the MCP23017 has power - confirmed. The MCP23017 is held high. the motors appear to be locked - so there is a power to 1 or both phases

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Follow-up to REQ-CHAT-20261202-001: i2cscan finds no device on IO21/IO22 although the MCP23017 is powered and RESET is high; the A4988 drivers hold the motors although the firmware wrote nothing to the MCP23017 (ENABLE not held high by R3/R5). Add an on-board bus diagnostic (line pull-ups, held-low lines, 100 kHz scan, swapped SDA/SCL) to locate the fault; owner measures ENABLE/SDA/SCL.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-02T16:33:13.713708+00:00

> I turned off the 12 supply. enable was low for the motor I checked. It's active low - so that makes sense


## Follow-up Context

Follow-up to REQ-CHAT-20261202-001: i2cscan finds no device on IO21/IO22 although the MCP23017 is powered and RESET is high; the A4988 drivers hold the motors although the firmware wrote nothing to the MCP23017 (ENABLE not held high by R3/R5). Add an on-board bus diagnostic (line pull-ups, held-low lines, 100 kHz scan, swapped SDA/SCL) to locate the fault; owner measures ENABLE/SDA/SCL.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000048
- Evidence: pending
