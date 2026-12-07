# VER-000147: what is here (WORK-000133, REQ-CHAT-20261206-014, third to fifth part)

The record of the final code of this request. VER-000146 holds the run on
the third part's code and the board logs of the first and second part
("fix1", "fix2"); its statement that the third part was not run on a board
was true when it was written and is superseded by the logs here.

Images: "fix3" the third part, "fix4" the fourth, "fix5" the fifth, which
is the code of this commit (`images-fix4-sha256.txt`, `images-fix5-sha256.txt`;
fix3's are with VER-000146). The board runs are the coordinator's, on the
owner's ESP32-2432S028R with the shipped libraries, 2026-12-07: headless
Chrome as the phone on the access point, the serial port read beside it.

## Host, on this commit's code

| File | What |
|---|---|
| `run-20261207T020919-1488734.json` | the t2 run's record: PASS; the unit, integration and image regression groups are CACHED from the run below |
| `earlier-run-20261207T020538-1477555.json` | the run before it on the same code: 283 unit, 99 integration, 4 image regression cases passed; BLOCKED because the simulator test binary was older than `ui/web/app.js` (rebuilt for the run above) |
| `browser-test.txt` | `node tests/web/e2e.mjs build/req018-debug/sketch-o-tron-sim`: among the rest, a list waits while a picture is being prepared, a command and the status do not |
| `image-exception-record-call.txt` | the third part's image has no `std::uncaught_exceptions` and no call for the exception record in `setup()`; the fourth part's images call `espMakeExceptionRecord()`, which calls `__cxa_get_globals` |

## Board: the third part (fix3), shipped libraries

| File | What |
|---|---|
| `board-2026-12-07-phoneflow-fix3-stock.log`, `-browser.log`, `-serial-browser.txt` | the full session: both pictures planned, nothing refused, 7,120 bytes free at the lowest; `tasks` at the start: "0 task(s) with thread-local values" |
| `board-2026-12-07-split-fix3-stock-after.log` | the Gallery steps after it: largest block 51,188 at the end |
| `board-2026-12-07-phoneflow-fix3-stock-2.log` to `-5.log`, `-serial-browser.txt` | four more sessions of the browser's part: both pictures planned each time; 3, 7, 2 and 9 received frames refused in the radio's driver; 4,312 to 4,752 bytes free at the lowest |
| `board-2026-12-07-phoneflow-fix3-stock-wide.log`, `-browser.log`, `-serial-browser.txt` | seven pictures in one session: five planned, Stone Bridge ended for want of memory, the next picture showed that message under its own name, the artwork list was refused during the conversion after it (the test's own mistake in that run is described in the audit) |
| `board-2026-12-07-page-fix3-stock.log`, `...-looks-fix3-stock.log`, `...-boot-fix3-stock.log` | the page server over two access point cycles; ten looks from the serial port; a start |

## Board: the fourth part (fix4), shipped libraries

| File | What |
|---|---|
| `board-2026-12-07-boot-fix4-stock.log` | a start: no warning about the exception record |
| `board-2026-12-07-phoneflow-fix4-stock.log`, `-browser.log`, `-serial-browser.txt` | `tasks` at the start: `loopTask` with one entry, key 1, marked as the task's exception record, value at 0x3ffb830c; after the browser a second entry with key 3. The session: both pictures planned, nine received frames refused, 3,736 bytes free at the lowest |
| `board-2026-12-07-split-fix4-stock-after.log` | the Gallery steps after it: largest block 51,188 at the end |

## Not here

No board run of the fifth part, and none of the third to fifth part with
the rebuilt libraries: the images are with the coordinator. The full serial
captures (`*-serial.txt`) and the `/diagnostics` documents stay in the
coordinator's `tmp/phonemem/` and `tmp/memtest/`.
