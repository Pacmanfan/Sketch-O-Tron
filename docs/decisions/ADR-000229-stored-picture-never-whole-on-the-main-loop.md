# ADR-000229: A stored picture is never needed whole outside a conversion; the page asks for one thing at a time; an SVG's lines are read and planned before its view is made; nothing a browser's session does stays in the heap or ends the firmware; failed allocations are kept, not only counted

**Status:** ACCEPTED
**Date:** 2026-12-06 (second part 2026-12-07, after the board's run of the first: marked "second part" below)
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
   another task's. (That reading was wrong, and the first and second part
   were built on it: the line in `setup()` made nothing, and the record was
   the main loop's own. See the fourth part.) The 24-byte blocks are the C
   library's `rand()` state,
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

### What the board said about the first part (2026-12-07, the coordinator's runs; `evidence/VER-000143/` and the second part's record)

The first part (items 1 to 5 below as first written) was run on the board
with a real browser, on both library sets.

* **Rebuilt libraries** (`phoneflow-fix1-all*.log`, two runs): the session
  works. No failed allocation, no 507, 32 of 32 thumbnails, both pictures'
  lines planned (11,760 and 8,195 movements), lowest free heap 13.5 and
  11.5 KB during the browser's session. Afterwards the largest block was 57,332 in one run
  and 73,716 in the other, against 77,812 at the start: one 24-byte block,
  `rand()`'s state of a second task, lay where the heap had room at that
  moment.
* **Shipped libraries** (`phoneflow-fix1-stock*.log`, `phoneflow-fix1b-stock-*.log`,
  eight runs): it does not. `GET /jobs` failed in every run (answered 507
  in five, the connection closed without an answer in three); the lowest
  free heap was 1,248 to 2,892 bytes; one to five allocations failed in
  each; both pictures' lines ended with "Not enough memory to load the
  image" every time; and in one run of eight, the first, the board
  restarted (no text of it was captured; the seven after it were listened
  to on the serial port all through and had none).
  * The failed allocations, decoded with the image's own ELF: 1,622 bytes in
    the Wi-Fi driver's `esf_buf_alloc_dynamic` from `ieee80211_output_do`
    (one block per frame under way) on the IP stack's and the web server's
    tasks; 2,308 bytes in the same for a received frame; and on the main
    loop 1,408 bytes in `Json::set` and 6,097 in the answer's
    `std::string::reserve`, both for `GET /jobs`; and 4,664 bytes on the
    web server's task for that answer's send buffer
    (`AsyncAbstractResponse::_ack`), after which the library closes the
    connection.
  * **The page opened with eight requests at once**: the device, the status,
    the profiles, the conversion's parameters, the jobs, the artworks, the
    history and the workspace. Only its pictures went through the queue of
    the first part. The device answers one at a time, but every answer
    stays in memory until it is sent, in the IP stack's and the driver's
    blocks.
  * **The conversion asked for the view first.** With the page open about 50
    KB were free; the conversion's task took 12,288 for its stack and the
    card's mount 18,656 (the SVG is open), which left 19,720 with no block
    over 13,812 ("The view behind the lines is made 112 px wide (free heap
    19720, largest block 13812)"). The view's canvas and picture were asked
    of that, the rule that leaves the Wi-Fi its share gave the picture no
    room, and the conversion ended for a picture that is only its "before"
    view.
  * **Two lone blocks after the session**: `rand()`'s state (36 bytes at
    3fff0574) and the 28-byte entry of the exception record that the first
    part made for the web server's task "at its first request" (3fff9778):
    by then the request's own blocks were in the heap, and the record lay
    behind them. The Picture screen's buffer was made again behind it and
    the largest block with the access point off was 30.7 to 40.9 KB in the
    seven runs without a restart, instead of 51.2 KB.
  * **The restart** was not explained by a captured text. What the code
    shows: a failed C++ allocation is an exception, and three places caught
    none: the status sent to the page four times a second and the console's
    commands on the main loop, and the request handlers on the web server's
    task, whose library allocates with plain `new`. With 2 KB free any of
    them ends the firmware.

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
     in drawing units and do not depend on it). When this happens is item 6.
   * The screens' picture buffer is asked for only where `pictureRoom()` has
     it.
