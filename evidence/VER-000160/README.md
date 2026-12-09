# VER-000160: what is here (WORK-000144, REQ-AUTO-20261208-001: an answer the page cannot read)

| File | What |
|---|---|
| `run-20261208T232142-80748.json` | the t2 run, `--build --no-cache`: PASS (`sot_simulator/gui` 45, `sot_web/browser` 48, `sot_firmware/build`, the t0 checks) |
| `e2e-changed-page.txt` | the browser test by hand with the changed page: 48 PASS, 8 of them new |
| `e2e-page-of-before.txt` | the same test with the page of HEAD put in place for one run: it stops at the first new check with "TypeError: Cannot read properties of null (reading 'history')", the error the board's page showed for `artworks` |

The run before, `20261208T231827-3951506`, was BLOCKED: `sot_simulator_tests`
was called stale because `ui/web/app.js` was newer, and `--build` does not
relink it for a change of `ui/web/` (it compiles `ui/cyd/` only, and its tests
use a web root of their own). The binary was deleted, so that `--build` linked
it again. Filed as a follow-up of REQ-AUTO-20261208-004.

## Not shown by this record

A real answer cut short by the board (the cause on the device is read in the
web server library's code). That `/status` is not asked again on a lost
connection. Another browser than Chrome. The board runs the old page until it
is flashed with a build of this commit.
