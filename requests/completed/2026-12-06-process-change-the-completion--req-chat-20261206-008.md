# Request: Process change: the completion gate's rule about linked failed test runs. Owner,

**Request ID:** REQ-CHAT-20261206-008
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-12-06T19:18:30-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Process change: the completion gate's rule about linked failed test runs. Owner, 2026-12-06, answering the coordinator. The coordinator wrote: 'One decision: four old tickets can't close (V1 wiring diagram, dev setup, touch calibration, V3). Their tests pass today, but an old failed run stays linked to each and the gate counts it forever. Options: Change the gate rule so an old failed run stops counting once a later full run passes on the current code. This is my recommendation; an agent drafts the wording and you approve it, as with ADR-000222. Waive each ticket. Leave them open.' The owner answered: 'go ahead and change the gate rule'. Change scripts/completion_gate.py and its requirement so that a linked test run classified FAIL no longer fails the gate once a later request-scoped run of the same or a higher tier has passed on the request's current code; a failed run with no later pass still fails the gate, and a request whose code changed after its latest linked run still fails it. The tickets concerned: REQ-CHAT-20261128-002 (WORK-000035), REQ-CHAT-20261124-001 (WORK-000002), REQ-CHAT-20261124-005 (touch calibration) and REQ-CHAT-20261129-002 (WORK-000040). This is not a gate waiver for any of them.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests BUG: request statement is framed as bug: failed, is not, still fails)
  - evidence: 'Process change' [head]; 'completion gate' [head]; 'scripts/completion_gate.py' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: change the completion gate's rule about linked failed test runs, in two steps as with ADR-000222.

- Step 1 (2026-12-06, agent-dev-20261206191914-427fbe): ADR-000226 written as PROPOSED. It holds the rule in plain words, the requirement text (REQ-DEVOPS-009, REQ-DEVOPS-019), the `AGENTS.md` sentence and the code change. Nothing protected is edited. The change and its tests are prepared and run in the scratch area (`tmp/gate-rule/`). The request then waits in needs-review for the owner to approve, change or reject the wording.
- Step 2 (after the owner's answer is recorded in this file): apply exactly what was approved, run t2, complete WORK-000127 through the gate. Done 2026-12-06 by agent-dev-20261206225657-dc6526 after the owner's approval below ("approve ADR-000226 as written"): sections 5 to 8 of ADR-000226 applied, the gate one condition stricter than the ADR's appendix (a failed run whose record names no tier is not superseded; WORK-000127 says why), ADR-000226 ACCEPTED.
- Not part of this request: completing the four tickets named above. No gate waiver is used.

## Observed / Unknown

- Observed: see original statement above. The four linked failed runs were read from their run records on 2026-12-06 (ADR-000226, Context).
- Unknown at intake, decided in ADR-000226 for the owner's review: what "covers" means when the two runs select different suites; whether a crash follows the same rule; EMPTY and INTERRUPTED linked runs (left as they are).
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-07T03:56:19.941572+00:00

> OWNER DECISION 2026-12-06 (chat, verbatim): 'approve ADR-000226 as written'. The owner approves ADR-000226 exactly as proposed in commit 7dbee69, including its three choices: (1) the superseding run's fingerprint must cover every code file the failed run's covered; (2) a CRASH is superseded only if the code also changed; (3) EMPTY and INTERRUPTED runs are unchanged. Earlier the same day the owner had answered the question on the rule's wording with 'Approve as written (Recommended)' and said 'go ahead and change the gate rule'. Step 2 may now be done: apply tmp/gate-rule/gate-rule.patch and tmp/gate-rule/gate-rule-docs.patch and the requirements row in tmp/gate-rule/requirements-row.txt, set ADR-000226 to ACCEPTED with the owner's approval recorded, run the process tests, and complete the request through the gate. This approval covers the rule only; it is not a waiver for any request.


## Follow-up Context


## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: recorded above (Inferred Intent)
- Requirement: REQ-DEVOPS-019 and REQ-DEVOPS-009 (amended 2026-12-06 as ADR-000226 section 5 says); REQ-DEVOPS-046, REQ-DEVOPS-023
- Decision: ADR-000226 (ACCEPTED; the owner's approval of 2026-12-06 is the follow-up above)
- Work: WORK-000127
- Evidence: VER-000139 (t2 run 20261206T231555-402254)
