# WORK-000144: Browser page: an answer cut short or a connection closed without an answer is a failure like a 507, never a script error

**Test-Run:** 20261208T232142-80748
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-08-the-browser-page-shows-cannot--req-auto-20261208-001.md
**Requirements:** SOT-NET-004
**Evidence:** VER-000160

## Scope

Seen on the board on 2026-12-07 (WORK-000133, log `phoneflow-fix5-stock-wide-browser.log`
lines 22 to 24): `GET /api/v1/artworks?filter=all` was answered 507, the page asked again as
designed, and 2.8 s later it showed "Cannot read properties of null (reading 'artworks')".

**Cause in the page.** `api()` read the body with `r.json()` and swallowed a failure: an
answer with a success status whose body could not be read came back as `null`, and
`loadArtwork()` read `.artworks` of it. Every caller that reads a field of the result had
the same exposure. A connection that failed outright was thrown with the browser's own
text ("Failed to fetch"), and a GET was not asked again.

**Cause on the device (read in the code, not seen on the board).** ESPAsyncWebServer
3.7.10, `AsyncAbstractResponse::_ack`: the head, with the status and the length, goes out
with the first piece of the body; every further piece gets a new `malloc`, and when one
fails the library calls `request->abort()`. The client has a success status and a body
that ends early. When even the first buffer fails, the connection closes with nothing
sent. The firmware's count of answers cut short does not see these (they happen in the
library, on its own task). Whether this is what happened on 2026-12-07 is not shown: the
browser's log has the 507 and the notice only.

## Implementation

- `ui/web/app.js`, `api()`: the body is read as text and parsed; a success status whose
  body cannot be read to its end or is not JSON, and a connection closed with no answer,
  is a failure. A GET is then asked again after 0.8 s and 1.6 s, as after a 507, with the
  line standing still; a command is never sent twice. Nothing half read is handed on: the
  caller gets the parsed answer or an error. The error is a sentence about the device:
  "The device could not finish its answer" or "The connection to the device was lost",
  followed by "Try again." for a GET and "Look whether it was done before asking again."
  for a command. A raw answer (pictures, the path) whose body cannot be read is treated the
  same. An answer that does not come in 30 s still ends with "The device did not answer".
  `GET /status` is not asked again when its connection fails: it is asked for all the time
  and its failing is how the page learns the device is gone.
- Every success answer of the API has a JSON body (`okEmpty()` is `{"ok":true}`), so an
  empty or unreadable body with a success status is never a valid answer.

## Tests

`tests/web/e2e.mjs`, 8 new checks (48 in all), each by answering in the device's place
through the DevTools protocol (`Fetch.fulfillRequest` with a cut JSON body,
`Fetch.failRequest` for a lost connection):

- for a body cut short and for a lost connection: a list failing once is asked again and
  shown; failing three times ends in the sentence about the device and nothing is handed
  on; a command failing is not sent again and its message says to look whether it was
  done;
- the artwork list as the page loads it (`loadArtwork()`): cut short once, the list is
  shown and nothing is said; cut short every time, the notice is "The device could not
  finish its answer. Try again.".

Run once against the page as it was before (`git show HEAD:ui/web/app.js`, put back
afterwards): it stops at the first new check with "TypeError: Cannot read properties of null
(reading 'history')", the same error as on the board.

Not tested: that `/status` is not asked again on a lost connection (the page's own polling
would make the count unreliable); a real cut answer from the board; another browser than
Chrome (a browser that hands on a body shorter than its announced length gets the same
treatment through the JSON check).

## Regression impact and documentation

- Where the page showed the browser's text after a failed connection ("Failed to fetch"),
  it now shows "The connection to the device was lost. ..."; a GET that meets a lost
  connection is asked twice more before that (2.4 s), the status excepted.
- SOT-NET-004 (the rule and its tests), `docs/API.md` (what a client must do with an answer
  that stops short), `docs/KNOWN_LIMITATIONS.md` (the device side: where an answer can stop
  short, and that the console's count does not include it).
- The firmware embeds `ui/web/` at build time: the board has the old page until it is
  flashed with a build of this commit.

## Traceability

REQ-AUTO-20261208-001 -> SOT-NET-004 -> WORK-000144 -> VER-000160

## Transitions

- 2026-12-09T04:15:10.722799+00:00 created in active by agent-dev-20261208201500-fe188f
- 2026-12-09T04:23:43.749748+00:00 active -> completed by agent-dev-20261208201500-fe188f
