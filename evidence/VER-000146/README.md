# VER-000146: what is here (WORK-000133, REQ-CHAT-20261206-014, second and third part)

Three firmware images of this request were made, each for both library sets
(`images-fix1-sha256.txt`, `-fix2-`, `-fix3-`): "fix1" is commit 9e850c4
(the first part, VER-000143), "fix2" the second part, "fix3" the third,
which is the code of this commit. The board runs are the coordinator's, on
the owner's ESP32-2432S028R, 2026-12-07: headless Chrome as the phone on
the access point, the serial port read beside it.

## Host, on this commit's code

| File | What |
|---|---|
| `run-*.json` | the t2 run's record (`scripts/run_tests.py`) |
| `host-model-cases.txt` | `SOT_MEMLAB=1 SOT_MEMLAB_NOTES=1 build/req018-debug/sot_unit_tests memory_svg_lines`: a picture's own SVG lines on the model of the device heap, run by run: a whole heap, a heap cut after the board's figures with a phone's page open, the first conversion of a start on it, and one with 4 KB less |
| `host-model-svg-whole-heap.txt` | the same conversion three times in a row with the access point on, the card's mount at 18,656 bytes (shipped libraries) and at 2,780 (rebuilt) |
| `browser-test.txt` | `node tests/web/e2e.mjs build/req018-debug/sketch-o-tron-sim`: among the rest, never two requests to the device at once, the line's order, a list refused once asked again |

## Board: the first part (fix1), which did not pass on the shipped libraries

| File | What |
|---|---|
| `board-2026-12-07-phoneflow-fix1-stock.log` | shipped libraries, first session: `/jobs` 507, both pictures' lines refused, and the one restart (the figures after it are a new start's) |
| `board-2026-12-07-phoneflow-fix1-stock-b.log`, `...-fix1b-stock-1.log` to `-6.log` | seven more sessions, the serial port listened to all through from `fix1b` on (4 to 6 are the browser's part only): `/jobs` refused or its connection closed every time, lowest free heap 1,248 to 2,892 bytes, no restart |
| `board-2026-12-07-split-fix1-stock-after.log` | the touchscreen's steps after such a session |
| `board-2026-12-07-phoneflow-fix1-all.log`, `-all-b.log`, `...-split-fix1-all-after.log` | rebuilt libraries: two sessions without a failed allocation; the largest block afterwards 57,332 and 73,716 (one `rand()` block) |

## Board: the second part (fix2)

| File | What |
|---|---|
| `board-2026-12-07-phoneflow-fix2-stock.log`, `-browser.log`, `-serial-browser.txt` | shipped libraries: both pictures planned from the page (11,760 and 8,195 movements), no restart, no step cut short; `GET /history` refused once at 2.6 s (lowest free heap 3,244), `api GET /diagnostics` refused three times, largest block 36,852 afterwards. The serial text has the pipeline's stage lines (strokes 20,268 free, plan 47,332) |
| `board-2026-12-07-split-fix2-stock-after.log` | the heap map after it: the exception record at 3fff155c / 3fff1574 |
| `board-2026-12-07-phoneflow-fix2-all.log`, `-browser.log`, `-serial-browser.txt`, `...-split-fix2-all-after.log` | rebuilt libraries: no failed allocation, lowest free heap 25,908, the heap whole afterwards (73,716; 77,812 after the Gallery steps) |
| `board-2026-12-07-phoneflow-fix2-all-wide.log` | rebuilt libraries, seven pictures in one session, all planned, no failed allocation |
| `board-2026-12-07-boot-fix2-stock.log`, `-all.log` | a start of each |

## Not here

No board run of the third part (fix3) was known when this record was made:
those logs, and the fourth and fifth part, are with VER-000147
(`images-fix3-sha256.txt` names the third part's images). The full serial captures
(`*-serial.txt`, 120 to 165 KB each) and the `/diagnostics` documents stay
in the coordinator's `tmp/phonemem/` and `tmp/memtest/`.
