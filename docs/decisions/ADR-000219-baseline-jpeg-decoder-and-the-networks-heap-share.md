# ADR-000219: Baseline JPEG decoded by TJpgDec, imports staged through the internal store, and the network's share of the heap during a conversion

**Status:** ACCEPTED
**Date:** 2026-12-06
**Type:** architecture (memory on the device, a third-party decoder in the portable core)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-STO-003, SOT-DIAG-001 (amended)
**Request:** REQ-CHAT-20261205-017
**Amends:** ADR-000215 ("no new decoder"), ADR-000218 (arena sizing)

## Context

The board's run of firmware ecdab20 (`tmp/memtest/after-ecdab20.log`,
`looks3-ecdab20.log`, `celtic-ecdab20.log`) left three memory problems:

* **Phone flow (a)**: a picture uploaded from the phone with the access
  point on. stb_image holds every component of a JPEG whole plus an 18 KB
  decoder state: a 160 x 160 picture needs 83 KB (4:2:0) to 121 KB (4:4:4),
  a PNG 155 to 206 KB. With the access point on the board has about 50 KB
  free (largest block 26.6 KB), and 82 to 85 KB with it off: stb_image cannot
  decode a phone's picture on the device even after the Wi-Fi is switched
  off, so "store the upload, decode after Wi-Fi is off" would not have been
  enough on its own. With a memory card, the card's mount (one 22.8 KB block)
  must also fit beside the upload and the decoded picture.
* **Headroom with the access point on**: a line drawing went down to 2,564
  bytes of free heap (Tier 3), the Celtic Knot's Pattern to 4,784 bytes.
  The network stack and the web server take memory as requests come.
* **The largest block after a conversion** fell from 57,332 to 38,900 bytes
  and stayed there: something allocated during the conversion stayed inside
  the arena's block (handled in code without a decision: the log's fixed text
  ring, tables made at start-up, the note copied out; and found on the board
  with the console's `heapmap`).

## Decision

1. **TJpgDec for baseline JPEG.** `core/image/decode.cpp` decodes a baseline
   JPEG (SOF0/SOF1, 8-bit, grey or Y/Cb/Cr at 4:4:4, 4:2:2 or 4:2:0) with
   ChaN's TJpgDec R0.03 (`third_party/tjpgd`, taken from LVGL 9.2.2's copy,
   configured for grey output, its grey output branch restored) in a 5 KB work
   area, writing the luma straight into the picture: 30,736 bytes at 160 x
   160. Its picture equals stb_image's luma within rounding (mean 0.5 levels,
   at most 1). Everything else (PNG, BMP, progressive JPEG) stays with
   stb_image, with the existing decode budget. A JPEG's frame header is read
   by walking its markers with stb_image's checks, without stb_image's 18 KB
   probe. The browser interface always sends a small device a JPEG made in
   the page (a canvas JPEG is baseline 4:2:0), also when the file would fit.
   The core still includes nothing platform-specific (rule `core-portable`);
   its third-party code is `third_party/stb` and `third_party/tjpgd`, both
   built into `sot_core` and the firmware.
