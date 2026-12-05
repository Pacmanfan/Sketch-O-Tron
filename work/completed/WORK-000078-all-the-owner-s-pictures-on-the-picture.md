# WORK-000078: All the owner's pictures on the Picture screen from the card: starters added per id at every start, gallery format 2 read without decoding

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-where-are-all-the-other-images-req-chat-20261205-015.md
**Requirements:** SOT-GAL-002, SOT-GAL-005, SOT-STO-003
**Evidence:** VER-000080
**Test-Run:** 20261205T125456-370949

## Scope

The owner asked for all their pictures on the memory card and on the Picture
screen. The 17 remaining owner pictures are now starters, and the card's
contents decide what the device shows: no new firmware is needed for new
pictures.

On the board the first attempt showed four defects, all fixed here:
1. Starters were added only once (one `/cfg/seeded-gallery` mark), so a
   newer gallery's new starters never arrived.
2. `Library` dropped `parent_id` "gallery:<id>" on load, because the id check
   refused the colon. Copies lost their link at restart, and choosing a
   starter again made a second copy.
3. One 160 x 160 PNG (Stone Bridge) failed to decode at start for want of
   memory. The device reported it as a damaged file.
4. `GET /artworks` answered out_of_memory with 28 artworks: the whole list
   was built as one JSON tree.

## Implementation

- `examples/gallery/catalog.json`: `starter` on all 24 owner pictures (25 starters with the F1 jet).
- `core/application/app.cpp`: `seedArtwork()` adds every starter not yet
  added and records the ids in `/cfg/gallery-starters`.
  - A copy already in the library counts as added, so a store with the old
    mark gets only what it lacks; the old mark is removed.
  - A starter that could not be added is not recorded and is retried at the
    next start; a full card stops the loop.
  - `galleryCopy()` reads the stored picture and adds it (`Library::addImage`) without decoding.
- `core/storage/library.cpp/.h`:
  - `parent_id` "gallery:<id>" is kept on load.
  - `writeGrayFile`/`readGrayFile` are exposed for the gallery.
- `core/storage/gallery.cpp/.h`: bundle format 2.
  - `<id>.gray` and `<id>.t.gray` are in the stored image format; the size
    is checked from the file length before anything is allocated.
  - Format 1 (PNG) is refused with "build it again and copy it".
  - `readPicture` is removed; `loadThumb` takes no limits.
- `core/image/decode.cpp`: stb's allocations are counted per thread, so a
  decode that fails for want of memory returns OutOfMemory with that message.
- `core/network/api.cpp`: `GET /artworks` and `GET /jobs` are written as text one entry at a time (`jsonList`).
- `ui/cyd/ui_kiosk.cpp`: the thumbnail call follows the new `loadThumb`.
- `tools/gallery/build_gallery.py`: writes format 2 (`gray_bytes`: "SOTG", width and height, pixels, zlib CRC-32).
- `tools/art_lab/art_lab.cpp`: reads `<id>.gray` (else `<id>.png`).

## Tests

- `app_gallery_starters_become_the_default_pictures_once` is extended:
  - new starters arrive at a later start; a deleted one stays deleted;
  - a store with only the old mark gets just the starters it lacks, and the
    old mark is removed;
  - a copy keeps its link after a restart, and choosing it again reuses it;
  - a damaged starter is not recorded and is added once the file is good.
- `gallery_*` unit tests use format 2:
  - a picture or thumbnail too large is refused (TooLarge);
  - a PNG named `.gray` is refused (Corrupt);
  - a format-1 index is refused ("older format");
  - a version-3 index is refused.
- `api_lists_every_artwork_of_a_full_library` (new): 64 artworks are listed,
  each as its own document without settings; an empty filter gives
  `{"artworks":[]}`; the jobs list parses.
- The fixture `writeTestGallery` writes format 2.

## Regression impact and documentation

- **Affected:** any card with a format-1 gallery. It must be rebuilt and
  copied (`build_gallery.py --copy-to`); the device logs and shows the
  reason until then.
- **Unchanged:**
  - the artworks and jobs lists are byte-for-byte the same documents;
  - user uploads still go through the PNG/JPEG decoder.
- **Docs updated:**
  - SOT-GAL-002, SOT-GAL-005 and SOT-STO-003;
  - ADR-000212 items 1, 2, 3 and 8, plus a Revisions section;
  - `docs/ART_GALLERY.md`: format 2, default pictures, and adding pictures
    without new firmware;
  - the manual's section on the gallery card.

## Gate record repair (operator-approved, 2026-12-05)

The gate passed on run 20261205T124815-350070 and the work was completed.
Then `ui/cyd/ui_kiosk.cpp` turned out to be missing from the owned paths: its
one-line `loadThumb` call was changed for format 2 without being registered.
It was adopted, and the gate was re-run before the tests. That appended a
FAIL entry ("code changed after the test run").

With the work completed, the drift audit fails while the latest gate entry is
not PASS, and the gate runs that audit itself, so no re-run could pass. With
the operator's approval, the FAIL entry (17:50:05Z) was removed from
`evidence/gates/WORK-000078.json`. The tests were then re-run on the current
code: t2 run 20261205T125456-370949 passed, with its record in
`evidence/VER-000080/`. The gate was then recorded again.

## Traceability

REQ-CHAT-20261205-015 -> SOT-GAL-002, SOT-GAL-005, SOT-STO-003 -> WORK-000078 -> evidence (pending)

## Transitions

- 2026-12-05T17:45:12.674269+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T17:49:51.466319+00:00 active -> completed by agent-dev-20261205003406-502352
