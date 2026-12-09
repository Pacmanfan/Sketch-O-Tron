# Sketch-O-Tron V1 — Known Limitations and Deferred Hardware Work

## Not verified

* **Touch accuracy and colours of the physical display.** The owner has
  seen the interface on the board; the touch calibration measured from the
  four corners has not been confirmed in use yet, and colours were not
  checked in detail (`docs/CYD_CONFIGURATION.md`).
* **The browser interface from a phone.** A computer joined the access point
  on 2026-12-05 and loaded the pages from the board. The owner then used the
  browser interface on the board from a phone; that found "not enough memory"
  errors, a failing photo upload and a motion fault after taking control,
  fixed in 7fa9040 (REQ-CHAT-20261205-005) and not tried from the phone since.
  On the phone the page first did not load at all; the likely cause is the
  phone sending requests over mobile data while joined to an access point
  without internet (diagnosed, not confirmed). The automated browser tests run
  against the simulator (headless Chrome).
* **The QR codes of the simple mode's phone screen, from the real display.**
  The Wi-Fi join code and the address code (SOT-UI-011) are checked on the
  simulator's pixels against their texts' encodings and decoded from its
  screenshots (`docs/ux/KIOSK_UX_AUDIT_SPEC.md` 6.2). On the board
  (2026-12-06, firmware 097e104 and 1f7d8ff, the PC's Wi-Fi as the phone,
  three joins and leaves each; `evidence/VER-000137/`): the board saw the
  station 0.2 to 0.3 s after it joined and its leaving after 0.2 to 1.5 s,
  and LVGL's pool went between the same two figures every time, 17,292
  bytes free with nobody joined and 17,488 with one station: the join code
  and the address code, 196 bytes apart, as on the simulator
  (`docs/PERFORMANCE.md`). That is the board's side only. Not yet done:
  anyone looking at the display while it changes, a phone's camera reading
  each code from it, and a phone joining from the join code (the PC joined
  by the network's name). The codes of names longer than 24 characters (a
  narrower quiet zone, or modules of 2 px for the longest) have not been
  read by a camera either. In the check on 1f7d8ff the page request after
  the join got no answer, where 097e104 answered it (200, 1,936 bytes): see
  the next item.
* **The page answering after the access point was switched off and on, on
  the board** (SOT-NET-006, REQ-CHAT-20261206-011, ADR-000228). In the full
  check round the address on the phone screen refused every connection,
  three times of three. The cause was found by reading the code and fits
  every log of those rounds: the web server is started with every access
  point, lwIP refuses to bind port 80 while a connection that the server
  closed first (a status socket's) is still in TIME-WAIT, two minutes, and
  the web server library returns from its start without a listener and
  without telling its caller (its `bind error` line goes to the serial
  port). One passing round is explained only by the closing handshake
  having gone the other way. The firmware now asks whether the port is
  listening, removes those connections when a start is refused, tries
  again while the access point is on, writes each step to the log, and
  shows no address while the page does not answer. On the host the logic
  above the sockets is tested
  (`listen_keeper_*`, `sim_*_shows_no_address_while_the_page_does_not_answer`).
  On the board (2026-12-06, the coordinator's `pagecheck.py` through the
  serial console with the PC's Wi-Fi as the phone, one run on each of two
  firmwares; `evidence/VER-000150/`) the refused bind and the removal that
  frees the port were seen for a connection made on purpose: a `GET /`
  whose socket the PC held open until the board had closed its side
  (after 0.2 s), then the access point off and, a few seconds later, on
  again. On a firmware
  without the change (f39efa7, built with the rebuilt libraries) the first
  page request was answered (200, 1,936 bytes), the second start printed
  the library's `begin(): bind error: -8` (lwIP's "address in use"), and
  the page request after it got no answer (`000`, 0 bytes, at once). On
  feb4f0f, with the change, the console's `web` showed `time-wait 1` on
  port 80 after the held request, the session ended with
  `page server closed (port 80: listen 0, open 0, time-wait 1 (4 s), bound 0; ...)`,
  the second start printed the same `bind error: -8` and then
  `page server: start refused (port 80: listen 0, open 0, time-wait 1 (12 s), bound 0; ...); 1 closed connection(s) dropped, listening`,
  `web` showed `listen 1` and `time-wait 0`, and the page answered (200,
  1,936 bytes, 0.05 s). The same sequence gave the same result on a later
  firmware on 2026-12-07
  (`evidence/VER-000147/board-2026-12-07-page-fix3-stock.log`).
  Not seen on the board: the full round in which the fault was first seen,
  which was not run again (that the connection left behind in it was a
  status socket's is still read from the code only: the check made its
  connection with a held `GET /`, and the one browser session on feb4f0f
  ended with `time-wait 0`); the retry of a start that cannot be cleared,
  which cannot be provoked once the removal works (host only); a screen
  without the address, the page having listened again at once (host
  only); a real phone; the main loop's stack while a refused start is
  logged (`tasks` in two other sessions on feb4f0f, neither with a refused
  start: 10,472 and 10,664 bytes of 16,384 never used); and what the
  change costs in heap over a round (the two runs differ in their
  libraries and in how long the board had been running).
