# VER-000143: what is here (WORK-000133, REQ-CHAT-20261206-014)

## Host, on the changed code

| File | What |
|---|---|
| `run-*.json` | the t2 run's record (`scripts/run_tests.py`) |
| `host-model-cases.txt` | `SOT_MEMLAB=1 SOT_MEMLAB_NOTES=1 build/req018-debug/sot_unit_tests memory_a_stored_picture_is_shown memory_the_pages_picture memory_svg_lines`: the three cases on the model of the device heap, run by run (free heap, largest block, refused allocations, the message) |
| `host-model-svg-whole-heap.txt` | the same SVG conversion three times in a row with the access point on and a whole heap, the card's mount at 18,656 bytes (shipped libraries) and at 2,780 (rebuilt), through the lab case |
| `phone-session-simulator.txt` | `node tests/web/phone_session.mjs --pictures Sketch-O-Tron http://127.0.0.1:18558` against a headless simulator: requests per path, most picture requests at once |

## Board, 2026-12-06, BEFORE this change (the cause, not the fix)

Read by the coordinator on the owner's ESP32-2432S028R; firmware f39efa7
built with the rebuilt libraries (`sdkall`) and feb4f0f with the shipped
ones (`stock`; f39efa7 plus the page server's listen fix).

| File | What |
|---|---|
| `board-2026-12-06-board-state-2026-12-06-2254.txt`, `...-board-state-2300-pinecone.txt` | the owner's board after the failures: 314 and 315 failed allocations, the last of 25,600 bytes, the heap map (largest block 30,708 of 83,748 free) |
| `board-2026-12-06-phoneflow-stock-feb4f0f.log`, `-browser.log`, `-diag-*.json` | one session of headless Chrome as the phone, shipped libraries: the heap before, during and after, `heapmap` block by block, the browser's requests and errors, `/diagnostics` |
| `board-2026-12-06-phoneflow-sdkall-f39efa7.log`, `-browser.log`, `-diag-*.json` | the same on the rebuilt libraries |
| `board-2026-12-06-split-stock-feb4f0f.log`, `...-split-sdkall-f39efa7.log`, `-diag-no-copy.json` | the touchscreen alone and `curl` as the phone: the heap stays whole; the Style screen's two refused 20,160-byte buffers |
| `board-2026-12-06-block3200-sdkall-f39efa7.txt` | the 3,200-byte block low in the heap, read word by word (the history list: made at the start, harmless) |

No board run on the changed firmware is recorded here: the two images
(shipped and rebuilt libraries) are with the coordinator.
