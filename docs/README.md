# Sketch-O-Tron Documentation — Canonical Entry Point

This is the canonical documentation root. Read `AGENTS.md` first for the
operating constitution, then use this map:

```text
requests/                       human request intake
    |
docs/requirements/              normative behavior
docs/decisions/                 active architecture decisions
    |
work/                           active implementation records
    |
tests + evidence/               executable proof and verification records
    |
docs/architecture/              current system explanation
```

## Entry points

* `README.md` (repository root) — a short orientation for a first visit: what the system is, getting started, the panels. It points here; this file stays the canonical entry point (REQ-DEVOPS-011).
* `docs/requirements/README.md` and `docs/requirements/requirements.txt` —
  normative requirement owners and IDs. See `docs/requirements/development_operations.md` for lifecycle rules (REQ-DEVOPS-001..050).
* `docs/ARCHITECTURE.md` — current architecture and subsystem map of Sketch-O-Tron; `docs/architecture/README.md` indexes the product documents.
* `docs/requirements/sketch_o_tron.md` — the product requirements (SOT-*), traced to `docs/SOFTWARE_SPEC.md` and to the tests that verify them.
* `docs/requirements/sketch_o_tron_mechanical.md` — the requirements of the printable attachment (SOT-MECH-*), traced to `docs/PHYSICAL_DESIGN_SPEC.md` its revision `docs/PHYSICAL_DESIGN_SPEC_REV2.md` and the clamp addendum `docs/PHYSICAL_DESIGN_SPEC_CLAMP.md`, `docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP.md`, `docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md`; the CAD is in `hardware/cad/` (start with its `README.md`).
* `docs/PHYSICAL_DESIGN_SPEC_V2.md` — the owner's V2 mechanical redesign brief (SOT-MECH-011). V2 is a separate revision in `hardware/cad_v2/` beside the printed V1: start with its `README.md`, then `documentation/audit_v1_baseline.md` (the audit of the prototype) and `documentation/measurements_required.md` (what must be measured before any V2 part is designed). Nothing in V2 is printable yet.
* `docs/requirements/sketch_o_tron_electrical.md` — the electrical wiring reference (SOT-ELEC-*), traced to `docs/ELECTRICAL_WIRING_SPEC.md` (V1), `docs/ELECTRICAL_V2_SPEC.md` (V2) and `docs/ELECTRICAL_V3_SPEC.md` (V3). **Current: V3** — every STEP and DIR from the MCP23017, the CYD wired only at its connectors: `hardware/electrical/v3/` (start with its `README.md`: architecture, motion flow, register strategy, scheduling, timing, faults, wiring guide, hardware checklist; tables and the V1/V2/V3 comparison in `connections.md` and `pin_allocation.md`; ADR-000209). Kept for comparison: V1 (`hardware/electrical/`, ADR-000206) and V2 (`hardware/electrical/v2/`, ADR-000208, superseded). All share `hardware/electrical/wirelib.py`. The V3 motion output's software requirements are SOT-MOT-003..008 in `sketch_o_tron.md`; its timing results are in `docs/PERFORMANCE.md` (V3 motion output). The machine tests (aspect ratio, repeatability, speed; SOT-MOT-009) run with `firmware/machine_test.py` and are recorded in `docs/measurements/machine_tests.tsv`.
* `docs/build/index.html` — **the build guide**: bill of materials (with the parts an old 3D printer can supply), printing, assembly, wiring, first power-up and firmware, step by step with renders, exploded views, drawings, the wiring diagram and assembly animations (`docs/build/README.md`, SOT-MECH-009).
* `docs/manual/index.html` — **the user manual** (HTML, with screenshots and pictures of the device): fitting it to the Etch A Sketch, safety, setup, the simple mode, phone upload, every full-mode screen, the browser interface, machine setup and calibration, troubleshooting. Copied to the memory card it is served at `/manual/` (`docs/manual/README.md`, SOT-NET-005).
* `docs/site/` — the GitHub Pages landing page; `.github/workflows/pages.yml` publishes it with the manual and the build guide at https://pacmanfan.github.io/Sketch-O-Tron/ (`docs/site/README.md`).
* `docs/KIOSK.md` — how to use the touchscreen's simple mode (Picture, Style, Draw) and reach full mode. Its implementation specification is `docs/ux/KIOSK_UX_AUDIT_SPEC.md` (SOT-UI-010..016, ADR-000207). It reconciles the owner's texts `docs/KIOSK_UX_AUDIT_SPEC.md` and `docs/KIOSK_IMPLEMENTATION_PROMPT.md` with the audit `docs/ux/KIOSK_UX_AUDIT.md`, which is historical, as presented. The looks are validated in `docs/ux/looks/`.
* `docs/ART_GALLERY.md` — the built-in art gallery on the memory card: what is in it, building and copying it (`tools/gallery/build_gallery.py`), how the recommended looks and the difficulty are measured (`sot-art-lab`), the bundle format, and the line drawings of the owner's pictures made and measured on a PC (`tools/vectorize/`, its README: methods, measures, sources) (SOT-GAL-001..007, ADR-000212, ADR-000213; the owner's prompt `docs/ART_GALLERY_PROMPT.md`).
* `docs/GALLERY.md` — the project in pictures: CAD renderings of the attachment, touchscreen and browser screenshots (`docs/images/`).
* `docs/decisions/README.md` — active ADRs; historical records are under
  `docs/history/decisions/`.
