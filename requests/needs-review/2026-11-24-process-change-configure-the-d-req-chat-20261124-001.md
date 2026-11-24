# Request: Process change: configure the development-control system for the Sketch-O-Tron p

**Request ID:** REQ-CHAT-20261124-001
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** HIGH
**Created:** 2026-11-24T00:02:43-05:00
**Status:** needs-review
**Attachments:** - none

## Original User Statement

> Process change: configure the development-control system for the Sketch-O-Tron project. devsys.json: build system cmake (source dir ., build dir build/debug), project.source_roots (core, ui, firmware, simulator, tests), architecture invariants (the portable core has no ESP32/Arduino/LVGL include; the UI never generates motor steps), and the no-test patterns for documentation and hardware reference files. AGENTS.md: replace the <PROJECT> placeholders and fill the PROJECT-SPECIFIC sections (repository constraints, real test data, build and test runner flags, deployment/flashing, crash diagnostics, user documentation) for Sketch-O-Tron. Register the project test suites in scripts/test_manifest.json. Follows from REQ-CHAT-20261123-001 (the user asked to initialize the project and implement the V1 specification).

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: PROCESS-CHANGE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as process-change: AGENTS.md, Process change
  - evidence: 'Process change' [head]; 'AGENTS.md' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate process-change per classification; derive requirement and verify.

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
- Work: WORK-000002
- Evidence: pending
