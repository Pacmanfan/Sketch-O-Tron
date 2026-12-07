# WORK-000133: A stored picture is never needed whole on the main loop: the gallery's large picture, its copy and the SVG look work in a split heap

**Test-Run:** 20261207T000332-944209
**Status:** needs-review
**Type:** BUG
**Request:** requests/processing/2026-12-06-with-a-real-phone-joined-to-th-req-chat-20261206-014.md
**Requirements:** SOT-STO-003, SOT-GAL-003, SOT-GAL-004, SOT-DIAG-001
**Decision:** ADR-000229
**Evidence:** VER-000143

## Scope

A stored picture is never needed whole on the main loop: the gallery's large picture, its copy and the SVG look work in a split heap

The owner, with a phone joined through the join code: "I keep getting errors
on the web page about memory. I'm loading the cat and getting a memory
error", then "pinecone doesn't work either" (firmware f39efa7, shipped
libraries). Asked for: (a) the cause in the code with the sizes, (b) a way
to reproduce it without the owner's phone (a real browser, and a host model
case with the heap split as on the board), (c) the fix for the shipped
libraries, never by an allocation retried hundreds of times and with a
message that says what to do, and what the rebuilt libraries would and
would not change, (d) diagnostics that make the next board run decisive.

Cause (ADR-000229, `docs/audits/memory-pipeline-audit.md` 16.11): a
browser's session used the heap up while the page opened (shipped
libraries: 5 KB free, 20 refusals) and left blocks in the middle of it for
the rest of the boot (largest block 28.7 KB); and a stored picture was
asked for whole, 25.6 KB in one block, beside the card's 18.7 KB mount, in
five places.

## Implementation

- `core/storage/library.*`: `readGrayFileFitting` (the room asked once the
  file is open; whole or the same picture smaller; refusal under 48 x 48),
  `Library::loadImageFitting`, `Library::addStoredPicture` (the gallery's
  copy, file to file), the thumbnail read last in one block made at
  `init()` (`thumbPx_`, `keepThumb`, `thumbTo`). `core/image/image.h`:
  `PictureRoom`.
- `core/storage/gallery.*`: `loadPictureFitting`, `pictureFile`, `svgFile`,
  `store`.
- `core/application/app.*`: `pictureRoom()`, `memoryAdvice()`;
  `galleryCopy` without the picture in memory; a picture's SVG lines read
  the picture behind them in the conversion's task (canvas room first, the
  view at the reduced width under the low-memory threshold); the
  conversion's message and the notice written in place (`keepText`); a task
  that cannot start is `out_of_memory` with advice; an SVG conversion that
  runs out says so with advice, also where the planner could not join the
  lines in the memory left (`core/drawing/planner.*`: `isNoRoomToJoin`).
- `core/network/api.cpp`: `GET /artworks/{id}/image` read to fit, the
  encoding moved (`binary`), advice in the 507; `runtime`:
  `failed_allocations_by_size`, `failed_allocation_log`. `core/hal/hal.h`:
  `FailedAllocation`, `RuntimeDiagnostics::failedBySize`, `failed`.
- `ui/cyd/ui_kiosk.cpp`, `ui/cyd/ui_work.cpp`: the Gallery's large picture
  and the picture view read to fit, "Shown coarse" line, advice; the
  picture buffer asked for only where `pictureRoom()` has it.
- `ui/web/app.js`: pictures through one queue, one at a time, none while a
  picture is prepared; the converter's picture fetched once and kept, a
  refusal's text shown in its place; the dashboard written only when it
  changed.
- `firmware/src/esp_platform.*`: the failed-allocation ring and totals,
  `failuresAfter`, `allocFailureCount`. `firmware/src/main.cpp`: console
  `heap` totals, `heap fails`, the per-burst log line, `rand()` state made
  in `setup()`. `firmware/src/web_server.cpp`: the web server's task's
  exception record and `rand()` state made at its first request.

## Tests

