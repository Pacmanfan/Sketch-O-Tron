# ADR-000222: The repository constraint on motor hardware follows V3

**Status:** PROPOSED (needs the owner's review: protected artifacts)
**Date:** 2026-12-06
**Type:** process change (protected artifacts: `AGENTS.md`, `devsys.json`)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-PROD-003, SOT-HAL-001; `docs/requirements/sketch_o_tron_electrical.md` SOT-ELEC-007; `docs/requirements/development_operations.md` REQ-DEVOPS-023 (process protection)
**Request:** REQ-AUTO-20261128-002 (follow-up of REQ-CHAT-20261128-002, ADR-000206 "Conflict recorded"; follow-up of REQ-CHAT-20261129-002, ADR-000209 "Conflict recorded")
**Builds on:** ADR-000204 (repository constraints), ADR-000206 (motor electronics), ADR-000209 (V3)

## Context

`AGENTS.md`, Repository Constraints, says:

> **Hardware only through `core/hal/hal.h`.** No motor GPIO, driver chip or
> battery hardware is assigned or assumed anywhere; missing hardware reports
> itself as unavailable and is never given invented readings (SOT-PROD-003,
> SOT-HAL-001).

`devsys.json` holds the matching invariant:

```json
{"id": "no-motor-gpio", "kind": "forbid_pattern", "files": ["firmware/**"],
 "pattern": "(STEP|DIR|MOTOR|STEPPER)_?(PIN|GPIO)\\s+\\d",
 "message": "no motor GPIO is assigned until the hardware is selected (SOT-PROD-003)"}
```

Both were written before the owner chose the motor electronics. Since then:

* the owner chose the electronics, and `hardware/electrical/` documents their
  wiring (ADR-000206);
* the owner's V3 decision (ADR-000209, REQ-CHAT-20261129-002) has the
  A4988 drivers take every STEP, DIR and ENABLE signal from an MCP23017 on
  the CYD's I2C bus (IO21 SDA, IO22 SCL). The firmware drives them through
  the MCP23017 backend behind `core/hal/hal.h` when the "V3 hardware"
  machine profile is chosen;
* SOT-PROD-003 and SOT-ELEC-007 are amended to match. The board boots with
  "Motion initialized (driver: A4988 via MCP23017)", and the owner draws
  with it (`docs/PERFORMANCE.md`).

The sentence "no driver chip is assumed anywhere" is now false for
implemented, owner-approved code. ADR-000206 and ADR-000209 recorded the
conflict and left the wording to this request, because `AGENTS.md` and
`devsys.json` are protected (`docs/process/process-protection.md`).

The invariant itself still holds: the CYD assigns no STEP or DIR GPIO. Only
its message ("until the hardware is selected") is out of date.

## Decision (proposed)

1. **`AGENTS.md`, Repository Constraints**: the bullet becomes

   > * **Hardware only through `core/hal/hal.h`.** The CYD drives no STEP or
   >   DIR pin. In V3 (`hardware/electrical/v3/`, ADR-000209) the A4988
   >   drivers take every signal from an MCP23017 on the I2C bus, driven only
   >   by the motor backend behind `core/hal/hal.h` when the "V3 hardware"
   >   machine profile is chosen. Any other motor GPIO, driver chip or
   >   battery hardware is assigned or assumed only once a motor-driver
   >   request implements and verifies it. Missing hardware reports itself
   >   as unavailable and is never given invented readings (SOT-PROD-003,
   >   SOT-ELEC-007, SOT-HAL-001).

2. **`devsys.json`, invariant `no-motor-gpio`**: the pattern and the files
   are unchanged. The message becomes

   > the CYD assigns no motor GPIO: V3 drives the motors through the
   > MCP23017; any other motor pin needs a motor-driver request that
   > implements and verifies it (SOT-PROD-003, SOT-ELEC-007)

3. Nothing else changes: the other constraints, the rule `core-portable`,
   the step-generation rules (`ui-no-step-generation`,
   `api-no-step-generation`) and the requirements.

## Consequences

* The constraint agents read matches the code and the requirements again.
  It still forbids what it was meant to forbid: a STEP or DIR pin on the
  CYD, or a driver, battery or other hardware assumed without a request
  that implements and verifies it.
* The invariant checks the same thing as before (`scripts/invariant_check.py`
  passes on the current tree: the CYD assigns no motor GPIO). Only the
  message an agent sees changes.
* No code, test or requirement changes. SOT-PROD-003 and SOT-ELEC-007
  already say this.

## Process

* Process-change work record WORK-000117, `Type: process-change`, with this
  ADR as its decision.
* `AGENTS.md` and `devsys.json` are **not changed** until the owner approves
  the wording above. The request waits in needs-review.
* After approval, the agent that applies it:
  1. registers both files (`scripts/claim.py --own`);
  2. makes exactly the two edits above;
  3. runs `scripts/invariant_check.py --strict` and the t2 tier;
  4. sets this ADR to ACCEPTED;
  5. completes WORK-000117 through the gate.
* Rejected: the request's first wording without the V3 sentence. It is
  correct, but it leaves an agent to find out from ADR-000209 that a driver
  chip is now assumed.
* Rejected: removing the invariant. The CYD still must assign no STEP or
  DIR pin.