2. **What is kept between requests has its room from the start and is
   written in place:** the thumbnail read last (one block made at
   `Library::init()`), the conversion's message and the notice's text
   (240 bytes each, a longer text is cut). The main loop's exception record
   is made in `setup()` (**fourth part:** by `espMakeExceptionRecord()`,
   a call the compiler keeps; the line that stood there before was left out
   by it).
   **Second part:** `rand()` has no state per task in this firmware
   (`firmware/src/task_state.cpp`: the firmware's own `rand()` and
   `srand()`, one state for all tasks, take the C library's place for every
   caller in the image; the callers are the TCP library on its own and on
   the IP stack's task, and the WebSocket's frame mask). Making the state
   early, task by task, cannot reach the IP stack's task. And nothing is
   made for the web server's task beforehand any more: without an exception
   on that task there is no record.
3. **The page asks the device for one thing at a time** (`ui/web/app.js`).
   First part: its pictures (one queue for thumbnails, the converter's
   picture and the previews), none while the device prepares a picture; it
   keeps the picture it shows and writes the dashboard only when it changed.
   **Second part: every request**, the pictures included, waits its turn in
   one line (`inTurn`); what the person asked for (anything that is not a
   GET) goes before what the page loads for itself; an answer that does not
   come in 30 s is given up so that the line cannot stand still.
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
   **Second part:** the SVG's message is now the end of a conversion that
   has given the planning everything there is (item 6), not of one that
   asked for its view first.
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
6. **Second part: a picture's own SVG lines are read and planned before
   anything of the view is in memory, and the card's buffers come back
   before the planning** (`core/application/pipeline.*`
   `PipelineInput::viewSource` and `vectorRead`, `Application::readViewPicture`).
   On the device, with a path wanted, the conversion's stages are "strokes",
   "plan", "estimate", "view":
   * the SVG is read into the strokes' scratch storage. Each stroke is moved
     into the drawing's frame in the reader's own buffer
     (`SvgReadOptions::onStroke` may change what it is given) and goes to
     the store from there; only a stroke that leaves the frame is cut into a
     second buffer. A stroke's record is written to the store as it is made
     (`StrokeStore::add`: the length counted first, then the head, then the
     payload in pieces), so the store's 2 KB write buffer never grows.
     Before, a shape of 500 points was held four times, 4 KB each in one
     block, and its record doubled the write buffer;
   * the SVG's stream is closed as soon as it has been read and the card is
     told to rest: with the shipped libraries the mount's 18,656 bytes are
     free again before the route is planned;
   * the view is made last, by item 1's rule, from what is free then. A view
     that has no room is left out, the note says "Memory is low: the picture
     behind the lines is not shown.", and the workspace has the path without
     a conversion picture (`has_conversion` false, `has_path` true: the state
     the previews' release already had). It is never a reason to end the
     conversion.
   The view alone (no path, the page's "Convert") does not open the SVG at
   all, so the card's buffers are not held for it.
   The simulator and the tools keep the usual order (the picture given
   first); the path is the same either way, to the point
   (`svg_pipeline_makes_the_view_last_when_asked_and_draws_the_same_path`).
7. **Second part: a failed allocation ends no task.** Each step of the main
   loop (the screen, the application's tick, the touchscreen's tick, the
   status for the page, the console) and each handler on the web server's
   task catches what it cannot get memory for: the step is cut short and
   counted (console `heap`: "main loop steps cut short for want of memory",
   and one serial line `memory: N step(s) cut short`), a request that
   cannot even be refused has its connection closed. The status for the
   page is not made at all while less than 10 KB are free: it costs about
   5 KB for a moment, four times a second, and the page shows the last one
   that long.

### What the board said about the second part (2026-12-07), and the third part

The coordinator ran the second part's images in the same session
(`phoneflow-fix2-stock*`, `phoneflow-fix2-all*`, with the evidence).

* **Rebuilt libraries:** clean. No failed allocation in the whole run, no
  507, both pictures planned (11,760 and 8,195 movements), lowest free heap
  25.9 KB while the page opened and 15.7 KB during a planning (first part:
  13.5 and 11.5 KB), and the heap whole afterwards: largest block 73,716
  with the access point off and 77,812 after the Gallery steps, the start's
  figure. No `rand()` block, no exception record.
* **Shipped libraries:** both pictures are planned from the page, with the
  movements of the rebuilt libraries, in 15.1 s and 10.9 s; the view is
  made 112 pixels wide from a picture read at 139 x 139; no restart; every
  `heap` ends with no step cut short. The pipeline's own lines give the
  decision's effect: "strokes: heap free 20268, largest block 9716", then
  "plan: heap free 47332, largest block 20468" once the card's buffers are
  back, "view: heap free 45436". Three things were not right:
  1. `GET /history` was refused (507) 2.6 s after the page opened, and the
     page showed it. The page's requests were in turn, but the thumbnails
     were in the same turn as its lists: the first thumbnail mounts the
     card (18.7 KB, held for seconds), and the next list had no block for
     its text (3,841 bytes refused with 4,256 free). Lowest free heap 3.2
     KB.
  2. The console's `api GET /diagnostics` was refused every time after the
     session, with the access point off and 81 KB free. The document was a
     tree, about 45 KB in small blocks before its text was begun, and the
     text then grew by doubling in what was left (refused: 3,841, 15,361
     and 7,681 bytes with 17 to 26 KB free in blocks of 3 to 4 KB). With
     the first part it was answered: the failed allocations' log had two to
     five entries then, and twelve now.
  3. The heap stayed in two parts after the session: largest block 36,852
     where a start has 51,188. One exception record (20 and 24 bytes) lay
     12.7 KB above the place of the Picture screen's buffer, which was then
     made behind it. It is not the web server's task's first request any
     more (item 2); whose it is, was not known then (the fourth part: the
     main loop's).
  Besides: twelve received frames were refused by the radio's driver (2,308
  bytes each) while the SVGs were read, ten of them in 2.2 s with the
  largest free block at 2,164 bytes; TCP sent them again and the page showed
  nothing. In that heap the SVG's reader asked for a new block of 4 KB for
  every shape.

**Third part** (same day):

8. **The thumbnails are the last in the page's line** (`inTurn(…, 'last')`):
   what the person asked for, then the page's own lists, then the
   thumbnails, so that no list is on its way when the card is mounted for
   them. **A 507 to a GET is asked again by the page**, after 0.8 s and
   after 1.6 s more, with the line standing still, and shown only then; a
   command is never sent twice. The device still retries nothing.
9. **`GET /diagnostics` and `GET /history` are written as text**
   (`JsonWriter`), their room counted and asked once. Where the largest
   free block does not hold the diagnostics, the oldest log entries are left
   out and counted (`log_left_out`); the run-time figures with the failed
   allocations' log are always in it. What the device says about its memory
   is needed most when memory is short.
10. **The SVG reader keeps one buffer for the points of every shape**
    (`recycle()` in `core/drawing/svg.cpp`: the largest so far), so the heap
    is asked for it once and not for every shape, between which the radio
    could take the block.
11. **The console's `tasks` names the tasks that have thread-local
    values**, with the address of their list's first entry: a lone
    exception record in a heap map can be given its task (the third thing
    above). Nothing is changed for it yet.

### What the board said about the third part (2026-12-07), and the fourth and fifth part

The coordinator ran the third part's image for the shipped libraries
(`phoneflow-fix3-stock*`, with the evidence): one full session, four of
the browser's part alone with the same two pictures, and one with seven
pictures one after another.

* **Shipped libraries, the third part, the two pictures in five sessions:**
  no request refused, not even one the page asked again; no notice; 32 of
  32 thumbnails; both pictures planned every time (11,760 and 8,195
  movements, in 15.1 to 16.8 s and 10.6 to 11.5 s); no step cut short; no
  restart. `GET /diagnostics` was answered in all three places of the full
  session (6.9 to 9.1 KB of text, no log entry left out).
* **The page's opening** left 7.1 to 10.2 KB free at the lowest (second
  part 3.2 KB and a refused list; first part 1.2 to 2.9 KB).
* **The reading of an SVG is now the tightest moment, and not better than
  in the second part:** the lowest free heap there was 10.3 KB in the first
  session and 4.3 to 4.8 KB in the other four (second part 4.5 and
  4.6 KB), and the radio's driver was refused received frames of 2,308
  bytes in four of the five sessions (0, 3, 7, 2 and 9; second part 12).
  Nothing else was refused. TCP sent the frames again and the page showed
  nothing. The reader's one buffer (item 10) did not change that figure.
* **Seven pictures in one session** (the rebuilt libraries planned all
  seven with nothing refused, second part's image): five planned, the first
  a phone's photo read at 66 x 66 with its note. The sixth, the gallery's
  Stone Bridge, ended after 5 s with item 4's message: the reader's buffer
  of 4,096 bytes was refused with 7.4 KB free in blocks of 4 KB at most,
  after 18 refused frames in that session. That is the shipped libraries'
  limit, and the message is the one meant for it. Two things in that
  session were wrong and are the fifth part:
  1. The next picture chosen showed Stone Bridge's message under its own
     name before anything was asked of it: the last conversion's result was
     kept until the next conversion started, whatever picture the workspace
     held by then.
  2. The artwork list asked for while the next conversion ran was refused
     three times (10,257 bytes with 14.8 KB free in blocks of 8.7 KB at
     most) and the page showed "Not enough memory to serve this request",
     though nothing was wrong; the lowest free heap of that session, 1.1
     KB, was reached then.
* **The heap afterwards:** largest block 42,996, 38,900, 51,188, 34,804
  and 38,900 with the access point just off; in the full session 51,188,
  the start's figure, after the Gallery steps. The full session's map shows why: the
  Picture screen's buffer was made 9 KB above its usual place, where
  something of the access point was still held; the next time the screen
  was made the buffer lay at its place. The rebuilt libraries show the same
  (73,716, then 77,812). There was no exception record in the map.
* **Whose the second part's record was.** `tasks` at the start: "0 task(s)
  with thread-local values". So the main loop had no exception record,
  though `setup()` had held `(void)std::uncaught_exceptions();` for it since
  REQ-CHAT-20261205-017. The image shows why: `std::uncaught_exceptions` is
  not in it, and `setup()` goes from its first call straight to the serial
  port's. The library declares that function free of side effects
  (`__attribute__((__pure__))`), and the compiler leaves out a call whose
  result is not used. After the browser the main loop's task and the radio's
  event task each had a thread-local list (the radio's goes with its task
  when the access point is switched off), the web server's task none. In
  the second part's map the 8-byte record and its entry lie next to each
  other with no list head between them, as they do for a task that already
  had a list: the record was the main loop's, made at its first exception,
  which was the refused `GET /history` 2.6 s after the page opened. The
  third part's run had no refused allocation, so no exception and no
  record: its heap was whole because nothing was refused, not because the
  record had a place.

**Fourth part** (same day):

12. **The main loop's exception record is made in `setup()` by a call the
    compiler keeps** (`espMakeExceptionRecord()` in
    `firmware/src/esp_platform.cpp`: `__cxa_get_globals()` with its result
    used, then a look at the task's thread-local list for the entry that
    holds it). If the task has no such entry afterwards the start says
    "WARNING: the main loop's exception record was not made at the start"
    on the serial port.
13. **`tasks` lists every thread-local entry** of a task with its key and
    its value's address, and marks the one that is the task's exception
    record: at the start it must show the main loop's task with one, and
    nothing else.

The board with the fourth part's image and the shipped libraries (one
round, `phoneflow-fix4-stock*`): right after the start "task loopTask
thread-local values: list at 0x3ffb8324, first entry at 0x3ffb8338 / entry
at 0x3ffb8338: key 1, value at 0x3ffb830c (the task's exception record) /
1 task(s) with thread-local values", and no warning in the start's text.
The record lies in the heap's lowest region, far from the Picture screen's
buffer. After the browser the main loop's task had a second entry (key 3)
and the radio's event task one with the same key, the IP stack's value for
each task by all appearance; neither is an exception record. That round's
session: both pictures planned, nine received frames refused, 3.7 KB free
at the lowest while an SVG was read; largest block 34,804 with the access
point just off and 51,188 after the Gallery steps.

**Fifth part** (same day):

14. **A conversion's result belongs to the workspace it was made in.**
    `resetWorkspace()` clears it with the note: choosing another picture,
    deleting the chosen one, loading a job and the factory reset no longer
    show the last failure. The same picture chosen again keeps it.
15. **While the device prepares a picture the page loads nothing for
    itself:** not only its pictures (first part) but every GET, from the
    moment the conversion is accepted and for as long as the status says
    `processing`. What the person asks for is sent all the same, and so is
    `GET /status`, by which the page learns that the picture is done when
    its WebSocket is down. A list is a tree before it is text; what it
    takes before it is refused is taken from the conversion.

## What this does not do

* **The fifth part is not shown on a board,** the fourth part's record only
  at one start with the shipped libraries (a session in which the main loop
  is refused an allocation, where the difference would show in the heap
  map, did not happen again), and the third part only for the shipped
  libraries. The third part's host figures: the
  model's cases as before (the reader's buffer kept: lowest free heap 5.7 to
  5.9 KB on the cut heap, 4.3 KB as the first conversion of a start); the
  diagnostics of a full failed-allocation log and 40 log entries are 9.5 KB
  of text in one block of 11.3 KB, fit a largest block of 6 KB with log
  entries left out, and are still answered with 2 KB
  (`api_diagnostics_fit_the_largest_free_block_by_leaving_out_old_log_entries`);
  the page's order and its asking again in the browser test. The fourth
  part has no host test: the record is the device's run-time library's, and
  the check is the start's `tasks`. The fifth part's:
  `app_path_too_long_for_free_storage_is_refused_with_the_reason` (the
  failure is gone with another picture chosen) and the browser test (a list
  waits while the status says a picture is being prepared, a command and
  the status do not).
* **On the shipped libraries the reading of an SVG with the page open
  stays tight:** 4.3 to 4.8 KB free at the lowest in four of the third
  part's five sessions, with received frames refused by the radio's driver
  (2,308 bytes in one block each; TCP repeats them). Nothing of the
  application was refused there with the two test pictures, but there is
  no room to spare, and a larger drawing after several pictures in one
  session did end with item 4's message. The card's mount is 16 KB of it
  (below). The page's opening left 7.1 KB or more; the page's asking again
  is what keeps a refusal from the person's eyes if one still happens.
  Two things that might give room were not tried, each a trade that needs
  the board: no status for the page while a conversion runs with less than
  16 KB free (the progress then stands still while the SVG is read), and
  one file slot less on the card (below).
* **Other tasks' exception records** are made at their first exception as
  before: the web server's task has none until it catches one (none was
  caught in any run: its counter stayed 0), and nothing can be run on that
  task before its first request.
