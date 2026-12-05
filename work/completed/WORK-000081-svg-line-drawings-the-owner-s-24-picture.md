# WORK-000081: SVG line drawings: the owner's 24 pictures converted and measured on a PC, drawn as their own lines on the device

**Test-Run:** 20261205T140242-602967
**Test-Run:** 20261205T140502-611469
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-the-conversion-from-raster-to--req-chat-20261205-016.md
**Requirements:** SOT-IMG-006, SOT-GAL-007, SOT-UI-012, SOT-GAL-001, SOT-GAL-002, SOT-GAL-003, SOT-GAL-005, SOT-GAL-006, SOT-STO-003
**Decision:** ADR-000213
**Evidence:** VER-000083

## Scope

The owner: the raster-to-line conversion "is not working very well"; support SVG, keep the 24 pictures and
convert them to SVG on the PC, put them on the card, show the originals beside the conversions, iterate and
measure the error, research the best methods. Device side: SVG artworks drawn as their own lines (the Lines
look). Porting the PC algorithm to the firmware is REQ-CHAT-20261205-017; streamed uploads are part of
REQ-CHAT-20261205-018.

## Implementation

- `tools/vectorize/vectorize.py` (new) and its README: ink method (threshold; centre lines by Zhang-Suen
  thinning and staircase-free tracing, spur/speck removal, smoothing, Douglas-Peucker; broad ink as inset
  outline plus hatching), tone method (XDoG lines plus hatched tone layers), one continuous route
  (Chinese postman: MST joins costed by paper crossed, odd ends paired by retracing ink or straight joins,
  Hierholzer walk), parameter search per picture scored by `sot-art-lab score-svg`, outputs
  `examples/gallery/svg/<id>.svg` + `measures.tsv` (24 drawings) and the side-by-side page.
- `tools/art_lab/art_lab.cpp`: `score-svg` (an SVG through the device pipeline and embedded limits),
  precision/recall within 0.5 mm against a full-resolution 4x4 max-pooled reference, chamfer; raster
  analyses skip the vector-only look.
- `core/drawing/svg.*` (new): streaming SVG reader (paths, all commands, curves/arcs flattened, basic shapes,
  transforms; no tree; skipped elements), `renderSvg`, `looksLikeSvg`, `data-sot-order="as-written"`.
- `core/application/pipeline.*`: `vectorSource` strokes fitted inside the margin, clipped, ordered as written
  when marked; Vector refused without a source.
- `core/image/settings.*`, `looks.*`, `convert.cpp`: `Algorithm::Vector` ("SVG lines", Outline only), the
  ninth look Lines (`vectorOnly`, `availableFor`, `lookIndex`).
- `core/storage/filesystem.*`: `MemoryReadStream`, `copyToFile` (pieces through `.tmp`, size checked).
- `core/storage/library.*`: SVG import, `addVectorImage`, `attachSvg`, `openOriginal`, required SVG
  original, copies keep it (4 KB pieces).
- `core/storage/gallery.*`: flag `svg`, `openSvg`.
- `core/application/app.*`: gallery copies with the drawing, looks filtered, older copies upgraded at
  start, SVG uploads saved with Lines, the SVG opened before the card relaxes.
- `core/network/api.cpp`: `vector` field; originals streamed, SVG as `application/octet-stream`.
- `ui/cyd/ui_kiosk.cpp`, `ui_work.cpp`: the look cycle and the algorithm menu offer Lines / SVG lines only for
  an SVG artwork; Lines has no controls.
- `ui/web/app.js`, `index.html`: `.svg` accepted and sent unchanged (size checked), SVG lines only for an
  SVG artwork, only planning parameters shown for it.
- `tools/gallery/build_gallery.py`: copies the drawings, flag `svg`, Lines first, the drawing's minutes.

## Tests

- New: `tests/unit/test_svg.cpp` (12: commands, numbers, curves, shapes/transforms, skipped elements, frame,
  byte-by-byte streaming, bad documents, recognition, pipeline inside the margin, device limits with
  spilling, as-written order); `storage_svg_*` (4), `storage_copy_to_file_streams_in_pieces_and_checks_the_length`,
  `gallery_line_drawings_are_flagged_and_read_as_streams`, `app_gallery_picture_with_lines_is_drawn_from_its_svg_inside_the_margin`,
  `app_gallery_copies_made_before_their_line_drawing_get_it_at_the_next_start`, `app_lines_look_is_refused_for_a_picture_without_svg`,
  `app_svg_upload_is_drawn_as_its_lines`, `api_svg_upload_is_a_vector_artwork_and_its_original_is_never_served_as_svg`,
  `sim_kiosk_an_svg_picture_also_cycles_to_its_lines`, browser test step 10 (SVG upload).
- Updated: `test_looks.cpp` (nine looks), `test_memory.cpp` (a dense SVG through the device heap check),
  `test_image.cpp` (Vector refused by convertImage), shared fixtures (`lineDrawingSvg`, `addGalleryLines`, `readAll`).

## Regression impact and documentation

- Raster pictures: unchanged (eight looks, same pipeline; the image regression suite covers it).
  Gallery format stays 2: older firmware ignores the `svg` flag. The device's first start with the new
  bundle writes 3.5 MB of drawings to the card once.
- Docs: `docs/IMAGE_PROCESSING.md` (SVG import, SVG lines), `docs/API.md` (`vector`, SVG upload, octet-stream
  original, algorithm 7), `docs/ART_GALLERY.md`, `docs/KIOSK.md`, `docs/manual/index.html`,
  `docs/KNOWN_LIMITATIONS.md`, `docs/README.md`, `tools/vectorize/README.md`; ADR-000213 (ADR-000212 amended);
  requirements SOT-IMG-006, SOT-GAL-007 new, SOT-UI-012, SOT-GAL-001..003/005/006, SOT-STO-003 amended.

## Traceability

REQ-CHAT-20261205-016 -> SOT-IMG-006, SOT-GAL-007, SOT-UI-012, SOT-GAL-001, SOT-GAL-002, SOT-GAL-003, SOT-GAL-005, SOT-GAL-006, SOT-STO-003 -> WORK-000081 -> evidence (pending)

## Transitions

- 2026-12-05T19:02:10.371286+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T19:06:17.967124+00:00 active -> completed by agent-dev-20261205003406-502352
