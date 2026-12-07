# ADR-000229: A stored picture is never needed whole outside a conversion; what a browser's session left in the heap is made at the start; failed allocations are kept, not only counted

**Status:** ACCEPTED
**Date:** 2026-12-06
**Type:** architecture (memory on the device: how the touchscreen, the gallery's copy, the SVG look, the browser API and the page ask for a stored picture; what stays in the heap between requests; diagnostics)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-STO-003, SOT-GAL-003, SOT-GAL-004, SOT-NET-004, SOT-DIAG-001
**Request:** REQ-CHAT-20261206-014

## Context

The owner joined a phone through the join code, used the page, and then could
not use a picture any more: "I keep getting errors on the web page about
memory. I'm loading the cat and getting a memory error", and a few minutes
later "pinecone doesn't work either". Firmware f39efa7, the shipped
libraries.

### What the board said (the coordinator's readings, `tmp/phonemem/`, copied to the evidence)

* The owner's board, 22:54 and 23:00 (`board-state-2026-12-06-2254.txt`,
  `board-state-2300-pinecone.txt`): Wi-Fi off again, 314 then 315 failed
  allocations, the last ones 25,600 bytes in the main loop's task
  (`Gallery::loadGray`, then `Library::loadImage` from
  `Application::startProcessing`); 83,748 bytes free, the largest block
  30,708. Free blocks of 2 KB and more: 30,788, 11,860, 8,284, 7,692, 6,964,
  4,864, 4,648. After a start the same region has one free block of 62,560.
* The touchscreen alone, or `curl` as the phone, never produced that state
  (`split-sdkall-f39efa7.log`, `split-stock-feb4f0f.log`). One session of a
  real browser did, on both library sets:
  * shipped libraries (`phoneflow-stock-feb4f0f.log`): within 3.5 s of the
    page opening 14,944 bytes free, largest block 4,852, lowest 5,088, 20
    failed allocations; two thumbnails and every `GET /artworks/{id}/image`
    answered 507; no conversion ran; afterwards the largest block was 28,660
    for the rest of the boot (83,760 free with the Wi-Fi off);
  * rebuilt libraries (`phoneflow-sdkall-f39efa7.log`): no refusal while the
    page opened (lowest 16,868), then `GET /artworks/{id}/image` 507 and
    "Processing failed: Not enough memory to process the image at this detail
    level" for the picture's SVG lines; afterwards the largest block 36,852.
* The blocks left in the middle of the main region after the session, read
  block by block (`heapmap 3ffe8a3c 96000` in `phoneflow-stock-feb4f0f.log`):
  one of 3,072 bytes filled with 0xFF at 3fff70f4, between the free 23.8 KB
  and 28.9 KB; an 8-byte block of zeros with a 12-byte `{1, pointer to it,
  0}`; two 24-byte blocks `abcd330e e66d1234 0005deec 0000000b`; and on the
  candidate two strings, 72 and 92 bytes ("...ot enough memory to pro",
  "Processing failed: Not e").

### What the code said

