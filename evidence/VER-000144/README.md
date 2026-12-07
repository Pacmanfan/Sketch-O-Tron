# VER-000144: what is here (WORK-000128, REQ-CHAT-20261206-007, third part)

The owner's decision on ADR-000225 item 5 (option A with its three
additions) and the additions as built. Host only: nothing here was run on
the board, and no image was written to it.

| File | What |
|---|---|
| `run-*.json` | the t2 run's record (`scripts/run_tests.py`; `sot_firmware/build` is `pio run -e cyd-i2c100` and the firmware tools' tests) |
| `firmware-tool-tests.txt` | `python3 -m unittest discover -s firmware/tests -v`: 82 cases; the new ones are `test_sdk_build.Libraries`, `.Image`, `.Upload` (24) and `test_devtool.Libraries` (5) |
| `sdk-stock.txt` | `python3 firmware/sdk_build.py stock --source worktree`: the image with the shipped libraries, its partition check and the libraries it names |
| `sdk-all.txt` | `python3 firmware/sdk_build.py build --items all --source worktree`: the candidate with all seven items, the same two checks, every setting as wanted |
| `upload-dry-all.txt`, `upload-dry-accepted.txt` | `python3 firmware/sdk_build.py upload --source worktree [--variant all] --dry-run`: the checks and the one command it would run; the board is not asked and nothing is written |

Not verified: `sdk_build.py upload` against a board (the busy check, the
write, the `ready:` line's `libraries <name>` afterwards) and
`devtool.py boot`'s comparison line on a real log. Both are the
coordinator's, at the next flash.
