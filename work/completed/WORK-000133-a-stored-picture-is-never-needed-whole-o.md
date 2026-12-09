# WORK-000133: A stored picture is never needed whole on the main loop: the gallery's large picture, its copy and the SVG look work in a split heap

**Test-Run:** 20261207T000332-944209
**Test-Run:** 20261207T020919-1488734
**Test-Run:** 20261207T013134-1374061
**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-06-with-a-real-phone-joined-to-th-req-chat-20261206-014.md
**Requirements:** SOT-STO-003, SOT-GAL-003, SOT-GAL-004, SOT-DIAG-001
**Decision:** ADR-000229
**Evidence:** VER-000143, VER-000146, VER-000147, VER-000152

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

## Second part (2026-12-07), after the board's run of the first

The coordinator ran the first part's two images with a real browser
(`evidence/VER-000143/` holds the logs of 2026-12-06; those of 2026-12-07
are with the second part's evidence). On the rebuilt libraries the session
passed twice (no failed allocation, both pictures' lines planned). On the
shipped libraries it did not, in eight sessions: `GET /jobs` failed every
time (507, or the connection closed), the lowest free heap was 1.2 to 2.9
KB, both pictures' lines ended with "Not enough memory to load the image",
and the board restarted once. Read from the logs with the image's ELF
(ADR-000229, "What the board said about the first part"): the page opened
with eight requests at once; the conversion asked for its view first, with
the card's mount and the task's stack already taken; one `rand()` state
and the exception record made "at the first request" lay in the middle of
the heap afterwards; and three places caught no failed C++ allocation.

Changed:

- `ui/web/app.js`: every request to the device waits its turn in one line
  (`inTurn`), pictures included, what the person asked for first; an
  answer that does not come in 30 s is given up.
- `core/application/pipeline.*`: `PipelineInput::viewSource`,
  `vectorRead`, `viewCtx`; `PipelineOutput::viewMissing`, `viewStatus`; a
  picture's own SVG lines with the view last (stages `strokes`, `plan`,
  `estimate`, `view`, `done`); each stroke moved into the drawing's frame
  in the reader's buffer. `core/drawing/svg.*`: `onStroke` takes the stroke
  to change. `core/drawing/stroke_store.*`: a record written in pieces, the
  write buffer never enlarged; `bufferCapacity()`.
- `core/application/app.*`: `readViewPicture`, `kNoViewNote`; on the
  device the SVG is opened only for a path, closed and the card told to
  rest once read, the view made last or left out with its note
  (`ProcessResult::viewMissing`, `has_conversion` false).
- `firmware/src/task_state.cpp` (new): the firmware's `rand()` and
  `srand()`, no state per task. `firmware/src/main.cpp`: no `rand()` state
  made in `setup()`; every step of the main loop guarded and counted
  (`heap`: "main loop steps cut short for want of memory"; serial line
  `memory: N step(s) cut short`). `firmware/src/web_server.*`: nothing made
  for the task beforehand; every handler guarded, a request that cannot be
  refused is closed; no status made under 10 KB free;
  `webServerCutShort()`.

Tests added or changed: `tests/unit/test_memory.cpp`
`memory_svg_lines_are_planned_with_a_phones_page_open_on_the_shipped_libraries`
(new), `memory_svg_lines_that_end_for_want_of_memory_say_what_to_do`
(rewritten: the smaller heap, and the rebuilt libraries' mount with the
view left out); `tests/unit/test_svg.cpp`
`svg_pipeline_makes_the_view_last_when_asked_and_draws_the_same_path`,
`svg_a_stroke_may_be_changed_by_its_receiver`;
`tests/unit/test_stroke_ir.cpp`
`stroke_ir_a_long_stroke_goes_to_storage_in_pieces_and_reads_back_the_same`;
`tests/integration/test_app.cpp`
`app_kept_texts_are_written_in_place_and_a_task_that_cannot_start_says_what_to_do`
(the drawing stands without its view; the view alone says what to do);
`tests/web/e2e.mjs` and `tests/web/phone_session.mjs` (never two requests
to the device at once); `firmware/tests/test_task_state.py` (new). The
image references are unchanged.

Regression impact: on the device a conversion of a picture's own SVG lines
shows no "before" picture until it ends and may end without one; the page
loads its lists one after another; `rand()` is one sequence for all tasks.
The simulator and the tools keep the usual order of the pipeline.

Not shown on a board: all of the second part. Its figures are the host
model's (a heap cut after two figures of the board's log: three of three
planned with 5.7 to 5.8 KB to spare; with 4 KB less the plain message) and
the simulator's. The two images of this code are with the coordinator
(`tmp/req014/images-fix2/`).

