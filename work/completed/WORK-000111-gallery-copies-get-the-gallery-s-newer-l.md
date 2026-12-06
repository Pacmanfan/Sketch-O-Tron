# WORK-000111: Gallery copies get the gallery's newer line drawings; build/gallery rebuilt; the largest drawing under the device limits

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-gallery-pictures-on-the-board--req-chat-20261206-002.md
**Requirements:** SOT-GAL-005
**Evidence:** VER-000117

## Scope

Item 4 of the coordinator's board report on 214c9e0: the owner's 24 pictures on the board carry SVGs attached from the
card's gallery (REQ-020/021) made by the old vectorizer and drawn as written (Celtic Knot with its own settings: 17,154
movements, exactly as before); build/gallery was stale (Dec 5 23:15, before 214c9e0); the board only attached an SVG to
a linked artwork without one. Needed: rebuild build/gallery; replace a linked artwork's SVG when the card's gallery
holds a different one, keeping its settings, with a log line and a test; check the new SVG sizes (3.6 -> 7.4 MB)
against the device's limits and test the largest under the embedded limits.

## Implementation

- `core/application/app.cpp/.h`: `Application::refreshGalleryLineDrawings()`, called after the gallery's
  attachments at start: a gallery copy drawn from its gallery picture's SVG (`isVector()`) whose gallery SVG differs gets
  it through `Library::replaceSvg`, its record and settings untouched; log Info "The line drawing of '<name>' (<id>)
  was replaced by the gallery's newer one (<old> -> <new> bytes); its look and settings are kept", Warn when it could not
  be copied (kept, tried again). Another size is seen at every start (two stream sizes a copy); the same size is compared
  byte by byte (512-byte pieces) once for each gallery index: `/cfg/gallery-lines` keeps the index's fingerprint once
  every copy was compared.
- `core/storage/gallery.cpp/.h`: `Gallery::fingerprint()`, the CRC-32 of the index's lines as read.
- `core/storage/library.cpp/.h`: `Library::replaceSvg` (copyToFile: written beside, renamed over; the old one stays on failure).
- No format change: the gallery index stays format 2, the artwork record unchanged.
- `build/gallery` rebuilt with `python3 tools/gallery/build_gallery.py --lab build/willow-crash/sot-art-lab`
  (39 pictures, 8,180 KB; its 24 SVGs byte-identical to examples/gallery/svg; analysis in build/gallery-analysis).
  For the owner to copy to the card (`--copy-to <card>`); not committed (build output).

## Tests

- `tests/integration/test_app.cpp`: `app_gallery_copies_get_the_gallery_s_newer_line_drawing_and_keep_their_look`
  (another size: replaced, look Pattern kept, the same artwork, one log line; next start untouched; same size with the
  index unchanged: not compared; with the rebuilt index: replaced, then untouched) and
  `app_largest_gallery_line_drawing_is_drawn_under_the_device_limits` (the largest SVG of examples/gallery/svg, found at
  run time: Celtic Knot, 731,998 bytes of 7,447,317 for the 24; copied whole, drawn in the Lines look with
  `ResourceLimits::embedded()`: 23,076 points, 46,153 path bytes, inside a 20-unit margin).
- **Test-Run:** 20261206T044254-144651 (t2 PASS: 243 unit, 88 integration, 35 simulator, 4 regression, 28 browser,
  firmware build, audits); `python3 firmware/build_check.py cyd-i2c100`: PASS.

## Regression impact and documentation

- Start-up: after a new gallery is copied, the first start copies every changed drawing into the library on the card
  (7.4 MB once for the remade 24); later starts read two file sizes a copy. The SVG is read as a stream as before.
- Documentation: SOT-GAL-005 extended; docs/ART_GALLERY.md (a newer gallery's drawings; the largest drawing's size).
- Not measured on the board: the start-up time of the replacement and the Lines time of the remade drawings.

## Traceability

REQ-CHAT-20261206-002 -> SOT-GAL-005 -> WORK-000111 -> VER-000117

## Transitions

- 2026-12-06T09:42:43.306845+00:00 created in active by agent-dev-20261206000835-7a5092
- 2026-12-06T09:46:20.385726+00:00 active -> completed by agent-dev-20261206000835-7a5092