* **The Jobs screen and the paged menus on the board** (SOT-UI-017,
  REQ-CRASH-20261206-002). The board restarted on the Jobs screen with 19
  saved jobs. The cause was found and the fix checked on a 32-bit host
  build with the device's pool, which gave the board's `lvmem` figures
  within 72 bytes before the fix and stopped in the board's call chain.
  The fixed firmware (1f7d8ff) ran on the board on 2026-12-06 with the
  same 19 jobs (`evidence/VER-000137/`): the Jobs screen opens without a
  restart, from the console (`screen 8`) and from the main screen's
  button; the pool has 16,008 to 16,016 bytes free on each of the six full
  pages (the host said 16,040) and 18,176 on the seventh with its one job;
  a job's menu leaves 13,532 and the delete question 13,888; Cancel goes
  back to the list and the 19 jobs are still there (`docs/PERFORMANCE.md`).
  The touches were sent with the console's `tap`, not made by a finger.
  Not yet done on the board: the conversion profile menu with many
  profiles, more than 19 jobs or a current job beside the list, and the
  time a screen takes to appear with the pool check before each widget.
* **The ST7789 build** (`cyd-st7789`) compiles but has not run on hardware.
  The ST7789 code path itself runs on the capacitive board.
* **Windows/macOS** builds of the simulator were not attempted.
* **The simple (kiosk) mode on the board.** It was checked through the
  serial console (`firmware/kiosk_check.py`, `docs/PERFORMANCE.md`): every
  screen, all looks, a drawing with simulated motors, the Wi-Fi switching
  and the unlock gear. Not yet tried:
  * presses by a finger (the console injects touches);
  * an upload from a phone since the upload fix (above).

  With a memory card mounted, conversions stay at 112 px after the access
  point has been on, until a restart. The simple mode's Style screen says
  so.
* **Simple-mode looks.** On some pictures a control's extremes change
  little; the cases are listed in `docs/ux/KIOSK_UX_AUDIT_SPEC.md` section 5:
  * since REQ-CHAT-20261205-017 only Lines, Pattern and Crosshatch are
    offered; the cases of the retired looks no longer apply.
* **The looks' measured values on the board and on real photographs**
  (REQ-CHAT-20261205-003, `docs/audits/look-settings-evaluation.md`).
  Pattern's and Crosshatch's values were chosen on simulated drawings: the
  device's pipeline on a computer, the stylus line rendered 0.4 mm wide.
  * Not yet drawn on the toy with them: whether level and upright hatching
    is cleaner there than the 45° hatching was, as expected of lines one knob
    draws.
  * Converted on the board with them (2026-12-06; firmware 097e104, 1f7d8ff
    and f39efa7; Cat, Pagoda, Celtic Knot and F-1 Jet in both looks with
    Wi-Fi off, then F-1 Jet in both with the access point on; the looks'
    values set through the board's API, not by touch;
    `evidence/VER-000137/`): all thirty conversions finished, without a
    restart or a failed allocation, with the same movements in each of the
    three runs. The plan stage took 0.4 to 2.2 s in Pattern and 0.6 to 4.9
    s in Crosshatch. The lowest free heap of a run was 16.0 KB with Wi-Fi
    off; with the access point on it was 14.7 KB on 097e104 and 7.1 KB on
    the two later firmwares (reached in Crosshatch there), a difference
    that has not been looked into.
  * The 50 pictures have no real photograph of a person or a scene beside the
    owner's Lone Tree: the ten photo-like pictures are generated. The measures
    are a measurement aid, not a model of what the eye prefers.
* **The position kept across a restart on the board** (SOT-POS-003,
  REQ-CHAT-20261205-022). Verified in the tests and the simulator (a power
  cut is the application going away without a shutdown); not yet on the
  board with the motors: set the origin, jog, switch off and on, Home, draw;
  and unplug during a move (the position must then be invalid). The
  microstep error at power-up (below) is not measured.
* **Shapes around the stylus on the board** (SOT-UI-005, ADR-000223,
  REQ-CHAT-20261203-002). Verified in the tests and the simulator, not yet
  with the motors. Not yet seen on paper:
  * whether the corners and the radius line drawn twice stay sharp;
  * whether the heart's tip comes out clean at the drawing speed.
* **Millimetre sizes are an estimate.** `mm_per_unit` (Settings, Machine)
  starts at 0.25, from the gears, not from a measurement. A shape asked for
  in millimetres is only as true as this value. Calibrate it with a 40 mm
  circle (`docs/manual/index.html` section 10, Scale). The owner's scripts
  used 0.2547, which is not measured either.
* **Simple-mode jobs** are tidied automatically (SOT-UI-016). When storage
  is full of protected drawings (full-mode ones, or those of favourite
  pictures), the simple mode says so and does not draw until some are
  deleted in full mode.
