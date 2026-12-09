# VER-000158: what is here (WORK-000143, REQ-AUTO-20261208-003: sdk_build leaves no image after a failed build)

Host only. No board, no serial port, no flash: every `upload` below is `--dry-run`.

| File | What |
|---|---|
| `run-20261208T230641-3857295.json` | the t2 run: PASS (static checks; `sot_firmware`: the tool tests and the firmware build). Started without `--build`: no CMake-built suite is in its plan |
| `unit-tests.txt` | `firmware/tests/test_sdk_build.py`, 61 cases by name, OK. New: `FailedBuild` (6), `Sources` (4), `BuildOutput` (4), and two in `Upload` |
| `0-the-failed-build-of-2026-12-08.txt` | what the terminal showed of the build this ticket is about: `[FAILED]` after 9 s and no cause. Its `build.log` was overwritten by the next build |
| `1-upload-image-of-before-the-change.txt` | the image built on 2026-12-08 22:04 in `out/worktree/all`: `upload --source worktree --dry-run` is refused, its record has no digest |
| `2-build-worktree.txt` | `build --source worktree --items accepted` with the changed tool: exit 0 (the settings table is left out) |
| `3-upload-as-built-changed-and-restored.txt` | `upload --source worktree --dry-run` three times: accepted as built; refused with one new file in `firmware/`; accepted with the file removed |
| `4-a-build-that-fails.txt`, `4-build-failed.log` | a real failed build: a commit object named by no branch (HEAD and one file that cannot compile), built into a folder into which an image of other sources had been copied by hand. The error lines as they came, `NO IMAGE:`, the folder afterwards (`build-failed.log` only), and `upload --dry-run` refused |
| `5-build-after-the-failure.txt` | the build of the working tree after it: exit 0 |

## Not shown by this record

Why the build of 2026-12-08 failed: it did not happen again. A failure
without an error line on the real PlatformIO (that output is tested with a
script in PlatformIO's place). `upload` writing to a board: its code is
unchanged and no board session was made.
