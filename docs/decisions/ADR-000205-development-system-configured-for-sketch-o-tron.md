# ADR-000205: The development-control system is configured for Sketch-O-Tron

**Status:** ACCEPTED
**Date:** 2026-11-24
**Type:** process change (protected artifacts: `AGENTS.md`, `devsys.json`)
**Requirements:** `docs/requirements/development_operations.md` REQ-DEVOPS-047 (project configuration), REQ-DEVOPS-046 (tiered tests)
**Request:** REQ-CHAT-20261124-001 (follows from REQ-CHAT-20261123-001: the operator asked to initialize the project and to implement the V1 specification)
**Builds on:** ADR-000199, ADR-000204

## Context

The framework was installed into the Sketch-O-Tron repository with its
neutral template: `AGENTS.md` still carried `<PROJECT>` placeholders and
empty PROJECT-SPECIFIC sections, `devsys.json` named no build system, no
source roots and no architecture rules, and the test registry knew only the
framework's own suites. With the product implemented, the completion gate
needs a real build and real suites, and agents need the project's
constraints in the constitution.

## Decision

1. **`devsys.json`**: `project.name` Sketch-O-Tron; source roots `core`,
   `ui/cyd`, `firmware/src`, `simulator/src`; build adapter `cmake`
   (`build/debug`); test selection by globs; four architecture rules
   (`core-portable`, `ui-no-step-generation`, `api-no-step-generation`,
   `no-motor-gpio`); documentation, hardware reference files and examples
   need no test run.
2. **`AGENTS.md`**: the title and every PROJECT-SPECIFIC section are filled
   in for Sketch-O-Tron — authority of the product requirements and formats,
   repository constraints, test data, runner commands and the firmware build,
   deployment by flashing, crash diagnostics on the device, user
   documentation. No lifecycle, completion, traceability or verification
   rule of the framework is changed.
3. **`scripts/test_manifest.json`** registers `sot_unit` (t1),
   `sot_integration`, `sot_simulator`, `sot_image_regression` and `sot_web`
   (t2). The firmware build and the runs on the real board are not suites:
   they need the PlatformIO toolchain and the operator's hardware, and are
   recorded as evidence instead.

## Consequences

* `python3 scripts/devsys.py doctor` reports the build and rules as
  configured; `workers.agent.command` stays unset (no unattended workers are
  configured for this repository).
* Process-change work requires human review (`docs/process/process-protection.md`):
  the operator requested this work in the session that performed it; the
  request is left for their confirmation.
