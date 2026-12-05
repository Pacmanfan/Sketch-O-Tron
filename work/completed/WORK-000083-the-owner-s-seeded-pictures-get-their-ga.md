# WORK-000083: The owner's seeded pictures get their gallery line drawings

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-05-i-would-like-to-try-to-use-one-req-chat-20261205-020.md
**Requirements:** SOT-GAL-005
**Decision:** ADR-000213
**Evidence:** VER-000085

## Scope

After the board was flashed with the firmware of c9e093d and the gallery with the
24 line drawings was copied to the card (2026-12-05), only the newly added starter
Stone Bridge had its drawing. The owner's 22 other pictures (art-0006..art-0028)
had been seeded by an older firmware from the gallery's own 160-px PNG files with
`importImage`: original `png`, no `gallery:<id>` link. The start-time upgrade of
REQ-CHAT-20261205-016 only covers linked copies without an original, so it passed
them by. Such a picture is now recognised (same name, same size, same stored
picture within 4 grey levels on average), linked and given its drawing.

## Implementation

- `core/application/app.cpp`, `app.h`: `linkSeededGalleryPictures()` runs before the
  existing upgrade loop at start; it pages the gallery 16 records at a time and, for each
  picture with a line drawing, links an unlinked raster artwork of the same name and size
  whose stored picture matches (`sameStoredPicture()`: both 160-px grey images loaded
  briefly, mean absolute difference <= 4, under `SOT_GUARD`). The existing loop then
  attaches the SVG and saves the Lines look, as for any copy made before its drawing.
- `core/storage/library.cpp`, `library.h`: `Library::dropOriginal()` forgets a raster
  original (record first, then the file); an SVG original is never dropped.

## Tests

- `app_pictures_seeded_from_the_gallery_files_get_their_line_drawing` (integration): a
  seeded PNG picture gets linked, its PNG gives way to the SVG, Lines is its look, it is
  drawn from the SVG inside the 20-unit margin; a same-name different picture, a
  same-picture different name and a picture whose gallery entry has no drawing keep their
  PNG; a restart changes nothing more.
- `storage_drop_original_forgets_a_raster_original_but_never_an_svg` (unit).
- **Test-Run:** 20261205T143910-713955 (t2, PASS: unit 178, integration 73, simulator 32,
  image regression 4, web 20, firmware build).

## Regression impact and documentation

- Start-up only: one pass over the unlinked raster pictures; a picture linked once is
  skipped afterwards. Pictures of the owner's own are matched only when name, size and
  picture all agree.
- The matched pictures lose their on-board PNG original (the gallery and
  `examples/artwork/` keep it); the owner's request was that these 24 be their line drawings.
- `firmware.bin` 2,059,360 B (+2,848 B over 8240941's 2,056,512 B; app partition 2,097,152 B).
- Documentation: SOT-GAL-005 (`docs/requirements/sketch_o_tron.md`), `docs/ART_GALLERY.md`.
- Board: flashing and the boot check need the owner's machine; recorded in the evidence.

## Traceability

REQ-CHAT-20261205-020 -> SOT-GAL-005 -> WORK-000083 -> evidence (pending)

## Transitions

- 2026-12-05T19:39:05.676825+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T19:40:56.511918+00:00 active -> completed by agent-dev-20261205003406-502352
