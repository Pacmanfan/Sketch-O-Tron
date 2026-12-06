# WORK-000100: Three looks: Lines, Pattern and Crosshatch; pictures saved with a retired look open on Lines

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-it-would-also-be-great-if-weco-req-chat-20261205-017.md
**Requirements:** SOT-UI-012, SOT-CFG-001, SOT-GAL-006
**Evidence:** VER-000109

## Scope

Three looks: Lines, Pattern and Crosshatch; pictures saved with a retired look open on Lines

**Decision:** ADR-000218

## Implementation

- `core/image/looks.*`: three looks (Lines, Pattern, Crosshatch); `retiredLook()` and
  `isRetiredLookKey()` recognise the six retired ones.
- `core/storage/library.*`: artwork metadata format 2 (`kArtworkMetaVersion`); a version 1
  picture saved with a retired look opens on Lines.
- `tools/gallery/build_gallery.py`: recommends only the three looks; difficulty measured on
  Lines and Pattern (thresholds fitted to the earlier labels: 37 of 39 kept); `build/gallery`
  rebuilt (14 easy, 11 medium, 14 advanced; Lines first for 35 pictures).
- `simulator/src/tools.cpp`, `docs/manual/build_manual.py`: two look screenshots
  (Pattern, Crosshatch); the retired looks' images removed.
- The retired algorithms stay for the full mode (about 14 KB of flash, 32 B of static RAM).

## Tests

- `tests/unit/test_looks.cpp`: `looks_are_lines_pattern_and_crosshatch_in_order`,
  `looks_retired_ones_are_recognised_and_no_longer_offered`,
  `looks_a_picture_saved_with_a_retired_look_opens_on_lines`.
- `tests/simulator/test_simulator.cpp`: the Style screen cycles the three looks; a gallery
  naming only retired looks suggests none; an SVG picture cycles to its lines.
- `tests/integration/test_app.cpp`: an older gallery's copy opens on Lines.

**Test-Run:** 20261205T232235-2857388

## Regression impact and documentation

- The Style screen, gallery suggestions, saved pictures of version 1 metadata.
- Documentation: `docs/KIOSK.md`, `docs/ART_GALLERY.md`, `docs/GALLERY.md`,
  `docs/IMAGE_PROCESSING.md`, `docs/KNOWN_LIMITATIONS.md`, `docs/manual/index.html`;
  requirements SOT-UI-012, SOT-CFG-001, SOT-GAL-006; ADR-000218.

## Traceability

REQ-CHAT-20261205-017 -> SOT-UI-012, SOT-CFG-001, SOT-GAL-006 -> WORK-000100 -> evidence (pending)

## Transitions

- 2026-12-06T02:43:11.083018+00:00 created in active by agent-dev-20261205143522-fd5e1a
- 2026-12-06T04:24:18.865384+00:00 active -> completed by agent-dev-20261205143522-fd5e1a
