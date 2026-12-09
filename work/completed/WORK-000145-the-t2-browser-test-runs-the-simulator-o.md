# WORK-000145: The t2 browser test runs the simulator of the run's build directory, and a page change does not make the simulator tests stale

**Test-Run:** 20261208T232615-173204
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-08-the-t2-browser-test-runs-the-s-req-auto-20261208-004.md
**Requirements:** REQ-DEVOPS-046
**Evidence:** VER-000161

## Scope

Two faults of the test registry `scripts/test_manifest.json`, both seen on 2026-12-08.

1. **The browser suite tested the shared tree.** `sot_web`'s command was
   `node tests/web/e2e.mjs build/debug/sketch-o-tron-sim`. A run with `--build-dir
   build/<name>-debug` (the per-request tree AGENTS.md recommends) built the request's code
   there and then tested `build/debug`'s simulator: run `20261208T214809-3465100` of
   REQ-CHAT-20261206-013 passed `sot_web` against a simulator of the day before that did not
   hold the change, and the agent had to run the browser test by hand on its own build.
2. **A change of the page alone made the simulator tests stale for good.** `sot_simulator`
   listed `ui/**` among its sources. `sot_simulator_tests` compiles `ui/cyd/` only and its
   tests serve a web root of their own, so `--build` never relinks it for a change of
   `ui/web/`: run `20261208T231827-3951506` of REQ-AUTO-20261208-001 was BLOCKED as STALE,
   and the binary had to be deleted to go on (follow-up appended to this request).

The runner already had what (1) needs: `env_from_build` in a suite sets an environment
variable to a file of the run's build directory. No suite used it.

Requirement: REQ-DEVOPS-046 (the registry and the tiered runner), linked and not changed:
its document is a protected artifact, and the rule needs no new wording there; it is stated
in the registry's own description and held by a test.

## Implementation

- `scripts/test_manifest.json`: `sot_web` runs `node tests/web/e2e.mjs` with
  `env_from_build: {"SOT_SIM": "sketch-o-tron-sim"}`; `sot_simulator`'s sources name
  `ui/cyd/**` instead of `ui/**`; the registry's description says what `env_from_build` is
  for and that no suite names a path under `build/debug/`.
- `tests/web/e2e.mjs`: the simulator is the argument, else `$SOT_SIM`, else
  `build/debug/sketch-o-tron-sim` (the command of `docs/BUILD_AND_TEST.md` still works);
  the first line of its output names the simulator it runs.
- `docs/BUILD_AND_TEST.md`: the browser test's row says what `run_tests.py` gives it.
- Not changed: `scripts/run_tests.py` (it had `env_from_build`), and the suites of the
  other build products: no other command suite names one.

## Tests

`scripts/tests/test_run_tests.py`, `ManifestTest`, two new cases:

- `test_a_command_suite_takes_build_products_from_the_runs_build_directory`: no suite's or
  group's command names a path under the configured build directory; `sot_web` has its
  `env_from_build`; `e2e.mjs` reads `$SOT_SIM`; `make_jobs` gives the job
  `<build-dir>/sketch-o-tron-sim` for another tree and for the default one, and the command
  `node tests/web/e2e.mjs`.
- `test_the_simulator_binary_is_not_stale_after_a_change_of_the_page_alone`: a change of
  `ui/web/app.js` matches the sources of `sot_web` and `sot_firmware` (which embeds the
  page) and not those of `sot_simulator`; one of `ui/cyd/` still does.

Both fail on the registry of HEAD (its command names `build/debug/`, its sources `ui/**`).

The run linked below used `--build --build-dir build/req004-debug`; its browser test names
the simulator it ran.

## Regression impact and documentation

- A run in the shared tree is unchanged: `SOT_SIM` is then `build/debug/sketch-o-tron-sim`.
- A run with its own tree now needs that tree's simulator; with `--build` it is built.
- A change of `ui/web/` alone no longer selects `sot_simulator/gui` (its tests do not read
  `ui/web/`); it still selects `sot_web` and `sot_firmware`.

## Traceability

REQ-AUTO-20261208-004 -> REQ-DEVOPS-046 -> WORK-000145 -> VER-000161

## Transitions

- 2026-12-09T04:25:10.131099+00:00 created in active by agent-dev-20261208201500-fe188f
- 2026-12-09T04:32:56.181278+00:00 active -> completed by agent-dev-20261208201500-fe188f
