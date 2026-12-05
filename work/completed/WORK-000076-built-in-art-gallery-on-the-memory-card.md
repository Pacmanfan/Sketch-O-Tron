# WORK-000076: Built-in art gallery on the memory card: the owner's pictures labelled, vector art, showcase and calibration, measured looks and difficulty, simple-mode Gallery screens

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-i-have-added-new-artwork-in-th-req-chat-20261205-008.md
**Requirements:** SOT-GAL-001, SOT-GAL-002, SOT-GAL-003, SOT-GAL-004, SOT-GAL-005, SOT-GAL-006
**Evidence:** VER-000078
**Test-Run:** 20261205T115748-202702
**Decision:** ADR-000212

## Scope

Built-in art gallery on the memory card: the owner's pictures labelled, vector art, showcase and calibration, measured looks and difficulty, simple-mode Gallery screens

The owner added 24 pictures to `examples/artwork/` ("identify and label each image, use these images as default
artwork") and asked for the built-in gallery prompt (`docs/ART_GALLERY_PROMPT.md`) to be carried out.

## Implementation

- **Content (SOT-GAL-001).** The 24 pictures identified and renamed by subject; `examples/gallery/catalog.json` (39
  pictures, 10 categories: Animals, Nature, Plants & Shells, Buildings, Space, Machines, Faces, Geometric,
  Algorithm Showcase, Calibration & Test); `examples/gallery/make_art.py` writes the vector art (F-1 jet, mandala,
  spirograph, cafe wall, six calibration charts) and three generated pictures; `examples/gallery/PROVENANCE.md`.
  The owner's 24 pictures have no recorded licence: they are git-ignored (`.gitignore`) until the owner confirms
  it, the builder leaves out a picture whose file is missing, and published screenshots use `--confirmed-only`.
- **Builder.** `tools/gallery/build_gallery.py`: stored 160 px grey PNGs, 64 x 48 thumbnails, `index.tsv`
  format 1, the analysis report; `--copy-to`, `--confirmed-only`.
- **Measurement (SOT-GAL-006).** `tools/art_lab/art_lab.cpp` (`sot-art-lab`, CMake target): every look through the
  device's pipeline for the owner's machine, rendered as the stylus line, scored 50 x structure + 50 x tone;
  three best looks recommended; difficulty from Line-art movements and Photo minutes (15 easy, 12 medium,
  12 advanced on the full set).
- **Reader (SOT-GAL-002).** `core/storage/gallery.*`: streamed index parse, 16 bytes per picture, pages, pictures
  and thumbnails read when shown, bad records skipped and named, never writes.
- **Application (SOT-GAL-003, -005).** `Application::gallery()`, `useGalleryPicture` (copy through the normal
  import, `parentId gallery:<id>` via the new `Library::setParent`, recommended look saved, copy reused),
  starter seeding once (`/cfg/seeded-gallery`, cleared by a factory reset; samples unless the gallery has
  starters; a passing failure retried).
- **Touchscreen (SOT-GAL-004).** `ui/cyd/ui_kiosk.cpp`, `ui.h`, `ui.cpp`: `Screen::KioskGallery` (subjects 3 x 2,
  pictures 2 x 2 with thumbnail, name, difficulty, one picture with description and looks, Next: Style); Gallery
  and Phone buttons on the Picture screen and the empty-library screen; not rebuilt on every state change.
- **Simulator tools.** `sketch-o-tron-sim screenshots --gallery DIR` shoots the gallery screens; the phone tap of
  the screenshot tour moved to the new Phone button.

## Tests

- t2 run 20261205T115748-202702: PASS (FLAKY listed): unit 159, integration 66, simulator 31, browser 18, image
  regression 4, firmware build, audits. `sim_kiosk_tapping_the_picture_cycles_the_looks` (background previews,
  rapid taps) failed in the shard and passed alone, as in run 20261205T111435-4177802 of REQ-CHAT-20261205-009:
  EXPECTED / PRE-EXISTING; it passed 5 of 5 alone.
- New: `gallery_index_gives_categories_pages_pictures_and_starters`, `gallery_damaged_records_are_skipped_and_named`,
  `gallery_missing_foreign_or_newer_index`, `gallery_holds_little_and_reads_records_when_asked` (unit);
  `app_gallery_starters_become_the_default_pictures_once`,
  `app_gallery_picture_is_used_through_a_copy_and_the_bundle_never_changes` (integration);
  `sim_kiosk_gallery_by_touch_categories_pictures_and_on_to_style`,
  `sim_kiosk_gallery_without_a_card_folder_says_how_to_add_it` (simulator); `writeTestGallery` fixture.
- Updated: the phone taps of the kiosk simulator tests (Phone button).
- `python3 tools/gallery/build_gallery.py`: 39 pictures, about 400 KB; `--confirmed-only`: 15 pictures, 81 KB.
- Screens reviewed in `sketch-o-tron-sim screenshots --gallery` (both bundles).
- On the board: after flashing and copying the bundle to its card (recorded with the flash).

## Regression impact and documentation

- The Picture screen's "From phone" became two buttons, Gallery and Phone; other screens unchanged. Without a
  gallery the device behaves as before (samples on a new store).
- Documentation: `docs/ART_GALLERY.md` (new), ADR-000212, SOT-GAL-001..006 and the manifests, `docs/KIOSK.md`,
  `docs/manual/index.html` (step 1 gallery, phone, memory card, troubleshooting) and `build_manual.py`,
  `docs/GALLERY.md`, `docs/KNOWN_LIMITATIONS.md` (gallery; joining lines brought up to date with the movement
  planner), `docs/README.md`, `README.md`, `examples/README.md`, screenshots in `docs/manual/img/` and
  `docs/images/kiosk/`.

## Traceability

REQ-CHAT-20261205-008 -> SOT-GAL-001, SOT-GAL-002, SOT-GAL-003, SOT-GAL-004, SOT-GAL-005, SOT-GAL-006 -> WORK-000076 -> evidence (pending)

## Transitions

- 2026-12-05T16:58:49.317981+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T16:59:29.443042+00:00 active -> completed by agent-dev-20261205003406-502352