* **The conversion task's stack on the board** (ADR-000227,
  REQ-CHAT-20261206-009). Measured on 2026-12-06 with firmware f39efa7
  (`evidence/VER-000137/`): of the task's 12,288 bytes, 3,268 were never
  used at the lowest through ten Pattern and Crosshatch conversions
  (Crosshatch on Cat; 3,676 on Pagoda), where 1,484 and 1,500 were left
  before the change, and 6,564 after Pattern on Cat (5,244 before). That
  is 1,220 bytes above the floor of 2,048 (`docs/PERFORMANCE.md`, "The
  conversion task's stack"). What stays: what the file system takes below
  the path's writes cannot be measured on the host, and it differs by 400
  bytes between two pictures on one firmware, so the board's line
  `sot-process: stack never used` is the only measurement of the whole and
  is read again after a change under `core/` or in the platform's file
  system (ADR-000227, item 6). The run is one board and four pictures, and
  it has no Lines conversion.

## Limits of the ESP32-2432S028R (no PSRAM)

Measured figures are in `docs/PERFORMANCE.md`.

* Stored artwork is reduced to 160 pixels on the long side; conversions run
  at most 160 pixels wide, 112 while the free heap is low (in practice:
  while the Wi-Fi access point is on). Detail levels above 5 give no
  additional resolution on the device; the interface says so.
* The length of a drawing is not limited by a movement count. The planned
  path is written to a scratch file on the internal flash while it is
  generated (`/tmp/path.scratch`, removed at start-up and when the
  conversion is replaced), so what bounds it is free storage: the scratch
  file may use half of the free space (the saved job needs the other half),
  about 900 KB or 400,000 movements on an empty store. When storage is what
  runs out, the conversion is refused with a message that says so. The job
  format itself allows 4,000,000 points. With the 160-pixel working image the largest
  drawing measured on the board was 23,639 movements (a 48 KB job), far
  below what the internal flash holds.
* A conversion no longer depends on the strokes or the tour fitting in
  memory. Strokes are kept in scratch files (`/tmp/strokes-<n>.scratch`,
  145 KB for the densest built-in case); a set the planner may reorder is
  drawn as one route over its own lines, tile by tile (ordered in batches
  only with the "artistic" joins of the full interface, which are not
  routed); a connected path is ordered in bands of rows; all of these are
  sized from the memory that is free when they are needed (free heap minus
  a 20 KB reserve). Every
  algorithm and style at its densest settings converts on the board with
  the access point running (68 of 68, `docs/PERFORMANCE.md`). What memory
  still decides:
  * With Wi-Fi on the working image is 112 instead of 160 pixels wide (the
    images themselves must fit). The note on the conversion says so.
  * Stipple points stay in memory, about 20 bytes each: with little memory
    fewer points are placed than the density asks for, and the note says
    how many of how many (1,535 with Wi-Fi on in the measurement).
  * **The same picture and settings do not always give the same drawing on
    the device** (SOT-IMG-004, REQ-CHAT-20261206-015): the result is the
    same for the same working memory, and the working memory is the free
    heap of the moment. What never follows it: the converted picture (but
    for stipple points, above), Pattern and the other raster drawings
    entirely, the hatching lines of Crosshatch, the lines of an outline, the
    marks of a connected path, and Lines inside its tier (the tier is in
    the note). What follows it, without a note and without a bound: the
    route of Crosshatch's hatching, of outlines and of an SVG's shapes, that
    is the order and direction the lines are drawn in and the joins between
    them, and with it how much blank paper the joins cross. On the host,
    under the device's limits (Crosshatch, six pictures of 160 pixels,
    working memories from 6,144 bytes to unlimited): the same strokes in
    every case, the blank paper crossed 2.2 to 6.7 times as much at the
    most as at the least on five of the six (one picture: 120 units with
    unlimited memory and with 96,000 bytes, 241 with 48,000, 343 with
    24,576, 809 with 12,000, 491 with 6,144, in 15 to 50 bridges),
    movements -1 % to +21 %, length -3 % to +4 %, estimated time -2 % to
    +4 % against unlimited memory; more memory is not always less blank
    paper. The route joins the strokes tile by tile, and a tile that does
    not fit part by part: with smaller tiles and more parts it makes more
    crossings (the same strokes routed alone: 14 in one tile, 29 in the 22
    parts that 12,000 bytes give), between pieces that the rest of the
    drawing connects (below, "every extra part is another bridge"). Not
    measured on the board, where the working memory cannot be set; the
    board's two firmware images of `docs/audits/memory-pipeline-audit.md`
    16.10 differed in Crosshatch by -5 % to +4 % in movements and -1 % to
    +3 % in length with the same strokes. A
    connected path whose marks do not fit one band is another tour over
    the same marks (seen at 6,144 bytes only: 0.7 % shorter to 0.1 %
    longer). `docs/IMAGE_PROCESSING.md` section 11 has the table.
  * An outline (the Outline, Sketch and Outline + shading styles of the full
    interface) of more points than one stroke may hold (the working memory /
    96, within 64 to 4,096 points) comes in several strokes. They are the
    same line as with unlimited memory, point for point, and Sketch's
    roughened lines the same segments (REQ-CHAT-20261206-018, SOT-DRAW-001):
    no piece is dropped and no point moved any more. What still follows the
    memory is the number of strokes, and so the path: the planner takes the
    strokes as they come, in whatever order and direction its route gives
    them, and simplifies what it draws piece by piece. A chain that long is
    gone over in the mask instead of being held, which takes about twice the
    time of tracing the same chain held in memory (host figure: 0.8 ms
    against 0.4 ms for 4,600 pixels); the time on the board has not been
    measured.
  "Not enough memory for this conversion" remains as the answer to an
  allocation that fails all the same; it does not reset the device.
