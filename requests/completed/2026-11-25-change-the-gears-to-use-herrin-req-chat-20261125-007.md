# Request: Change the gears to use herringbone gears to help reduce backlash and to keep th

**Request ID:** REQ-CHAT-20261125-007
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-25T19:48:48-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Change the gears to use herringbone gears to help reduce backlash and to keep the knob gear level. Also - I printed the main frame body, and placed it over the knobs. I can center 1 knob, but the other knob is not centered. It is approximately 1.5mm closer toward the center than the outside. I would suggest reducing the length of the long axis of the body by approx 1.5 mm. It is every slightly too long - causing one of the knob gears to become tight and scraping the housing. Also - make the center circular hole around the knob gear slightly larger to allow more clearance. The knob gear broke off some of the inner 'nubs' that touch the knob because it was too tight. On the new knob herringbone gear - make these nubs more sturdy. Also - the mount points for the CYD need to allow for a insert for the 3mm screw, There is no allowance for that currently. generate new models and bring up example renderings

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: allow, need to, new models
  - evidence: 'allow' [head]; 'need to' [head]; 'allow' [head]; 'new models' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.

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
- Work: WORK-000020
- Evidence: pending