* **The Picture screen's buffer just after the access point is switched
  off** can lie above its usual place until the screen is made the next
  time (largest block 35 to 49 KB instead of 51 KB on the shipped
  libraries in that time). Left as it is.
* The model's figures for a picture's own SVG lines, for the record (the
  board has since planned both pictures on the shipped libraries):
  * with the access point on and the shipped libraries' mount, three times
    in a row on a whole heap: lowest free heap 28.0 to 29.6 KB, nothing
    refused (first part: 4.6 to 6.1 KB, two of three ended);
  * on a heap cut after the board's first figures with the page open
    (19,720 free, no block over 13,812, once the stack and the mount were
    taken): three of three planned, the view 112 pixels wide, nothing
    refused; as the first conversion of a start there the view is left out
    with its note. With 4 KB less (47 KB free, no block over 8 KB left) it
    ends with the message of item 4 after one refused allocation, the
    reader's buffer for a shape of 500 points (4,096 bytes).
* **The shipped libraries stay the tight case.** Their mount takes 18,656
  bytes while the SVG is read, the rebuilt libraries' 2,780 (ADR-000225):
  that is 16 KB at the conversion's tightest moment, and about 10 KB more
  heap at any time. With the rebuilt libraries the first part already
  passed the board's session twice; what the second part adds there is the
  heap left whole afterwards (no `rand()` block) and the margin. What the
  rebuilt libraries do **not** change: the page's eight requests at once,
  the lone blocks and the unguarded steps were the same on both.