* A microSD card, when one is in the slot at start-up, holds the artwork
  and the jobs (`docs/CYD_CONFIGURATION.md`, "Memory card"). Limits of that:
  the card is only detected at start-up; content is not moved between card
  and internal flash; the scratch files of a conversion stay on the internal
  flash, so the length of a drawing is still bounded by the free internal
  flash (about 900 KB), not by the card; the card is mounted only while it is
  needed because a mounted card costs about 26 KB of heap; replacing a file
  on the card is not power-fail safe the way it is on the internal flash;
  image upload (64 KB) and job import (48 KB) limits do not grow with a card
  because uploads still arrive in memory. Not tried on the board: uploading through
  the browser with a card fitted, removing the card while running, a drawing
  run from a job on the card to its end. Tried: storing the samples,
  converting, saving jobs to the card, finding and validating them after a
  reset.
* The densest conversions take up to about 13 s on the device (a sketch at
  every setting's maximum, Wi-Fi off); strokes go through flash.
* A job file imported through the browser is limited to 48 KB, because an
  upload arrives in memory. Jobs made on the device can be larger and can be
  exported whole; such an export cannot be imported into a device again.
* Uploads are limited to 64 KB and 160 × 160 pixels, the size the device
  stores; the browser interface reduces larger pictures, as JPEG, before
  uploading. Until 2026-12-05 the limit was 320 × 240, which the device
  could not decode with Wi-Fi on ("not enough memory").
* A picture whose decode would not fit in the heap at that moment is refused
  before decoding, with what it needs and what is free (REQ-CHAT-20261205-018
  step 2.3): a 160 × 160 RGB PNG needs about 155 KB, an RGBA one about
  206 KB, an interlaced RGB one about 200 KB, a progressive JPEG about
  160 KB. The baseline JPEG the browser sends is decoded by TJpgDec in the
  picture and 5 KB (about 31 KB at 160 × 160, REQ-CHAT-20261205-017), so it
  fits with the access point on (free about 50 KB, largest block about
  26 KB on the board); a PNG or progressive JPEG sent by another client is
  still refused then. With a memory card the import goes through the
  internal store so that the picture and the card's buffers are never in
  memory together; since 2026-12-06 the browser's baseline JPEG is written
  there a band of rows at a time, never decoded whole (about 8 KB beside
  the upload). On the board (3d4bf56) the staged import still failed with
  the access point on, for 2,944 bytes (the thumbnail's intermediate copy,
  now gone); the band import has run on the host model only so far. The estimate is checked against real decodes on
  the host only; the 8 KB left free beside a decode has not yet been
  measured on the board.
* An SVG upload is sent as it is and is held to the same 64 KB (the body
  arrives in memory); the gallery's line drawings are up to about 370 KB and
  reach the device on the memory card instead. Streamed uploads would lift
  this (REQ-CHAT-20261205-018).
* The line drawing (the **Lines** look on a picture without an SVG,
  ADR-000215) takes its detail from the memory free when it starts: Tier 1
  needs 44 KB of work memory (free heap less 20 KB), Tier 5 7 KB. With the
  access point on it is drawn at a lower tier than on a computer, and the
  conversion's note says so; with less than 7 KB free it fails. With Wi-Fi
  on a conversion leaves the network 8 KB more of the heap (the board went
  down to 2,564 bytes free during a line drawing with the access point on,
  firmware ecdab20), which costs about one tier when memory is short: on the
  host model, 64 KB free gives Tier 3 with Wi-Fi off (lowest free 5.4 KB)
  and Tier 4 with it on (lowest free 14.8 KB). On the board's 50 KB with the
  access point on, Tier 3 needs the canvas (18 KB), the task's stack (12 KB)
  and stage memory (19 KB) at once, leaving nothing: Tier 3 with 8 KB to
  spare is not possible there. If the share leaves too little the
  conversion is made again without it rather than fail. Since the board
  run of 44e3399 (3,208 bytes free during Lines with the access point on,
  the radio's frames taking the share) a line arena keeps 2 KB more beside
  it with the access point on, and Tier 1 6 KB more again: on the host model
  the lowest free heap during Lines with the access point on is 5.3 KB or
  more from 64 to 96 KB idle, at the cost of Tier 4 instead of Tier 3 for
  some Lines at 72 KB (the board's figure with the access point on) and
  Tier 3 instead of Tier 1 between about 80 and 88 KB. The board (e694f8e)
  went down to 3,760-4,532 bytes free: the host model's 5.3 KB is for a
  square picture. With a 3:2 picture filling the drawing area (the board's
  F-1 Jet and phone pictures, `SOT_MEMLAB_PICTURE=160x106`) the line stages'
  edge mask outgrows the tier's measured needs (14,628 bytes at Tier 4) and
  is taken from the heap beside the arena; on the model, at the idle heap
  where the picture is read at the board's size (92-94 KB), the first
  attempt then fails, the conversion is made again without the network's
  share, and the lowest free heap is 0.4-1.2 KB with the radio's frames
  refused. Open on the model (REQ-CHAT-20261205-017). On f2023eb the board
  went down to 2,476-5,164 bytes, and its failed allocations named two
  things beside the conversion that took heap at those moments: the C
  library's buffer of each file opened (4,096 bytes, the file system's
  block, made for every append to a scratch file) and GET /workspace's
  reply built as a tree (it is polled while a conversion runs; the tree's
  settings asked for 5,632 bytes). Files now get a 512-byte buffer and the
  reply is written as text (1,328 bytes at its peak on the host against
  14,808 for the tree). On 88cbcf7 the board's lowest free heap during
  Lines with the access point on was 6,200 (quick), 14,624 (the phone's
  upload) and 13,300 bytes (both), 21,536-23,816 with the Wi-Fi off
  (14,180-14,328 on f2023eb), and no allocation failed in any run
  (`tmp/memtest/*-88cbcf7.log`, `docs/PERFORMANCE.md`). On the
  board
  (firmware ecdab20, a 160-pixel picture) it took 18.6 to 31.5 s at Tier 1
  with Wi-Fi off and 13.0 s at Tier 3 with the access point on
  (`tmp/memtest/after-ecdab20.log`); the preview shows its progress and can
  be cancelled.
* SVG line drawings (the **Lines** look) are drawn as lines only: fills,
  stroke widths, text and embedded images are not drawn, and `<use>` is not
  followed. On an uploaded SVG the other looks convert its stored picture,
  which is its lines one pixel wide, so a look that fills dark areas
  (Crosshatch, for example) may find nothing to draw.
* The first start after a gallery with line drawings is copied to the card
  writes each starter copy's drawing to the card (3.5 MB for the 24, once).
* Previews sent to the browser use 16 grey levels (pure black/white previews
  use 1 bit).
* With Wi-Fi on, free memory is low after a large conversion; a request that
  does not fit is answered with "not enough memory" (HTTP 507) and can be
  repeated.
* The application partition is 2.5 MB (ADR-000214) and the firmware uses
  2,151,792 bytes of it (2026-12-05, with the line drawing of
  REQ-CHAT-20261205-017): 469,648 bytes are left. The build fails
  with the reason when the image no longer fits (`firmware/size_check.py`).
* The internal store (LittleFS) is 1.44 MB since ADR-000214 (was 1.94 MB).
  Without a memory card it holds about 40 pictures (fewer with their
  original files and with jobs), not the library's limit of 64; a full store
  is reported as such. Flashing a firmware with a different partition table
  erases the internal store (settings, touch calibration, machine profile)
  unless it is moved with `firmware/flash_layout.py migrate`
  (`docs/CYD_CONFIGURATION.md`, "Flash layout").

## Software limitations

* **With a phone's page open, the libraries the framework ships leave
  little memory.** They are what `pio run -t upload` writes; the device's
  firmware has the rebuilt libraries since 2026-12-08 (`all`, ADR-000225
  "Adoption": about 31 KB more free at the start), for which the sessions
  below were not repeated. With the shipped ones, on the board of
  2026-12-07, five sessions of a
  browser opened the page and planned both test pictures' own SVG lines
  from it with no request refused: the page asks for one thing at a time
  and for its thumbnails last, the SVG is read first, the card's buffers
  are given back before the route is planned, and the picture behind the
  lines is made last, smaller or not at all ("Memory is low: the picture
  behind the lines is not shown."). The free memory went down to 7 to 10 KB
  while the page opened and, in four of the five sessions, to 4.3 to 4.8 KB
  while an SVG was read, where the radio could not get its 2.3 KB for two
  to nine received frames (they were sent again; nothing showed on the
  page). In a session of seven pictures one after another the sixth, a
  larger drawing of the gallery, ended for want of memory; the rebuilt
  libraries planned all seven. While the device prepares a picture the
  page loads nothing for itself (a list asked for then was refused and
  shown as an error; **the change is not run on the board yet**), and when
  a list is refused for the moment the page asks again by itself, twice,
  before it shows the device's message. A
  conversion that does run out says "Not enough memory to plan this
  drawing. The Wi-Fi takes part of it: prepare the picture at the device
  with the Wi-Fi off, or switch the device off and on.", and nothing is
  tried again (REQ-CHAT-20261206-014, ADR-000229). With the rebuilt
  libraries (ADR-000225, the device's firmware since 2026-12-08) a session
  of that change's second part had no
  refusal either and never less than 15.7 KB free. Copying the SVG to the
  internal store first is not an option: the gallery's line drawings are up
  to 732 KB.
* **Right after the access point is switched off the largest free block can
  be 35 to 49 KB instead of 51 KB, until the Picture screen is made the
  next time,** with the shipped libraries (73.7 instead of 77.8 KB with the
  rebuilt ones, the device's since 2026-12-08): the screen's buffer is made
  at that moment above its usual place (the board of 2026-12-07). What kept
  the heap in two parts until a restart is gone: the thumbnail read last,
  the conversion's message and the notice's text have their room from the
  start, `rand()` keeps nothing per task, and the main loop's exception
  record is made at the start (the board's `tasks` shows it there since
  2026-12-07; until then the record was made at the main loop's first
  refused allocation, wherever the heap had room at that moment, and after
  such a session the largest block was 36.9 KB). The web server's task
  still gets its own record at its first exception; none was seen in any
  run. A client
  other than the device's own page that asks for many things at once can
  still use the heap up for that moment; requests are then refused with
  `507`, one by one, not retried by the device, and a request that cannot
  even be refused has its connection closed. An answer can also stop short
  after its head: the web server's library (ESPAsyncWebServer 3.7.10,
  `AsyncAbstractResponse::_ack`) sends the head, success status included,
  with the first piece of the body, takes a new buffer for every further
  piece, and closes the connection when one cannot be had. The client then
  has a success status and a body that ends early. The console's count of
  answers cut short (`memory:` and `heap`) does not include these: they
  happen inside the library, on its own task. This is the likely cause of
  the page's "Cannot read properties of null (reading 'artworks')" of
  2026-12-07; it was read in the library's code, not seen on the board. The
  device's page takes such an answer, and a connection closed with no
  answer, as a failure: it asks a list again as after a `507`, and says
  "The device could not finish its answer" or "The connection to the device
  was lost" if that fails too (REQ-AUTO-20261208-001).
* **A failed allocation inside the web server's library, on its own task and
  outside the firmware's handlers, still ends the firmware.** The library
  allocates with plain `new` and catches nothing. The firmware's own steps
  and handlers each catch a lack of memory now (the board restarted once in
  eight browser sessions of the first attempt with 1 to 3 KB free; why was
  not captured; none in the sessions since), and the page asks for one
  thing at a time, which is what keeps the heap away from there; a new
  connection accepted with nothing free is not covered.

* **The phone screen's join code comes back late when a phone leaves
  silently.** The simple mode's phone screen shows the code that joins the
  Wi-Fi again when no phone is on the access point any more (SOT-UI-011).
  A phone that leaves the network or switches its Wi-Fi off says so, and
  the code changes at once. A phone that only goes out of range is dropped
  by the radio after its inactivity time (300 s, ESP-IDF's default, not
  changed); until then the screen keeps the address code. The network name
  and the address are on the screen all the time, so a second phone can
  always be joined by hand.
* **The line drawing is the default, not the best for every picture.**
  Lines is the look of every new picture (ADR-000215). In the design study a
  person in profile, a full moon and a ringed planet were judged better in
  tone (the retired Photo or Sketch looks) than in lines; Pattern or
  Crosshatch can be chosen by hand, and the gallery's showcase pictures keep
  their named looks where the device has them. A look that
  follows the picture's tone for these may come later. The accuracy was
  measured on the gallery's 24 pictures (92.4 at Tier 1, 92.1 at Tier 3;
  profile 84.8, full moon 88.8, the lowest with fern 86.7); other pictures
  may do worse. On the generated pictures and charts it averages 90.4, but a
  soft, low-contrast picture is hatched nearly all over: clouds 70, the
  regression set's low-contrast gradient 54, a smooth portrait 81
  (`docs/audits/line-drawing-on-device.md` section 12).
* **The device's line drawing is not the PC's drawing.** The device runs
  the PC's line algorithm with fixed defaults on the stored 160 px picture,
  while the PC searched the settings for each picture on the full photo:
  92.4 against 94.6 accuracy on the gallery's 24 pictures. There is no
  search on the device: every candidate would have to be drawn and scored,
  which takes far more time and memory than one conversion
  (REQ-CHAT-20261205-017).
* **Memory on the device** (ADR-000218, REQ-CHAT-20261205-017). On a model of
  the device heap Lines is made at Tier 1 in any sequence of looks and after
  the access point has been on and off; Pattern and Crosshatch are made at
  112 px on an idle heap of about 80 KB (160 px needs about 60 KB beside the
  processing task) and at 160 px with more free. After a Wi-Fi cycle the heap
  may have no block that holds a 160 x 160 picture (25,600 bytes); it is then
  read slightly smaller (159 px on the model) and the note says so. These are
  host figures until the board confirms them.
* **The first Lines after the access point was on can be at a lower tier.**
  Conversions made while the access point is on leave the other tasks'
  small blocks among the radio's buffers and in the place of the Picture
  screen's buffer (given up while the Wi-Fi is on); when the access point
  goes off its memory comes back around them and the buffer, made again,
  may have to go inside the large block. On the board (44e3399) the Lines
  that followed read its picture at 129 x 86 px at a low tier, and so did
  the next ones. On the host model (the access point's 53 KB simulated) the
  Lines after the access point went off is at Tier 1 from about 90 KB idle
  and at Tier 3 or 4 below (sometimes at 112 px wide, where it failed
  before); it never fails. The board's heap maps after the access point
  went off (e694f8e, `tmp/memtest/apcycle-e694f8e.log`) named the blocks:
  not other tasks' but the application's own, made by the conversions while
  the access point was on (the conversion's note, the path's scratch file
  name, the job header's coordinate system) and the main loop's C++
  exception record (24 bytes, made with its first caught lack of memory).
  Those are now made once at start-up or kept in place (the exception
  record only since REQ-CHAT-20261206-014: f2023eb's line for it made
  nothing, and its runs had no caught lack of memory), and the board
  confirmed it (f2023eb, `tmp/memtest/apcycle-f2023eb.log`): after Lines,
  Pattern and Lines with the access point on the place still read free
  20,480 bytes, the buffer was made in it again (largest block 55,284 from
  6 s after the access point went off) and the next Lines read its picture
  whole. After a phone's upload with the access point on, f2023eb left
  about 1 KB of blocks at each end of the place (`upload-f2023eb.log`) and
  the largest block after the access point went off was 31,732 bytes (the
  next Lines read its picture at 143 x 101). On 88cbcf7 (512-byte file
  buffers, GET /workspace as text) the largest block after the access
  point went off was 59,380 bytes after the upload and its Lines and
  55,284 after the upload, its Lines and F-1 Jet's looks, and the next
  Lines of the upload read it whole (8,582 movements, as with the Wi-Fi
  off; `upload-88cbcf7.log`, `apcycle-88cbcf7.log`). The listing of the
  place block by block (`heapmap <address> <bytes>`) shows one block of 24
  bytes left in it by the upload, not the application's part (on the host
  model the upload keeps no block on the main loop); the buffer is made
  again right after it.
* **Blank paper is crossed only between parts no ink connects**
  (SOT-DRAW-002, REQ-CHAT-20261206-001, ADR-000220), and every crossing is
  counted (`PathStats::blankLength`). Measured on the owner's machine under
  the device's limits (`join_rule_blank_paper_of_every_look_is_measured`,
  nine regression pictures; 1 unit = 0.256 mm): Lines at Tier 1 crosses
  2,808 units in all (6,467 before the rule; about 8 cm a picture), at
  Tier 5 9,558 (10,536; about 27 cm a picture), Crosshatch 2,633 (42,448),
  the vector gallery 1,467 (5,546); the 24 SVG line drawings 1,005 units
  against their own strokes (4,382 before). What remains:
  * the line drawing's parts are often apart (the tracer leaves gaps, Tier 5
    more of them): parts up to 12 units apart are joined at their closest
    points, each gap a short counted crossing;
  * parts farther apart are bridged between stroke ends and the places where
    strokes touch, not at their closest points: an outline far from
    everything is reached at its starting point, which can make a bridge
    longer than the gap (two outlines 100 units apart can be bridged by 118);
  * a way over ink follows the ink map's cells (about 2 units in Lines; the
    planner's map is kept within 8 KB, so its cells are larger on a large
    frame) and can run up to a cell beside the strokes it goes back over;
  * going back takes time: the paths are 42 % longer at Tier 1 (142 to 207
    minutes for the nine pictures), 27 % at Tier 5 and 3 % in Crosshatch,
    and the gallery's SVG line drawings take 48 % longer (367 to 542
    minutes for the 24);
  * a drawing whose joins cannot have their memory is refused with a message
    rather than joined straight. Before that, a tile that does not fit is
    routed in smaller parts, down to the least work memory a conversion is
    given (6 KB), where the gallery's pictures convert in every look
    (REQ-CRASH-20261206-001, ADR-000221). On 214c9e0 the board refused
    Celtic Knot in Crosshatch and rebooted in Crosshatch on Pagoda and Cat
    (the route's recursion overflowed the conversion task's stack). Both are
    fixed on the host, but the board has not confirmed the fix yet;
  * the rule is applied tile by tile, and part by part in a tile that does
    not fit its memory, not to the drawing as a whole: with less work
    memory the route makes more crossings than joining the same strokes
    needs, between pieces that the rest of the drawing connects through
    strokes of another tile or part. For Crosshatch the blank paper crossed
    was 2.2 to 6.7 times as much at the most as at the least over working
    memories from 6,144 bytes to unlimited, on five of six pictures (host;
    "Limits of the ESP32-2432S028R" above, SOT-IMG-004). The owner was
    shown these figures and on 2026-12-08 chose to have the requirement
    worded as the code is (REQ-CHAT-20261206-015); a route whose sizes do
    not follow the free memory (the same drawing at any memory, at the cost
    of more refusals) can follow as a request of its own;
  * every extra part is another bridge: to save failed attempts, which on
    the board are reads from the memory card, a part one and a half times
    as large as one that did not fit is halved without being tried, which
    costs Lines at Tier 5 about 5 % more blank paper (9,098 to 9,558 units);
  * at 6 KB of work memory the planner's ink map of a 160-pixel picture is
    in 2-pixel cells, so a way over ink can stray onto the paper beside the
    lines: up to about 1.2 % of the path beyond the counted bridges, against
    under 1 % with more memory.