1. **A stored picture (160 x 160 at most, 25,600 bytes) was read whole into
   one block** in five places outside a conversion's own reading: the
   Gallery screen's large picture; the gallery's copy (a second block while
   the screen holds the first); the full mode's picture view; `GET
   /artworks/{id}/image`, which then made the encoding (12.9 KB) and a
   **copy** of the encoding (`binary()` took the string by reference and
   assigned it: 51.4 KB in three blocks); and the first preview of a
   picture's own SVG lines, on the main loop, with the memory card kept
   mounted. Every one mounts the card first, and with the shipped libraries
   the mount is one block of 18,656 bytes
   (`docs/audits/memory-pipeline-audit.md` 16.10).
2. **The thumbnail read last** (`Library::thumb_`, 3,072 bytes) was freed
   and made again by every `loadThumb`. The page's artwork list reads every
   thumbnail; the last one stayed wherever the heap had room at that
   moment. That is the 3,072-byte block.
3. **The conversion's message and the notice's text** were strings made at
   the moment of a failure: the 72 and 92-byte blocks.
4. The 8-byte block and its entry are a task's C++ exception record
   (`__cxa_get_globals`), made at that task's first exception; `setup()`
   already makes the main loop's (REQ-CHAT-20261205-017), so this one is
   another task's. The 24-byte blocks are the C library's `rand()` state,
   one per task at its first call.
5. **The page** asked for everything at once: a browser opens six
   connections; the artwork list's 32 thumbnails, the status socket and the
   lists were under way together, each answer held in memory until sent.
   The converter asked for the same picture three times for one "Convert",
   and the dashboard wrote a new `<img>` with every status.
6. The screens' picture buffer (20,160 bytes) was allocated without asking,
   again with every build of the screen while a conversion held the memory
   (two refusals in `split-stock-feb4f0f.log`).
7. The firmware kept only the number of failed allocations and the last one.

## Decision

1. **Outside a conversion's own reading, nothing reads a stored picture into
   a block of its size without asking what is free.**
   `readGrayFileFitting` (`core/storage/library.*`) opens the file (which
   mounts the card), then asks its caller for the room, and reads the
   picture whole when it fits and otherwise at the largest size of the same
   shape that does, a row at a time, the checksum verified. With room for
   less than 48 x 48 it refuses before anything is allocated. The room is
   `Application::pictureRoom()`: the largest free block less 1 KB, and not
   more than the free heap less 8 KB (16 KB while the Wi-Fi is on);
   unlimited where the platform reports no heap figures (simulator, tools:
   unchanged there).
   * The Gallery's large picture and the full mode's picture view are read
     that way and scaled to the same place; shown at less than half its size
     the screen says so.
   * `GET /artworks/{id}/image`: the picture takes two thirds of the room,
     its encoding the rest, and the encoding is moved into the answer, not
     copied. The answer may have fewer pixels (`docs/API.md`).
   * The gallery's copy is made file to file (`Library::addStoredPicture`),
     at most two files open, its files byte for byte the whole copy's.
   * A picture's own SVG lines: on the device the picture behind the lines
     is read by the conversion's task from the working copy, after the
     view's canvas has its room; the view is framed at the reduced width
     while the heap is under the low-memory threshold (the lines are planned
     in drawing units and do not depend on it).
   * The screens' picture buffer is asked for only where `pictureRoom()` has
     it.
2. **What is kept between requests has its room from the start and is
   written in place:** the thumbnail read last (one block made at
   `Library::init()`), the conversion's message and the notice's text
   (240 bytes each, a longer text is cut). A task's exception record and
   `rand()` state are made at its first call: the main loop's in `setup()`,
   the web server's task's at its first request.
3. **The page asks for the device's pictures one at a time** (`ui/web/app.js`:
   one queue for thumbnails, the converter's picture and the previews), none
   while the device prepares a picture, keeps the picture it shows, and
   writes the dashboard only when it changed.
4. **A request that still cannot be met says what the person can do** and is
   not tried again: at the touchscreen "Switch the Wi-Fi off, or the device
   off and on, then try again." (without Wi-Fi: "Switch the device off and
   on, then try again."), on the page "Try again in a moment. If it stays,
   switch the device off and on.", while a picture is being prepared "Wait
   until the picture being prepared is ready, then try again.". A
   conversion's task that cannot be started is reported as the lack of
   memory it is. An SVG conversion that runs out says "Not enough memory to
   plan this drawing." with the Wi-Fi named when it is on, instead of
   proposing a lower detail level it does not have; that holds for a
   refused allocation and for the planner's refusal to join the lines in
   the memory left (`isNoRoomToJoin`, `core/drawing/planner.*`), which is
   the same shortage and is reported as `out_of_memory` for these lines.
5. **Failed allocations are kept, not only counted**
   (`firmware/src/esp_platform.*`): totals by size class from the start, and
   the last twelve with the time, the size, the task, five return addresses
   above the allocator and the free heap; the largest free block is added at
   most once in 200 ms (it walks the heap) and never from an interrupt.
   Console `heap` (totals) and `heap fails`; `GET /diagnostics`
   `runtime.failed_allocations_by_size` and `failed_allocation_log`; and the
   main loop writes one log line (tag `memory`) for each burst: how many in
   how long, the largest kept one with its task and callers, the Wi-Fi's
   state, the stations joined and the page's sockets.

## What this does not do

* **A picture's own SVG lines with a phone joined, on the shipped
  libraries.** The SVG is read from the card while the path is planned, so
  the mount's 18,656 bytes are held for the whole conversion, beside the
  task's 12,288-byte stack and the radio. On the model of the device heap
  (whose card now stays mounted under an open file, as the device's does)
  that conversion with the access point on failed in two of three runs in
  a row on a whole heap and in every run on the heap of the board's browser
  run; in the owner's 23:00 heap, Wi-Fi off, its task cannot start (30,788 <
  18,656 + 12,288). It ends with the message of item 4 after at most one
  refused allocation. Copying the SVG to the internal store is not an option (the
  gallery's are up to 732 KB). Falling back to the on-device line drawing
  would work in memory but draws something else: the owner's decision, not
  made here.
* **The rebuilt libraries (ADR-000225)** make the mount one block of 2,780
  bytes. That is exactly what the SVG conversion lacks: on the model the same
  runs then pass. They do **not** cure the rest: the board's browser run on
  them failed too (the picture and its encoding in three blocks, the SVG
  look's picture on the main loop, the heap left in pieces), which is what
  items 1 to 3 change for either library set.
* It is not shown on a board yet that a browser's session now leaves the
  heap whole. Whose the two `rand()` blocks are is not known; that the
  exception record is the web server's task's is an estimate.
* A client other than the device's own page can still ask for many things at
  once.

## Consequences

* A picture on the touchscreen or on the page can have fewer pixels than its
  file when memory is short; the artwork, its copy and the drawing are never
  reduced by this. `GET /artworks/{id}/image` no longer promises the stored
  size.
* The view behind a picture's SVG lines is 112 pixels wide instead of 160
  whenever the device's free heap is under 110 KB at that moment, which with
  the shipped libraries is always.
* The page shows its thumbnails one after another.
* 3,072 bytes for the kept thumbnail and 480 for the two texts are held from
  the start (the thumbnail's block was held anyway from the first one read).
* `Application::startProcessing` answers `out_of_memory` (507) instead of
  `busy` when the task cannot start.
* The failed-allocation callback does more than count: a few words copied
  under a spin lock, and at most five heap walks a second while allocations
  fail.
* The heap model's memory card stays mounted while a file is open
  (`tests/unit/test_memory.cpp`): its SVG conversions have 22.8 KB less than
  before, as the board's have.

## Verification

Host: `storage_a_gray_file_is_read_to_fit_the_room_given_once_it_is_open`,
`storage_a_stored_picture_is_added_file_to_file_byte_for_byte`,
`storage_the_kept_thumbnail_is_one_block_made_at_the_start`,
`memory_a_stored_picture_is_shown_and_copied_on_the_heap_a_browser_session_left`
(the owner's 23:00 heap: the whole read fails as on the board, the fitted
one and the copy work with nothing refused),
`memory_the_pages_picture_is_answered_with_a_browser_joined`,
`memory_svg_lines_that_end_for_want_of_memory_say_what_to_do`,
`join_rule_a_refusal_for_want_of_memory_is_told_from_a_drawing_that_is_too_large`,
`api_artwork_picture_is_answered_to_fit_the_memory_and_says_what_to_do_without_it`,
`api_diagnostics_report_the_device_runtime_figures`,
`app_kept_texts_are_written_in_place_and_a_task_that_cannot_start_says_what_to_do`,
`tests/web/e2e.mjs` (one picture at a time). Board: `tests/web/phone_session.mjs`
with the console's `heap`, `heap fails` and `heapmap`, run by the
coordinator on both library sets (`evidence/`).
