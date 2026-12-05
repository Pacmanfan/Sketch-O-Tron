# WORK-000080: Memory and processing pipeline: Phase 1 forensic audit and baseline (no architectural change)

**Test-Run:** 20261205T135635-554372
**Test-Run:** 20261205T183746-1677888
**Status:** needs-review
**Type:** audit
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-PERF-001
**Evidence:** VER-000082, VER-000102

## Scope

Memory and processing pipeline: Phase 1 forensic audit and baseline (no architectural change)

## Implementation

- Phase 1 of the request only (forensic audit and baseline). No code, limit,
  requirement or ADR changed, as the request requires ("no major
  architectural changes until the baseline is established").
- `docs/audits/memory-pipeline-audit.md`: the audit. It covers:
  - the target-board conflict;
  - memory as built (static RAM, partitions, sdkconfig);
  - request items 1–22 mapped to the code (file:line at 673fa25);
  - allocation inventory: full images, growing containers, copies, stacks, tasks, filesystem buffers, queues;
  - known failure points A–J with their sources;
  - host measurements at the device limits, and recorded board figures;
  - fragmentation sources, algorithm characteristics, incremental opportunities and risks;
  - a sequenced plan for phases 2–7;
  - the owner's decisions;
  - pending hardware measurements with commands.

  Every finding is labelled verified (code / host / board, recorded),
  reported (REQ-016) or suspected.
- `docs/README.md`: a link to the audit.
- The audit was read and built in a separate detached worktree at 673fa25
  (`git worktree add --detach`, not `claim.py --create-worktree`, so that
  this request's commits stay on master in the main checkout).
  REQ-CHAT-20261205-016's SVG work was uncommitted in the main worktree
  during the audit, and was not built, touched or measured. It was
  committed afterwards as c9e093d. Its flash figure (2,056,512 B, 40,640 B
  left) is quoted as reported by that request.
- That commit, c9e093d, also took this request's one-line link in
  `docs/README.md`, a file both requests had registered as concurrent. The
  link points to the audit, which this request's own commit adds.
- The board was not used (no serial port, flash or devtool).

## Tests

- No tests added (no code changed). The baseline of the committed code was
  run: `python3 scripts/run_tests.py --tier t2 --all --jobs 6` in the
  worktree, run 20261205T135635-554372.
  - **Classification: EXPECTED / PRE-EXISTING.** Every product suite
    passes: sot_unit 159, sot_integration 67, sot_simulator 31,
    sot_image_regression 4, sot_web 18, sot_firmware/build, the electrical
    suites and the audits.
  - scripts/unit fails at HEAD, independent of this change:
    - `test_root_readme.test_it_exists_and_is_short`: README.md has 97 lines, more than 80, since c208062.
    - The `test_agent_coordination.WebPanel` event-stream timeout under load. Re-run alone: 5 tests OK. It is the known flake noted in VER-000062.
- Measurements, kept in VER-000082:
  - Host heap harness (`heap_baseline.cpp`; malloc and operator new counted): 68 pipeline runs per setting, plus 11 decode files.
  - `SOT_MEMLAB=1 sot_unit_tests memory_lab`.
  - `pio run -e cyd-i2c100` size and largest DRAM objects.
  - Target `sizeof` (`target_sizeof.cpp`).

## Regression impact and documentation

- Documentation only; no behaviour changes. `scripts/doc_integrity.py`
  PASS; `scripts/drift_detect.py` 0 FAIL (4 warnings, all pre-existing);
  `scripts/invariant_check.py` PASS.
- Discrepancies the audit found in current documents. None was changed
  here: they belong to the documents' owners, and several are being edited
  by REQ-016.
  - `docs/IMAGE_PROCESSING.md` and the CYD documents say 157/87 KB of heap; `docs/PERFORMANCE.md` says 178/108 KB (the two use different heap bases).
  - `docs/API.md` still mentions 128 px and 5000 path points.
  - `docs/KNOWN_LIMITATIONS.md` says 1.71 MB of firmware; the measured `firmware.bin` is 2,009,616 B.
  - `docs/PERFORMANCE.md` says incident C fell "to 1 KB", but its log's lowest is 7,284 B; and it says "15 of 51" failed in incident E, but the log lists 17.
  - The comment in `core/storage/filesystem.h:1-4` says a card filesystem "can be added later"; it exists.

## Escalation 2026-12-05

Phase 1 is delivered. Phases 2–7 need the owner. They are not started:

1. **Target board.** The request names the ESP32-2432S032C (GT911,
   ST7789). AGENTS.md and the code target the ESP32-2432S028R (ILI9341),
   env `cyd-i2c100`. On the 032C the V3 motor bus does not exist (IO21 is
   the touch interrupt). The memory work is the same on both boards.
   Recorded, not changed (audit §2.1, §13).
2. **Flash.** About 40,640 B of the app partition are left after REQ-016
   (reported by REQ-016: 2,056,512 of 2,097,152 B). The choice is between
   trimming and a larger app partition, which erases LittleFS and needs an
   ADR and a settings migration. This decision goes before code-heavy
   steps and REQ-017.
3. **Go-ahead for Phase 2** (diagnostics, then the decode budget and the
   upload single copy), and **board time** for the measurements in §6.5
   of the audit, after REQ-016's coordinated flash.
4. Whether stippling, tracing and ordering may change their drawings
   (reviewed references), or every step must be bit-identical.
5. Whether a streaming JPEG/PNG decoder may be added (ADR).

## Resolution 2026-12-05

The owner answered the five questions in the request's follow-up of
2026-12-05T19:23:

1. The board stays the ESP32-2432S028R (env `cyd-i2c100`). The request's
   ESP32-2432S032C is inaccurate. No target change.
2. Make room: a larger application partition, taken from LittleFS, is
   allowed ("Do what you need to do to make room and to optimize for
   memory"). The owner wants REQ-CHAT-20261205-017's line drawings and
   their algorithm on the board.
3. to 5. The audit's other recommendations are accepted: Phase 2 goes ahead
   in the order of §12.

Phase 1 is complete with this record. Phase 2 steps 2.0 to 2.4 each get
their own work record under the same request.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003, SOT-PERF-001 -> WORK-000080 -> VER-000082 -> docs/audits/memory-pipeline-audit.md

## Transitions

- 2026-12-05T18:49:07.807242+00:00 created in active by agent-dev-20261205134800-fc89ad
- 2026-12-05T19:10:28.283562+00:00 active -> needs-review by agent-dev-20261205134800-fc89ad: Phase 1 audit delivered (docs/audits/memory-pipeline-audit.md, VER-000082); phases 2-7 await the owner's decisions (target board, flash budget, go-ahead) and board time
- 2026-12-05T19:43:55.384364+00:00 needs-review -> active by agent-dev-20261205143528-44238c: Owner answered the audit's section 13 decisions (follow-up 2026-12-05T19:23): board stays ESP32-2432S028R (cyd-i2c100), other recommendations accepted, make room for REQ-017. Phase 1 is closed here; Phase 2 steps get their own work records.
- 2026-12-05T19:45:38.987474+00:00 active -> needs-review by agent-dev-20261205143528-44238c: Phase 1 delivered and its questions answered by the owner (see Resolution). It cannot pass the completion gate: its linked baseline run 20261205T135635-554372 (also linked from VER-000082) is FAIL only on pre-existing scripts/unit failures (README.md 97 > 80 lines; WebPanel flake). Closing it needs the owner's recorded waiver (--waive-gate); Phase 2 continues under new work records.
- 2026-12-05T23:42:09.615879+00:00 needs-review -> active by agent-dev-20261205143528-44238c: Coordinator asked to complete Phase 1 without a waiver now that the README test is fixed (a04ca89): new t2 evidence on the current HEAD
- 2026-12-05T23:42:22.710951+00:00 active -> needs-review by agent-dev-20261205143528-44238c: Re-verified on HEAD a04ca89 without a waiver: VER-000102, t2 run 20261205T183746-1677888 PASS (scripts/unit PASS; the WebPanel case of run 20261205T183110-1561712 is FLAKY, passed alone 3/3). Gate (evidence/gates/WORK-000080.json) still FAILs on one item only: the Phase 1 baseline run 20261205T135635-554372 (FAIL), linked from committed VER-000082 and this record's header; the gate fails on any linked FAIL run and has no supersede mechanism. Closing needs a decision I cannot take: the owner's recorded waiver, or an explicit decision to amend VER-000082's Test-Run link.