* **Going back to an older firmware** after this one: jobs are written as
  format version 2 and the settings as version 2, which older firmware
  refuses (jobs reported as unsupported; the settings file kept as
  `/cfg/settings.bad` and defaults used), and a conversion or profile naming
  the line drawing is not readable there.

* **The position kept across a restart is only as good as the knobs left
  alone** (SOT-POS-003, ADR-000217). After a clean stop the stylus's place
  is saved and restored at the next start, but the machine has no end stops
  and cannot see the stylus:
  * turning the knobs by hand while it is switched off (or while it is idle:
    the motors are not held, `hold_motors_when_idle` false) moves the stylus
    without the machine knowing, so the restored position is wrong by that
    much. Set the origin again whenever the knobs may have been turned;
  * the A4988 drivers start at their home microstep when the power comes
    on, so each motor may settle up to half an electrical cycle (two full
    steps, about one drawing unit at 4 steps per unit in half steps) away
    from where it stopped. The error does not add up over restarts beyond
    that, but a corner mark redrawn after a power cycle may show it;
  * the place is saved one second after the machine comes to rest; power
    lost before that (or while moving) leaves the position invalid, which is
    the safe side.
* **Joining lines.** The stylus cannot lift, so the path goes back over
  lines already drawn (or still to come) to reach the next stroke, and
  crosses blank paper only between parts no ink connects
  (`docs/IMAGE_PROCESSING.md` section 8). Going back over a line darkens it
  slightly where it is drawn twice. The "artistic" mode of the full
  interface still joins strokes by curves across the paper.