Documentation: ADR-000229 (second part), `docs/API.md`,
`docs/IMAGE_PROCESSING.md`, `docs/BUILD_AND_TEST.md`,
`docs/KNOWN_LIMITATIONS.md`, `docs/audits/memory-pipeline-audit.md` 16.11
(second part), `docs/requirements/sketch_o_tron.md` (SOT-STO-003,
SOT-NET-004, SOT-DIAG-001).

## Third part (2026-12-07), after the board's run of the second

The coordinator ran the second part's two images (logs with the evidence).
Rebuilt libraries: clean on every criterion (no failed allocation, lowest
free heap 25.9 KB while the page opened, the heap whole afterwards).
Shipped libraries: both pictures' lines planned from the page with the same
movements, no restart, no step cut short; but `GET /history` was refused
once while the page opened (lowest free heap 3.2 KB), the console's
`api GET /diagnostics` was refused every time after the session, and the
heap stayed in two parts (largest block 36.9 KB of 51.2 KB) behind one
exception record made by a task during the session.

Changed:

- `ui/web/app.js`: thumbnails last in the line (`inTurn(…, 'last')`); a 507
  to a GET asked again after 0.8 s and 1.6 s more, shown after the third.
- `core/network/api.*`: `diagnosticsText()`, `runtimeText()`,
  `runtimeRoom()`; the diagnostics and the history written with
  `JsonWriter`, their room asked once; `log_left_out`;
  `diagnosticsJson()` and `runtimeJson()` are the text parsed.
- `core/drawing/svg.cpp`: `recycle()`, one buffer for every shape.
- `firmware/src/esp_platform.*`: `espTaskLocalLists()`;
  `firmware/src/main.cpp`: `tasks` prints them.

Tests: `tests/integration/test_api.cpp`
`api_diagnostics_fit_the_largest_free_block_by_leaving_out_old_log_entries`;
`tests/unit/test_svg.cpp`
`svg_reader_keeps_one_buffer_for_the_points_of_every_shape`;
`tests/unit/test_memory.cpp`: the first conversion of a start on the
page-open heap added to
`memory_svg_lines_are_planned_with_a_phones_page_open_on_the_shipped_libraries`;
`tests/web/e2e.mjs`: the line's order, a list refused once asked again, a
command not.

Not fixed by it: the heap left in two parts on the shipped libraries (the
record's task was not known; `tasks` was there to find it); received
frames refused by the radio's driver while an SVG is read on the shipped
libraries.

## Fourth part (2026-12-07), after the board's run of the third

The coordinator ran the third part's image for the shipped libraries: one
full session and three of the browser's part alone (logs with the
evidence). In all four both pictures were planned from the page, no
request was refused and nothing was shown as an error; the diagnostics
were answered. The page's opening left 7.1 to 10.2 KB free. The reading of
an SVG is where the heap is lowest, 4.3 to 5.5 KB in three of the four
sessions, with two to seven received frames refused in the radio's driver:
no better than in the second part.

`tasks` at the start said "0 task(s) with thread-local values": the main
loop's exception record, which `setup()` was to make since
REQ-CHAT-20261205-017, was not there. The line for it
(`(void)std::uncaught_exceptions();`) is not in the image: the library
declares the function free of side effects and the compiler left the call
out. The record was therefore made at the main loop's first refused
allocation, which is the pair the second part's map showed above the
Picture screen's buffer's place.

