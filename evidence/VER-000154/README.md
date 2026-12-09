# VER-000154: what is here (WORK-000128, REQ-CHAT-20261206-007, fourth part: the adoption)

The owner, 2026-12-08: "adopt". The set `all` is the device's
(`firmware/device_libraries.txt`). Everything here was run on the host; the
board was not contacted for this record.

| File | What |
|---|---|
| `run-20261208T220804-3578509.json` | the t2 run: PASS (static checks and `sot_firmware/build`: the tools' tests, then `pio run -e cyd`). It was started without `--build`: no CMake-built suite is in its plan |
| `firmware-tool-tests.txt` | `python3 -m unittest discover -s firmware/tests`: 84 cases, OK |
| `build-accepted-try1-failed.txt` | `sdk_build.py build --source worktree --items accepted`, first try: `pio run` exit 1 after 9 s, no error text (its build log was overwritten by the next try: 62 compile lines, then "FAILED"). Cause not found |
| `build-accepted-try2-verbose.txt`, `build-accepted-try3.txt` | the same command again, with and without `--verbose`: built, 2,226,336 bytes, every setting as wanted, the image names `all` |
| `upload-dry-run.txt` | `sdk_build.py upload --source worktree --dry-run`: without `--variant` it takes the accepted set; one file at 0x10000; the board is not asked |
| `library-check-on-the-boards-logs.txt` | `devtool.py`'s comparison, with the file as it is now, on the three start logs read from the board on 2026-12-08 for REQ-CHAT-20261206-013 |
| `board-2026-12-08-after-the-owners-drawing.log` | read from the board by the coordinator on 2026-12-08, 22.3 h after its start, after the owner's drawing of Elephant on the image e7822196... (libraries `all`): job-0053 completed, motion queue never below 26 of 32, no near-underrun, no failed allocation, lowest free heap 56,248 bytes |

## What the decision rests on, and what it does not

The owner's own drawing and the owner's phone tests ("phone tests went
well.", no log; that they ran on this image is an inference from what the
board held). Not on a scripted phone session with `all` of
REQ-CHAT-20261206-014's third to fifth part: those ran with the shipped
libraries only. The owner was not asked how the drawing looked.

## Not shown by this record

`build --items accepted` from a commit; the new image on the board (the
board runs e7822196..., whose code is older than the repository's head);
`AGENTS.md` "Deployment" (REQ-AUTO-20261208-002, not changed).