* **A shape's centre line.** A shape drawn around the stylus (Manual,
  Shape) starts and ends at its centre. The line from the centre to the
  outline is drawn out and back (0.2 to 0.5 times the size, depending on
  the shape), and the centre itself is a dot of ink. The simple mode has
  no shapes.
* **Raster styles draw every scan line**, so even white areas show the
  scan lines. This is inherent to raster drawing on this toy.
* **Estimated drawing time** is computed from the configured speed and
  acceleration (Settings, Motion). It matched a simulated run within 1 %; a
  comparison with a timed drawing on the motors is not recorded.
* **Sketch and outline-plus-shading** detect their own edges unless the
  outline density is 60; the "converted image" preview then shows the tone
  image rather than the edges that are drawn. The path preview is always the
  real path.
* **LVGL's pool is guarded, not LVGL** (SOT-UI-017, ADR-000224). LVGL 9.2
  does not check its own allocations when it draws. The interface keeps 4
  KB of the pool free and shows a notice instead of a screen, menu or
  dialog that would not leave them; LVGL itself is unchanged. The bytes are
  checked only in the device-pool build, which is run by hand
  (`docs/BUILD_AND_TEST.md`): the tests of `scripts/run_tests.py` catch a
  list that grows with the stores and a state of more than 64 widgets, not
  a screen that has simply become too large for the device.