2. **Imports through the internal store when the pictures are on the card.**
   `Library::setStaging` (set by the application with the device's limits):
   the card rests while the picture is decoded; the picture at its stored
   size and its thumbnail are written to `/tmp/import.gray` and
   `/tmp/import.thumb` on the internal store and released; only then is the
   card mounted and the two files copied to it in 1 KB pieces, followed by
   the original and the metadata as before. The staged files are removed in
   every case.
3. **The network's share during a conversion.** With the access point on, a
   conversion leaves 8 KB more of the heap (`kWifiHeapKeep`): the arena is
   that much smaller (Lines: not below 25 KB, the least worth taking) and the
   stages' work memory keeps 28 KB instead of 20 KB. Should the conversion run
   out of memory so, it is made again without the share before the arena is
   given up (`runProcessing`'s attempts: share kept, share given back, no
   arena). The raster looks keep 28 KB beside their arena (was 24 KB),
   settling for 24 KB rather than not converting.

## Consequences

* A phone's picture is decoded with the access point on, and with a card it
  is stored without the picture and the card's buffers in memory together
  (host model: a 160 x 120 JPEG imports with 48 KB free, fails without the
  staging). Board figures are still to come.
* Lines with the access point on is made one tier lower when memory is short
  (host model, 64 KB free: Tier 4 with 14.8 KB lowest free instead of Tier 3
  with 5.4 KB). On the board's 50 KB, Tier 3 with 8 KB to spare is not
  possible: the canvas (18 KB), the task's stack (12 KB) and Tier 3's stage
  memory (19 KB) together leave nothing. A conversion that would fail with
  the share kept is made again without it, so the share never makes a look
  fail where it worked before this decision.
* A PNG or progressive JPEG uploaded by another client is still decoded by
  stb_image and refused with the figures when it does not fit.
* An import with a card writes about 30 KB more to the internal flash.

## Rejected

* **Store the upload, decode after the Wi-Fi is off**: stb_image needs 83 KB
  or more for a phone JPEG, more than the board has free with the Wi-Fi off
  (82 to 85 KB) beside the 8 KB reserve; it would also leave the picture
  unusable until the Wi-Fi goes off, and keep a second copy of the upload on
  flash.
* **LVGL's own TJpgDec** (`lv_tjpgd`): it is built for LVGL's image cache
  and RGB output and is not in the portable core the simulator and tests
  share; the decoder is small, so the core carries its own copy.
* **A larger reserve for every conversion** instead of a share while the
  Wi-Fi is on: it would cost Lines its Tier 1 with the Wi-Fi off, the owner's
  default.

## Addendum: after the board run of 3d4bf56 (2026-12-06)

The board (`tmp/memtest/*-3d4bf56.log`) still refused a phone upload with
the access point on (2,944 bytes, the thumbnail's intermediate copy beside
the upload and the decoded picture), failed Lines after an access point
cycle (free 84 KB, largest block 21.5 KB), and its heap map showed why: the
touchscreen's Picture screen read the stored picture (a 26,624-byte block)
on every rebuild, wherever the heap had room at that moment, inside the
56 KB block a conversion needs. Decided, within the same scope:

1. **Staged uploads are decoded in bands.** A baseline JPEG that needs no
   reduction and no turn goes from TJpgDec to `/tmp/import.gray` a band of
   8 or 16 rows at a time, the thumbnail made from the same rows
   (`decodeImageRows`, `RowResizer`); everything else keeps the whole
   decode. The stored files are identical to a direct import's.
2. **The Picture screen keeps no picture block of its own.** It reads the
   picture a row at a time into the 168 x 120 preview buffer that the Style
   and Draw screens already hold, only while the heap is quiet (no
   conversion, Wi-Fi off, 2 s after either), and gives the buffer up while
   the Wi-Fi is on.
3. **Sizing details.** The model now reports the largest block as the board
   does (the largest request that succeeds); the least arena is 20 KB (with
   24 KB a 23 or 22.5 KB class block, of which TLSF lends 23,544 or 22,520
   bytes, was refused and the line drawing failed); a line drawing's arena
   leaves the others 3 KB more with the Wi-Fi off (the network's share with
   it on); the picture read for framing goes to the arena or to a heap block
   only while the heap keeps 8 KB beside the share, else it is read smaller.

Host model only (twelve looks in a row, idle free 56 to 88 KB, access point
off and on): every conversion succeeds, the lowest free heap is at least
5,052 bytes, Lines is at Tier 1 from 80 KB with the Wi-Fi off and at Tier 3
or better from 72 KB with it on (`docs/PERFORMANCE.md`). Board figures are
to come. Rejected: allocating the picture at the bottom of the heap (TLSF
places a block at the low end of whichever block fits; there is no
placement call) and the 64 x 48 thumbnail alone on the Picture screen (the
owner's 160 px picture is the screen's point).

## Addendum: after the board run of 44e3399 (2026-12-06)

The board (env cyd-i2c100) confirmed Lines at Tier 1 with the Wi-Fi off in
every order, the largest block steady at 61,428 bytes, and the phone's
upload with the access point on. Two things stayed open: during Lines with
the access point on the heap went down to 3,208-3,628 bytes free, and after
conversions with the access point on, switching it off left the largest
block at 29,684 bytes (18,420 after the phone upload's Lines), so that the
next Lines read its picture at 129 x 86 px at a low tier. The host model
reproduces both once it simulates the radio's frames during a conversion
and the access point's own memory (16 KB kept from its first start, 37 KB
given back when it goes off): 3.5-3.7 KB free during the first Lines with
the access point on at 74-78 KB idle (1.3 KB at 80-82 KB), and after the
cycle at 91 KB idle the largest block 25,592 bytes and the next Lines at
Tier 3. Its heap map shows the cause
of the second: the other tasks' small blocks made during the conversions
with the access point on sit among the radio's buffers and in the place of
the Picture screen's 20 KB buffer, which is given up while the Wi-Fi is on;
when the access point goes off the buffer, made again, has to go inside the
large block. Decided:

1. **More beside a line arena with the access point on.** 2 KB more
   (`kRadioHeapKeep`) beside the network's share, and an arena large enough
   for Tier 1 only with 6 KB more again (`kWideHeapKeep`), else it stays
   just below Tier 1's least (Tier 3). Model: lowest free during Lines with
   the access point on 5.3 KB or more from 64 to 96 KB idle (before: down to
   1,332 bytes where Tier 1 was just possible); Lines at Tier 3 or 4 at the
   board's 72 KB, Tier 1 from about 88 KB.
2. **A line drawing never fails for a split heap.** After the attempts with
   the arena and on the heap at its working width it is made once more at
   the reduced width (112 px, noted) instead of failing.
3. **The Picture screen's buffer is made again at once** when the Wi-Fi goes
   off, before the card's buffers or a conversion can take its place, and
   the memory card rests right after the screen's picture read instead of
   holding about 20 KB for its idle seconds (on the board, 5 s after the
   access point went off the free heap was 71,576 bytes, as with it on,
   and some seconds later 91,432, `tmp/memtest/apmap-44e3399.log`).
4. **The web server gives up its last status text** (about 1.6 KB, made and
   moved while a browser is connected) when it stops.

Model results (`docs/PERFORMANCE.md`): no conversion fails in any sequence
tried, with or without an access point cycle; the Lines after the access
point went off is at Tier 1 from about 90 KB idle and at Tier 3 or 4 below.
The second open point is therefore reduced, not removed: which of the
device's blocks stay among the radio's buffers has to be read from the
board's heap maps after the access point goes off (`tmp/memtest/
apcycle.py`). Rejected: keeping the Picture screen's buffer while the Wi-Fi
is on (20 KB less for every conversion and upload with the access point on:
about 51 KB free at the board's figure, where the model gave Tier 5 already
at 56 KB; an estimate, not run); laying the canvas and
the picture into different blocks of a split arena (no change on the
model in any sequence tried, and none expected for the board's case); a
fixed wait after the access point goes off (its memory comes back when it
stops; the delay seen on the board was the card's).

## Addendum: after the board run of e694f8e (2026-12-06)

The board's heap maps after an access point cycle (`tmp/memtest/
apcycle-e694f8e.log`) named the blocks that keep the Picture screen's
buffer out of its place: not other tasks' blocks but the application's own,
made by the conversions while the access point was on (the conversion's
note, the path's scratch file name, the job header's coordinate system),
and the main loop's C++ exception record (the 24-byte thread-specific entry
{1, 0x3ffbd91c, 0} that the toolchain's library makes with a task's first
exception, here the first lack of memory the main loop caught). One block in
the 20,480-byte place is enough: the buffer (20,160 bytes) needs a block of
that class. Decided:

1. **A conversion leaves no block of its own on the heap.** The workspace's
   notes are buffers reserved at start-up and filled in place (kept when the
   workspace is emptied), the path store keeps its scratch file name in the
   object (at most 47 characters, a longer one is refused), and the job
   header's coordinate system is the constant (the job format is
   unchanged). On the host model the conversions keep no block, and the
   place reads free 20,480 bytes after Lines, Pattern, Lines and Crosshatch
   with the access point on (16,012-19,992 before), the buffer being made in
   it again when the access point goes off.
2. **The main loop's exception record is made at start-up**
   (`std::uncaught_exceptions()` first in `setup()`), not with its first
   caught lack of memory. (2026-12-07, ADR-000229, fourth part: that line
   made nothing. The library declares the function free of side effects and
   the compiler left the unused call out, so the record was still made with
   the first caught lack of memory. `espMakeExceptionRecord()` makes it
   since.)
3. **The console names the last failed allocation's task and return
   addresses** (`heap`), so that a failure during a conversion can be told
   apart as the conversion's planned attempt (its task) or the radio's.

Open: during Lines with the access point on the board went down to
3,760-4,532 bytes free. The host model's 5.3 KB was for a square picture;
with the board's 3:2 picture the line stages' edge mask (14,628 bytes at
Tier 4) is more than the tier's measured needs and is taken from the heap
beside the arena, and at the idle heap where the picture is read at the
board's size the model's first attempt fails and the conversion is made
again without the network's share (0.9 KB free, radio frames refused).
`kRadioHeapKeep` is not raised for it: the stages size their work memory
from the free heap, so a smaller arena would be taken back beside it.
Rejected: keeping the UI's per-screen handlers out of the heap as well
(none was in the place on the board; each screen rebuilds them).

## Addendum: after the board run of f2023eb (2026-12-06)

The board confirmed the Picture screen's buffer made again in its place
after conversions with the access point on (the place free 20,480 bytes
after them, largest block 55,284 after the access point went off, the next
Lines at full size). The failed-allocation line named the two allocations
refused with the access point on: on the conversion's task the C library's
4,096-byte buffer of a scratch file opened for appending (newlib makes it
with the seek to the end inside `fopen("a")`, the size of LittleFS's
block), and on the main loop GET /workspace's tree (its settings object
asked for 5,632 bytes; the request is polled while a conversion runs).
Decided:

1. **Files get a 512-byte C library buffer**, set before their first
   operation; an append opens the file for update and moves to its end.
   The application reads and writes in its own pieces of up to 2 KB.
2. **GET /workspace is written as text** (`Api::workspaceText`, the same
   bytes as the tree; 1,328 bytes at the heap's peak on the host against
   14,808), as GET /status already is.
3. **`heapmap <address> <bytes>`** lists every block in a range, for the
   blocks a phone's upload left in the place (about 1 KB at each end,
   `tmp/memtest/upload-f2023eb.log`): on the host model the upload keeps
   no block of the application's on the main loop, so they are the web
   server's, the IP stack's or the radio's, to be named on the board.

## Addendum: after the board run of 88cbcf7 (2026-12-06)

The board confirmed decisions 1 and 2 of the previous addendum
(`tmp/memtest/*-88cbcf7.log`, `docs/PERFORMANCE.md`): no allocation failed
in any run; the lowest free heap during Lines with the access point on
went from 2,476-5,164 bytes (f2023eb) to 6,200-14,624, and with the Wi-Fi
off from 14,180-14,328 to 21,536-23,816; the job file round trip works
with the append opened for update. After a phone's upload, its Lines and
the access point going off the largest block was 59,380 bytes (f2023eb:
31,732) and the next Lines read the picture whole. Decision 3's listing
named what the upload leaves in the Picture place: one block of 24 bytes,
not the application's part of the upload; the buffer is made again right
after it, so nothing further is decided for it. Still open on the host
model: a 3:2 picture's edge mask beyond the tier's measured needs (the
previous rounds).