* The planner holds a stroke it reads back twice (4 KB each for 500
  points) while the route is written. Left as it is: the card's buffers
  are free again by then, and the board had 45 KB free at that stage.
* One file slot less on the card (`SOT_SD_MAX_FILES` 3, each 4,136 bytes
  with the shipped libraries; the board's log shows two read streams open
  at most) would give the shipped libraries 4 KB more at that moment. Not
  done: it cannot be checked without the board, and a third file opened
  somewhere would then fail.
* Copying the SVG to the internal store is not an option (the gallery's are
  up to 732 KB). Falling back to the on-device line drawing would work in
  memory but draws something else: the owner's decision, not made here.
* The restart seen once in eight runs of the first part is not reproduced
  and its text was not captured. Item 7 removes the three places the code
  shows; a failed allocation inside the web server's library on its own
  task, outside the handlers (a new connection), is not caught by it, and
  neither is one for the exception itself when nothing at all is free.
  Item 3 is what keeps the heap away from there.
* `GET /jobs`, `GET /artworks` and the other lists are still made as
  trees and one string each (about 320 bytes a job); only the history and
  the diagnostics were changed, the two the board refused.
* The start takes 6.3 to 7.6 s to "Ready" on this board, by its logs of
  this and earlier firmware (the card's step 3.3 to 4.0 s, the screens' 2.1
  to 2.7 s); no step of this decision was found in the difference, and none
  was measured apart. `devtool.py boot` waits 8 s and can miss `ready:`.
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
* Second part: on the device a conversion of a picture's own SVG lines
  shows no "before" picture until it has ended, and may end without one
  (the note says so); its progress stands still on the page while less than
  10 KB are free.