* **Control sessions** prevent accidental competing commands; they are not
  security. A browser can force a takeover, and an idle session keeps
  control until another one takes it.
* **No real-time clock**: on the device "date added" is unknown and artwork
  is ordered by its identifier.
* **Touch calibration** exists for resistive panels only (Settings, Display);
  it has been tested in the simulator with a simulated panel, not yet by a
  person on the board. **Themes**: one.
* **Importing a job** with the identifier of a stored job replaces it
  (refused only while a drawing runs).
* Settings changed on the touchscreen use fixed step sizes; exact values can
  be entered in the browser.
* **The built-in gallery** (`docs/ART_GALLERY.md`) needs a memory card and is
  copied to it from a computer; the device cannot update it. It is browsed in
  the simple mode only: full mode and the browser see a gallery picture once
  it has been used (its copy in the library). The recommended looks and the
  difficulty were measured for the owner's machine (559 × 388, edge safe zone
  20) and the default motion settings; another machine may rank them
  differently.

## Deferred (not part of V1, interfaces are in place)

The rest of the V3 bring-up: the motor output runs and draws on the built
hardware (`hardware/electrical/v3/` section 10); the logic-analyzer checks
and the remaining checklist steps are not done. The start-up state of
ENABLE failed its check and is a limitation the owner accepted (below,
"Information needed next", item 5).
Backlash measurement and compensation; battery and charging hardware; accelerometer and shake
detection; homing and limit switches; OTA updates; cloud services;
a mobile app; automatic recovery of an interrupted drawing.

