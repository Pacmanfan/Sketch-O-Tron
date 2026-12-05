# WORK-000070: Web memory, upload memory, motion queue overflow and jog pad layout

**Test-Run:** 20261205T020332-2111031
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-i-m-getting-some-errors-on-the-req-chat-20261205-005.md
**Requirements:** SOT-MOT-005, SOT-STO-003, SOT-NET-004
**Evidence:** VER-000072

## Scope

The owner reported, on the board running 95c4d37: "not enough memory" errors in the
browser, "Not enough memory to receive this request" when uploading a photo, a motion
fault on the manual screen after taking control, and the browser jog pad with the left
arrow to the right of the up arrow. The owner allowed using the SD card if needed; it
was not needed (uploads now arrive as JPEGs of about 10 KB, at most 64 KB).

Causes found (serial log and code):

1. The WebSocket status (about 1.6 KB, four times a second) was queued to every client
   with `textAll`, up to WS_MAX_QUEUED_MESSAGES (32) per client. A phone that stopped
   reading (screen off, routing over mobile data) held up to about 51 KB; the free heap
   fell to 1.3 KB, and every request then failed with "not enough memory".
2. An upload was held twice (the received body and its copy in the request) and the
   browser sent PNGs up to 192 KB of a 320 x 240 picture, decoded at two bytes per pixel
   (about 154 KB), although the stored artwork is at most 160 pixels on its long side.
3. Motion fault "overflowed": the step executor task is held up by Wi-Fi and the
   web server (AsyncTCP, priority 10, on any core); the engine kept queuing steps against
   its time budget, the lag is repaid only 10 % faster than planned, so the backlog grew
   to the queue capacity (256) and faulted. Reproduced in a virtual-clock test.
4. The jog pad's CSS placed only buttons 1 and 5; grid auto-placement then put "left"
   into row 1.

## Implementation

- `core/hal/hal.h`: `IStepperDriver::stepRoom()` (default unlimited) and `kMinStepRoom` (4).
- `core/motion/mcp_stepper.h`: `kBacklogLimit` 64 events (about 130 ms at 480 steps/s); `stepRoom()` = room under it.
- `core/motion/motion_engine.cpp`: `advance()` waits, keeping its (capped) budget, while the driver has less than `kMinStepRoom`.
- `platformio.ini`: AsyncTCP task on core 0 (`CONFIG_ASYNC_TCP_RUNNING_CORE=0`), off the step/motion core; `WS_MAX_QUEUED_MESSAGES=4`.
- `firmware/src/web_server.cpp`: status pushed as one shared buffer only to clients with an empty queue (the others get the latest status once caught up); at most 2 sockets; the upload body is freed right after it is copied into the request.
- `core/image/image.cpp`: embedded limits 64 KB upload, 160 px per side, 160 x 160 pixels (the stored size).
- `core/image/decode.cpp`: one byte per pixel unless the file has alpha.
- `ui/web/app.js`: on a device (upload limit < 1 MiB) the browser sends a JPEG (0.9) reduced to the limits.
- `ui/web/app.css`: every jog button has its own grid cell.

## Tests

- New `mcp_motion_repeated_stalls_slow_the_move_but_never_overflow_the_queue` (tests/integration/test_mcp_motion.cpp): 80 ms of motion, 20 ms executor stall, repeated; failed before the fix (overflow after 2,376 of 4,000 steps, position invalid), passes after.
- New `image_decode_is_luma_for_opaque_files_and_composites_alpha_over_white`, `image_device_limits_take_the_stored_size_and_refuse_larger_sources` (tests/unit/test_image.cpp).
- `tests/web/e2e.mjs`: the jog arrows form a cross around stop; failed with the old CSS (left at the up arrow's right), passes with the fix.
- Updated `app_device_path_is_bounded_by_storage_not_by_a_point_count` and `app_path_too_long_for_free_storage_is_refused_with_the_reason` (tests/integration/test_app.cpp): import a 160 x 120 source, the device's largest; the second fills the store to 20 KB free after the import instead of guessing a store size.
- `pio run -e cyd-i2c100`: SUCCESS.

## Regression impact and documentation

- Motion: unchanged while the executor keeps up (the backlog limit is above the 4 ms lead at the output limit); when it falls behind the motion slows down for that time instead of faulting. Stop/pause still drain at most 64 events.
- Browser: status updates for a slow client are coalesced to the latest; uploads larger than 160 px are reduced by the browser (desktop/simulator keep PNG).
- Known flaky, pre-existing: `sim_kiosk_tapping_the_picture_cycles_the_looks` (rapid-tap section, background previews; recorded FLAKY in runs 20261129T120548-598815 and 20261203T232617-3116826); failed once in the first t2 run of this change, passed in the next.
- Docs: docs/API.md (limits, client downsizing, WebSocket), docs/HARDWARE_ABSTRACTION.md (`stepRoom`), docs/KNOWN_LIMITATIONS.md, docs/PERFORMANCE.md (limits row), docs/requirements/sketch_o_tron.md (SOT-MOT-005, SOT-STO-003, SOT-NET-004).
- Not yet verified on the board: flashing needs the operator.

## Traceability

REQ-CHAT-20261205-005 -> SOT-MOT-005, SOT-STO-003, SOT-NET-004 -> WORK-000070 -> evidence (pending)

## Transitions

- 2026-12-05T07:02:12.087303+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T07:04:54.601641+00:00 active -> completed by agent-dev-20261205003406-502352