* Second part: the page loads its lists one after another when it opens
  (19 requests in the simulator's session, never two at once), and a click
  waits for the request under way, a second at most on the board's figures.
* Second part: `rand()` gives every task numbers from one sequence; a
  program that seeds it in one task and expects that task's own sequence
  would not get it. Nothing in the firmware does.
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

Second part, host:
`memory_svg_lines_are_planned_with_a_phones_page_open_on_the_shipped_libraries`,
`memory_svg_lines_that_end_for_want_of_memory_say_what_to_do` (the smaller
heap: the message with the shipped libraries' mount, the path without its
view and the note with the rebuilt libraries'),
`svg_pipeline_makes_the_view_last_when_asked_and_draws_the_same_path`,
`svg_a_stroke_may_be_changed_by_its_receiver`,
`stroke_ir_a_long_stroke_goes_to_storage_in_pieces_and_reads_back_the_same`,
`app_kept_texts_are_written_in_place_and_a_task_that_cannot_start_says_what_to_do`
(the drawing stands without the view; the view alone says what to do),
`tests/web/e2e.mjs` (one request to the device at a time, pictures
included), `firmware/tests/test_task_state.py` (the firmware's `rand()` asks
the heap for nothing), the image references unchanged
(`sot_image_regression`). Board: the coordinator's run of the second
images on both library sets (above).

Third part, host:
`api_diagnostics_fit_the_largest_free_block_by_leaving_out_old_log_entries`,
the diagnostics' other cases unchanged (they read the text through the
parser), `svg_reader_keeps_one_buffer_for_the_points_of_every_shape`,
`tests/web/e2e.mjs` (the line's order; a list refused once is asked again
and shown, refused three times its message is shown, a command is not sent
again). Board: the coordinator's sessions with the shipped libraries
(above).

Fourth part: no host test (the image's `setup()` read with `objdump`, with
the evidence). Board: `tasks` right after a start, shipped libraries
(above).

Fifth part, host:
`app_path_too_long_for_free_storage_is_refused_with_the_reason`,
`tests/web/e2e.mjs` (the page's own list waits while a picture is being
prepared). Board: not run.