## Information needed next (hardware)

1. The stepper motors' ratings (step angle, current per phase, coil
   resistance). Drivers (A4988) and supply (12 V, at least 2 A) are chosen
   (`hardware/electrical/`).
2. Knob coupling: known. Each knob is turned through a printed
   herringbone-gear pair; the machine runs at 4 half-steps per unit, and
   the full area is 2,236 × 1,552 half-steps (`docs/PERFORMANCE.md`).
3. Backlash of each axis: not measured. Speed: a rectangle along the edge
   safe zone at 120 units/s, the configured maximum, is accurate; at
   150 units/s a full-area rectangle, scraping the screen's edges, fell
   about 5 mm short. The highest speed and acceleration that never lose
   steps away from the edges are not measured.
4. The drawing area: measured, 559 × 388 units from the top-left corner,
   with a 20-unit edge safe zone (2026-12-05). There are no end stops.
5. The motor output, V3 (`hardware/electrical/v3/`, ADR-000209): every
   STEP and DIR comes from the MCP23017, and the CYD is wired only at its
   connectors. Done on the hardware (README section 10): the bus on IO21 /
   IO22 at 100 kHz, the motor tests and rectangle traces with exact counts,
   the step rate at 100 kHz (on time up to 1,000 writes/s,
   `firmware/mcp_check.py`). **Known limitation, accepted by the owner on 2026-12-08:** from
   switching on until the firmware has initialized the expander, one
   driver is on (step 8: its ENABLE measured low) and its motor holds. It
   stays on, and the motor warms until the power is switched off, when the
   firmware does not get that far (it does not start, or another machine
   profile than V3 is chosen), and it may come back after a reset of the
   expander. Drawing is not affected. The cause is not established
   (`hardware/electrical/v3/` section 12, item 8). **Not done:**
   * capture the STEP/DIR waveforms with a logic analyzer;
   * the faster bus once SDA's pull-up is fixed (the board runs
     `cyd-i2c100`).

   V1's soldered taps and V2's motion controller are history.
6. Whether the picture on the display is correct and touch lands where
   pressed (see `docs/CYD_CONFIGURATION.md`, "Checking a board").
7. Power: a 12 V mains adapter is chosen (`hardware/electrical/`); its
   polarity and the switch's DC rating are still to be checked.
8. The real size of the Etch A Sketch No. 33700 (the downloaded reference
   model measures 227.5 × 186 mm, and its knob spacing of 190.4 mm comes
   from that one model only — measure the toy before designing mounts).