- `tests/unit/test_storage.cpp`:
  `storage_a_gray_file_is_read_to_fit_the_room_given_once_it_is_open`,
  `storage_a_stored_picture_is_added_file_to_file_byte_for_byte`,
  `storage_the_kept_thumbnail_is_one_block_made_at_the_start`.
- `tests/unit/test_memory.cpp`: the model's card stays mounted under an open
  file; operations `whole`, `show`, `hide`, `copy`, `page:image`,
  `card:<bytes>`, refused allocations per run;
  `memory_a_stored_picture_is_shown_and_copied_on_the_heap_a_browser_session_left`
  (the owner's 23:00 heap),
  `memory_the_pages_picture_is_answered_with_a_browser_joined`,
  `memory_svg_lines_that_end_for_want_of_memory_say_what_to_do`,
  `memory_lab_runs_a_given_sequence_with_a_picture_that_has_lines`
  (`SOT_MEMLAB_PHONE`).
- `tests/unit/test_join_rule.cpp`:
  `join_rule_a_refusal_for_want_of_memory_is_told_from_a_drawing_that_is_too_large`.
- `tests/integration/test_api.cpp`:
  `api_artwork_picture_is_answered_to_fit_the_memory_and_says_what_to_do_without_it`,
  `api_diagnostics_report_the_device_runtime_figures` (the new fields).
- `tests/integration/test_app.cpp`:
  `app_kept_texts_are_written_in_place_and_a_task_that_cannot_start_says_what_to_do`.
- `tests/web/e2e.mjs`: pictures one at a time, a picture not asked for with
  every status. `tests/web/phone_session.mjs`: a phone's session in a real
  browser against the device or the simulator (the reproduction; made from
  the coordinator's `tmp/memtest/phonebrowser.mjs`).

## Regression impact and documentation

- A picture shown or served can have fewer pixels than its file when memory
  is short; `GET /artworks/{id}/image` no longer promises the stored size
  (`docs/API.md`). The view behind a picture's SVG lines is 112 px wide
  under the low-memory threshold. The page's thumbnails appear one after
  another. `startProcessing` answers `out_of_memory` instead of `busy` when
  its task cannot start. The heap model's SVG conversions hold the card's
  mount, as the board's do.
- Not fixed, stated in `docs/KNOWN_LIMITATIONS.md`: a picture's SVG lines
  with a phone joined on the shipped libraries (the mount is held for the
  whole conversion); that a session now leaves the heap whole is not shown
  on a board yet.
- Documentation: `docs/API.md`, `docs/BUILD_AND_TEST.md`,
  `docs/KNOWN_LIMITATIONS.md`, `docs/audits/memory-pipeline-audit.md` 16.11,
  `docs/requirements/sketch_o_tron.md` (SOT-STO-003, SOT-GAL-003,
  SOT-GAL-004, SOT-NET-004, SOT-DIAG-001), ADR-000229.

## Traceability

REQ-CHAT-20261206-014 -> SOT-STO-003, SOT-GAL-003, SOT-GAL-004, SOT-DIAG-001 -> WORK-000133 -> evidence (pending)

## Transitions

- 2026-12-07T04:13:37.431488+00:00 created in active by agent-dev-20261206185613-2a7eae
- 2026-12-07T05:13:33.314809+00:00 active -> needs-review by agent-dev-20261206185613-2a7eae: Verified on the host only (t2 run 20261207T000932-960375 PASS, VER-000143, gate PASS). To decide, by the coordinator on the board with the two images of this code (shipped and rebuilt libraries): (1) a browser session now leaves the heap whole (largest block after it near the start's, no lone 3,200 / 24 / 28 / 36-byte blocks above 3ffe8a3c); (2) no 507 on the page's pictures, one picture request at a time; (3) whose the two rand() blocks and the exception record were, if any remain. Owner's decision wanted: a picture's own SVG lines with a phone joined on the shipped libraries still end for want of memory about every second time (the card's 18.7 KB mount is held for the whole conversion), now with a message that says what to do: adopt the rebuilt libraries (ADR-000225), or fall back to the on-device line drawing with a note (it draws something else), or leave it.
