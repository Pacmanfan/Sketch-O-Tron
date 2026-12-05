# WORK-000086: Phase 2.4: an upload is held once in memory (no copy of the request body)

**Test-Run:** 20261205T151614-843974
**Status:** completed
**Type:** maintenance
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-NET-003
**Evidence:** VER-000088
**Test-Suites:** sot_unit, sot_integration, sot_firmware

## Scope

Phase 2.4: an upload is held once in memory (no copy of the request body)

## Implementation

Audit §12 step 2.4 (F3): the firmware received an upload into a malloc'ed
block (`web_server.cpp` `onBody`) and then copied it into
`ApiRequest::body` (`req.body.assign(...)`) before releasing the block, so
for a moment every upload was in memory twice (up to 2 × 64 KB).

- `core/network/api.h`: `ApiRequest::setBodyView(data, len)`,
  `bodyData()`, `bodySize()`, `hasBodyView()`. A transport that holds the
  body in one block hands over a view; `body` stays for transports and tests
  that own a string. Api reads the body only through the accessors.
- `core/network/api.cpp`: size limit, `parseBody` (JSON), the artwork upload
  and the job import read the accessors. The job import still copies a
  viewed body into a `std::string`, because `Library::importJob` takes one
  (`core/storage/library.*` belongs to the main session; path-request
  MSG-9fc6b51923 asks for a pointer overload). At most `max_job_bytes`
  (48 KB), no more than before for that route.
- `core/common/json.*`: the parser works over a `std::string_view`;
  `Json::parse(const char*, size_t, ...)` parses a byte range without a
  terminator and never reads past it; the `std::string` overload calls it.
- `firmware/src/web_server.cpp`: `req.setBodyView(b->data, b->length)`
  instead of the copy; the block is released right after `Api::handle()`
  returns, before the response is sent (the server still frees it when a
  client goes away mid-upload).
- `simulator/src/platform/http_server.cpp`: hands the API a view of the
  received bytes in the same way, so the simulator, its tests and the
  browser test go the device's way.

firmware.bin (cyd-i2c100): 2,059,376 → **2,059,328 bytes** (−48), 562,112
bytes left in the 2.5 MB partition; static RAM 82,740 bytes, unchanged.

Requirement link: SOT-STO-003 owns this behaviour (amended). SOT-NET-003
(control authority) was linked by mistake at creation; this change does not
touch control authority, and `api_motion_requires_a_control_session` and
`net_conflicting_browser_commands_over_http` run in the linked t2 run.

## Tests

- `json_parses_a_byte_range_without_a_terminator` (new, unit): a document
  followed by bytes outside the range, a trailing byte inside it, a cut
  document, the size limit, NULL, a literal and a number ending exactly at
  the end of the range.
- `api_request_body_is_read_in_place_from_the_transport_buffer` (new,
  integration): through `setBodyView` over an unterminated buffer followed by
  other bytes: a PNG upload (201, stored), a settings PUT and a cut one
  (400), the 413 limits on the view's length (artwork and JSON), and a job
  export → delete → import (201) and a cut import (400). **No copy:** the
  same settings PUT costs 11,648 B of heap with a 29-byte body and 11,648 B
  with 14,365 bytes (the test fails above +2 KB). Checked against a mutant
  that copies the JSON body: the test fails (14,720 B).
- The existing API, simulator HTTP/WebSocket and browser tests now pass
  bodies as views through the simulator's server.

## Regression impact and documentation

- Everything the browser sends goes through the changed path (simulator and
  device). On the board the gain is one upload's size (up to 64 KB) of peak
  heap at the moment of the copy, and an upload no longer needs two blocks of
  its size. To be confirmed on the board (main session): upload a picture
  with the access point on and compare `heap` / `GET /diagnostics` minimum
  free heap with the figures before.
- Documentation: `docs/API.md` (limits section), SOT-STO-003 ("an upload is
  held once"), with the two new tests in its verified-by column.

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003 -> WORK-000086 -> VER-000088 -> core/network/api.*, core/common/json.*, firmware/src/web_server.cpp, simulator/src/platform/http_server.cpp

## Transitions

- 2026-12-05T20:11:55.399809+00:00 created in active by agent-dev-20261205143528-44238c
- 2026-12-05T20:17:54.322496+00:00 active -> completed by agent-dev-20261205143528-44238c: Step 2.4 delivered: the firmware and the simulator hand the API a view of the received body; no copy for uploads and JSON; gate PASS on run 20261205T151614-843974. Job import still copies once pending the library path-request.