Changed:

- `firmware/src/esp_platform.*`: `espMakeExceptionRecord()`
  (`__cxa_get_globals()` with its result used, then the task's list read
  for the entry that holds it); `espTaskLocalLists()` gives every entry
  with its key.
- `firmware/src/main.cpp`: `setup()` calls it first and says so on the
  serial port when nothing was made; `tasks` prints the entries.
- Documents that said the record was made at start-up corrected
  (`docs/PERFORMANCE.md`, ADR-000219, `docs/KNOWN_LIMITATIONS.md`, the
  audit).

No host test: the record is the device's run-time library's. Checked in
both images: `setup()` calls `sot::espMakeExceptionRecord()`, which calls
`__cxa_get_globals` (the third part's image has neither call).

The board with this image and the shipped libraries (the coordinator, one
round): `tasks` right after the start shows the main loop's task with its
exception record (key 1, value at 0x3ffb830c, the heap's lowest region), no
warning; the session as before (both pictures planned, nine received
frames refused, 3.7 KB free at the lowest).

## Fifth part (2026-12-07), after the board's long session on the third

Four more sessions of the two pictures (five in all: both planned every
time, nothing shown as an error; received frames refused in four of them,
4.3 to 4.8 KB free at the lowest while an SVG was read) and one of seven
pictures on the shipped libraries: five planned, the sixth (Stone Bridge)
ended with "Not enough memory to plan this drawing. ...", which is the
shipped libraries' limit. Two defects around it:

- The next picture chosen showed that message under its own name.
  `Application::resetWorkspace()` now clears the last conversion's result
  with the workspace (`core/application/app.cpp`).
- The artwork list, asked for while a conversion ran, was refused three
  times and shown as an error. The page now holds back everything it loads
  for itself while the device prepares a picture (`ui/web/app.js`:
  `preparing()`, `turn()`, `convert()`); commands and `GET /status` go.

Tests: `tests/integration/test_app.cpp`
`app_path_too_long_for_free_storage_is_refused_with_the_reason` (the
failure is the picture's: gone with another one chosen, on the device and
in `GET /workspace`, the kept text's room unchanged); `tests/web/e2e.mjs`
(a list waits while the status says "preparing", a command and the status
do not, the list goes when it says done).

## The fifth part on the board (2026-12-07) and the owner's phone (2026-12-08)

Recorded on 2026-12-08 from the coordinator's logs of 2026-12-07 (copied into the
evidence) and from the owner's statement. Nothing here was run again.

**Shipped libraries, the fifth part's image** (2,209,872 bytes, sha256 0c5a786a...; "ready:
free heap 135112, largest block 51188, ... libraries stock"):

- A session of two pictures with a browser joined (Cat, Pinecone): both planned from the
  page, no notice, no step failed; 64 requests, 63 answered, the one refusal the
  favicon's 404. Lowest free heap 4,496 bytes; 23 received frames refused in the radio's
  driver (2,308 bytes each). As in the fourth part.
- A session of seven pictures: four planned (one with the low-memory note); Elephant and
  Stone Bridge ended with "Not enough memory to plan this drawing. The Wi-Fi takes part of
  it: ...", the shipped libraries' limit. The picture chosen after each failure did not
  show that failure under its own name (the fifth part's first change). Lowest free heap
  2,172 bytes, 24 refused allocations.
- **One defect seen in it:** the artwork list was answered 507 once, outside a
  conversion; the page asked again and then showed "Cannot read properties of null
  (reading 'artworks')". The page treats an answer with a success status and no readable
  body as a result. Not fixed here: REQ-AUTO-20261208-001. (The same text stands in this
  request's file as a follow-up, appended there by mistake with `--follow-up`; the new
  ticket is where it is tracked.)
- The page server's starts and stops: no failed try; one start refused for a closed
  connection still on the port, dropped, then listening (REQ-CHAT-20261206-016).
- Pattern and Crosshatch on four pictures, access point off and on: all converted.

**Rebuilt libraries (`all`), the fifth part's image** (2,223,360 bytes, sha256
e7822196...): written and started ("ready: free heap 166144, largest block 77812, ...
libraries all"). No scripted session was run on it. It is the image the board has held
since 2026-12-07 11:24; on 2026-12-08 the board's application was read back and is
byte-identical to it.

**The owner's own phone** (open point 3 of the last transition). The owner, 2026-12-08:
"phone tests went well." There is no log of that session, and when it was held is not
known to the coordinator. It ran on what the board held at the time; on 2026-12-08 that
was the rebuilt-libraries image above (the coordinator's inference, not a record).

**What stays open, outside this work:**

- With the shipped libraries a larger drawing can still end for want of memory with a
  phone joined, and received frames are refused. The remedy is the rebuilt libraries: the
  owner's decision (REQ-CHAT-20261206-007, ADR-000225). `firmware/device_libraries.txt`
  still names `stock`; the board runs `all`.
- REQ-AUTO-20261208-001, above.
- The third to fifth part's scripted sessions were not run with the rebuilt libraries.

## Traceability

REQ-CHAT-20261206-014 -> SOT-STO-003, SOT-GAL-003, SOT-GAL-004, SOT-DIAG-001 -> WORK-000133 -> VER-000143, VER-000146, VER-000147, VER-000152

## Transitions

- 2026-12-07T04:13:37.431488+00:00 created in active by agent-dev-20261206185613-2a7eae
- 2026-12-07T05:13:33.314809+00:00 active -> needs-review by agent-dev-20261206185613-2a7eae: Verified on the host only (t2 run 20261207T000932-960375 PASS, VER-000143, gate PASS). To decide, by the coordinator on the board with the two images of this code (shipped and rebuilt libraries): (1) a browser session now leaves the heap whole (largest block after it near the start's, no lone 3,200 / 24 / 28 / 36-byte blocks above 3ffe8a3c); (2) no 507 on the page's pictures, one picture request at a time; (3) whose the two rand() blocks and the exception record were, if any remain. Owner's decision wanted: a picture's own SVG lines with a phone joined on the shipped libraries still end for want of memory about every second time (the card's 18.7 KB mount is held for the whole conversion), now with a message that says what to do: adopt the rebuilt libraries (ADR-000225), or fall back to the on-device line drawing with a note (it draws something else), or leave it.
- 2026-12-07T05:31:34.389391+00:00 needs-review -> active by agent-dev-20261206185613-2a7eae: The coordinator's board run of the first image on the shipped libraries does not pass (507 on the job list, the picture's lines refused for the view's sake, lowest free 1,816, one restart); second fix
- 2026-12-07T07:14:24.763838+00:00 active -> needs-review by agent-dev-20261206185613-2a7eae: Fixed on the host and, up to the fourth part, shown on the board with the shipped libraries: the two test pictures are planned from the page with a browser joined in 5 sessions of 5, nothing shown as an error, and the main loop's exception record is made at the start. Open for the owner and the board: (1) the fifth part (the last failure cleared with the workspace; the page's own requests held while a picture is prepared) is not run on the board, nor the third to fifth part with the rebuilt libraries; (2) with the shipped libraries 4 KB stay free while an SVG is read, the radio's driver is refused received frames in most sessions and a larger drawing can still end for want of memory after several pictures: the remedy is the rebuilt libraries, the owner's decision (REQ-CHAT-20261206-007, ADR-000225); (3) the owner's own phone has not been tried.
- 2026-12-09T02:39:49.482993+00:00 needs-review -> active by agent-dev-20261206185613-2a7eae: The owner's phone was the last open point: 'phone tests went well' (the owner, 2026-12-08). The fifth part's board run of 2026-12-07 is recorded with it; closing.
- 2026-12-09T02:40:23.004500+00:00 active -> completed by agent-dev-20261206185613-2a7eae