* `CI_CD.md` — technical map of the development-control system as implemented (components, lifecycle, state, verification).
* `docs/process/configuration.md` — `devsys.json`: every project setting, bootstrapping a project (`scripts/devsys.py install / init / doctor`), architecture rules, record formats (ADR-000199).
* `docs/process/portability.md` — supported environment and the platform primitives (`scripts/devsys_platform.py`).
* `docs/process/engineering-rules.md` — practical workflow summary.
* `docs/process/state-model.md` — valid states/transitions (authoritative).
* `docs/process/autonomous-operating-model.md` — operating manual for the autonomous system.
* `docs/process/chat-intake.md` — chat → canonical request convergence.
* `docs/process/crash-investigation.md` — crash investigation workflow.
* `docs/process/build-contract.md` — canonical BUILD→TEST→VERIFICATION contract.
* `docs/process/recovery.md` — failure recovery; `docs/process/escalation.md` — human escalation; `docs/process/process-protection.md` — process protection.
* `docs/process/historical-id-collisions.md` — how an accepted historical id collision is declared and how `drift_detect` classifies a duplicate (ADR-000149).
* `docs/process/worker-orchestrator.md` — the **Worker Orchestrator**: workers that execute this system's requests unattended (one active request per worker, claims through the framework, gated completion, verified recovery), `scripts/devsys.py workers | queue | priority`, the Qt control panel `tools/worker-panel` (WORKER-001..013, `docs/requirements/worker_orchestration.md`, ADR-000200).
* `docs/process/agent-profiles.md` — the agent protocol workers speak, agent profiles per worker slot (`workers.profiles` / `workers.assign`), and the documented vendor-specific profiles (configuration only; adapters in `scripts/workers/profiles/`).
* `docs/process/agent-coordination.md` — **agent coordination**: the roster of agents with friendly names, the messages agents and the operator send each other (`scripts/msg.py`), the web control panel (`tools/panel/web_panel.py`) and the terminal dashboard (`tools/panel/dash.py`), shared across git worktrees; the station (`tools/panel/station.py`) that the first agent starts: push delivery through a local hub, panels that end with the last agent (COORD-001..012, `docs/requirements/agent_coordination.md`, ADR-000201, ADR-000202).
* `docs/history/worker-orchestrator-merge.md` — historical: how the former external orchestrator was imported (phase 1) and merged (phase 2).
* `docs/verification/tests.md` — canonical verification commands.
* `scripts/test_manifest.json` + `scripts/run_tests.py` — the registered test suites and the tiered, affected-test orchestrator (REQ-DEVOPS-046, ADR-000186).
* `docs/audits/current-state.md` — current risks, known gaps and architecture invariants.
* `docs/audits/memory-pipeline-audit.md` — memory and processing pipeline baseline (REQ-CHAT-20261205-018, Phase 1): what holds memory and when, measured peaks (host) and recorded board figures, known failure points, the target-board conflict, and the proposed phases 2–7. An audit and a plan, not a requirement.
* `docs/audits/line-drawing-on-device.md` — line drawing on the device, design stage (REQ-CHAT-20261205-017, ADR-000215). It reports what a prototype scored through the device's own pipeline measured on the 24 owner's pictures:
  * resolution;
  * fixed defaults against the PC's search;
  * input;
  * device substitutes;
  * routes and the paper they cross;
  * memory per stage and tier, Wi-Fi off and on, and flash.

  It also gives the chosen design (tone method from the 160 px canvas, tiled postman route, Lines as the default look) and the implementation plan. A design and a plan, not a requirement.
* `docs/audits/look-settings-evaluation.md` — the looks' values by simulation (REQ-CHAT-20261205-003): 50 pictures drawn in every look by the device's pipeline over seven rounds, each simulated drawing rated against its picture (structure, tone, gradation; the line drawing by accuracy) with its drawing time, conversion time and blank paper. It records:
  * what was already delivered (the F-1 Jet, the gallery's starters as default pictures, the line drawing's design search);
  * the winners applied to Pattern and Crosshatch, and why Lines is unchanged;
  * the values that scored higher but were not taken;
  * the best values per picture category;
  * ideas for better default pictures, for the owner to choose;
  * what to check on the board.

  An audit and a record, not a requirement.
* `docs/verification/architecture-audit.md` — the **architecture / conformance audit**: `./tools/audit [quick|standard|baseline]` measures the implementation against the canonical documents (reusing the existing check scripts and the test orchestrator), records PASS / DRIFT / UNKNOWN per documented rule with evidence under `.audit/runs/AUDIT-*/`, compares with the previous audit and writes a compact AI audit packet; read-only and advisory (ARCH-AUDIT-*, `docs/requirements/architecture_audit.md`, ADR-000195).
* `work/README.md` and `work/work.txt` — active work state.
* `evidence/README.md` and `evidence/evidence.txt` — durable verification proof.

PROJECT-SPECIFIC: add one entry per subsystem architecture document,
interface / file-format specification, user manual and developer guide.

## Current architecture location

Current architecture documents are under `docs/architecture/`. The repository
does not use parallel `desired/` and `actual/` trees. Historical migration
documents may mention those former paths; they are not current authority.

## Build/test

Build through the configured adapter (`python3 scripts/devsys.py build build`;
tree `paths.build_dir`, default `build/debug/`). Run the commands in
`docs/verification/tests.md` and record actual results in `evidence/`
(`scripts/evidence.py`). `python3 scripts/devsys.py status` shows what is
happening in the repository.
