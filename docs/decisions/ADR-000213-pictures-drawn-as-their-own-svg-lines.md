# ADR-000213: Pictures drawn as their own SVG lines, made and measured on a PC

**Status:** ACCEPTED
**Date:** 2026-12-05
**Type:** architecture (image input, storage, application, touchscreen and browser UI, tools)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-IMG-006, SOT-GAL-007 (new); SOT-UI-012, SOT-GAL-001, SOT-GAL-002, SOT-GAL-003, SOT-GAL-005, SOT-GAL-006, SOT-STO-003 (amended)
**Request:** REQ-CHAT-20261205-016
**Supersedes in part:** ADR-000212, its rejection of "an SVG renderer on the device"

## Context

The owner: "The conversion from raster to line is not working very well. We need to
support SVG images, and have a set of default SVG images ... convert [the 24 pictures I
provided] to SVG, upload them to the card ... I think we can do a better job
pre-converting the images to SVG on this computer ... measure error to ensure the
conversion process is accurate."

The device converts a picture of at most 160 pixels on its long side (the stored size,
SOT-STO-003) into strokes with the raster looks. Every look starts from those pixels,
so a fine ink drawing loses its lines before any look draws them, and a thin line
traced as an outline is drawn twice (once along each edge). ADR-000212 rejected an
SVG renderer on the device because the gallery prompt forbade one.

## Decision

1. **Line drawings are made on a PC.** `tools/vectorize/vectorize.py` converts each
   picture at full resolution: centre lines for thin ink (thinning, tracing, spur
   removal, smoothing, simplification), outlines filled with hatching for broad ink,
   and lines from an extended difference of Gaussians with hatched tone layers for
   shading. It routes the strokes as one continuous line (a Chinese-postman tour that
   joins strokes over the least paper and retraces ink already drawn where it can). It
   searches the parameters per picture, scoring every candidate through the device's own
   pipeline (`sot-art-lab score-svg`). The results are committed as
   `examples/gallery/svg/<id>.svg` with their measures in `measures.tsv`.
2. **The device reads SVG as strokes, not as a picture.** `core/drawing/svg.*`
   streams the document once, in document order. It builds no tree and keeps one shape's
   points at a time. Shapes and transforms become strokes for the existing planner. The
   path, job, motion engine and controls are the same as for any conversion. There is no
   second drawing engine and no fill or stroke-width rendering. A root carrying
   `data-sot-order="as-written"` is drawn in document order and direction, so the
   PC's route is kept; any other SVG is ordered by the planner.
3. **An SVG is an artwork with its lines.** Importing one (browser upload, or
   `Library::addVectorImage` for a gallery copy) stores the SVG as the artwork's
   original. For an SVG the original is required, not optional. The stored picture and
   thumbnail are its lines drawn one pixel wide. The algorithm `vector` ("SVG lines")
   draws the original's lines. The ninth look, **Lines**, uses it and is offered only for
   such an artwork. Every other look converts the stored picture as before, and `vector`
   is refused for an artwork without an SVG. The SVG is copied in 4 KB pieces through a
   temporary file (`copyToFile`), never held whole.
4. **The gallery carries the drawings in format 2.** `build_gallery.py` copies
   `<id>.svg` into the bundle, adds the flag `svg` to the record, recommends `lines`
   first and gives that drawing's minutes. Firmware that predates the flag ignores
   unknown flags and shows the pictures as before, so the format stays 2. A copy of a
   flagged picture gets its SVG. A copy made earlier, without an original of its own,
   gets it once at the next start, and its conversion becomes Lines. A look chosen
   afterwards is kept.
5. **The original is never served as an image.** `GET /artworks/{id}/original`
   streams an SVG as `application/octet-stream`. A browser therefore never runs script
   an uploaded SVG may carry from the device's address.
6. **Uploads.** The browser sends an SVG unchanged (no reduction). The device's
   upload limit (64 KB, bodies held in memory) applies. Larger drawings reach the
   device through the gallery on the card.

## Rejected

* **Better raster tracing on the device:** it starts from 160 pixels and has no time to
  search or measure. Bringing the PC algorithm to the firmware is REQ-CHAT-20261205-017.
* **Rasterizing SVG on the device and converting the pixels:** it would bring back the
  loss the owner described.
* **Bundle format 3:** older firmware refuses an unknown format and would lose the
  whole gallery. A flag it ignores keeps the pictures working.
* **Holding the SVG in memory or parsing it into a tree:** the gallery's drawings are up
  to about 370 KB, against a heap of about 87 KB with Wi-Fi on.
* **Serving the SVG as `image/svg+xml`:** script in an uploaded file would run with the
  device's origin.

## Consequences

* A gallery copy with its drawing takes about 20–370 KB more of the card (3.5 MB for the
  24 drawings). The first start after the new bundle is copied writes that once.
* An SVG upload larger than 64 KB is refused until uploads are streamed (REQ-CHAT-20261205-018).
* The PC tool needs numpy, SciPy, OpenCV and Pillow. The device and the tests need none of them.
