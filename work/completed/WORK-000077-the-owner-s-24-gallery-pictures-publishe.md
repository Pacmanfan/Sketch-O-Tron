# WORK-000077: The owner's 24 gallery pictures published: licence confirmed by the owner, committed and pushed

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-those-images-are-mine-to-publi-req-chat-20261205-013.md
**Requirements:** SOT-GAL-001
**Evidence:** VER-000079
**Test-Run:** 20261205T122036-270036

## Scope

The owner's 24 gallery pictures published: licence confirmed by the owner, committed and pushed

The owner: "those images are mine to publish. commit and push them to the repo as well" (answer to the licence
question of REQ-CHAT-20261205-008, where the 24 pictures were kept out of git).

## Implementation

- `examples/artwork/*.jpeg` (24): committed.
- `.gitignore`: the entry that kept them out removed.
- `examples/gallery/catalog.json`: licence of the 24 "the owner's own; published by the owner (confirmed
  2026-12-05)".
- `examples/gallery/PROVENANCE.md`: the owner's statement recorded, with the note that the Escher-style caution for
  Bird Tessellation was given before it.
- `docs/ART_GALLERY.md`, `docs/KNOWN_LIMITATIONS.md`, `examples/README.md`, `tools/gallery/build_gallery.py`
  (docstring): the "not in the public repository" wording removed.

## Tests

- t2 run 20261205T122036-270036: PASS (static checks, all groups; no code changed).
- `build_gallery.py --confirmed-only`: 39 pictures (all confirmed now).

## Regression impact and documentation

- No code change. The public repository and a fresh clone now build the full 39-picture gallery.

## Traceability

REQ-CHAT-20261205-013 -> SOT-GAL-001 -> WORK-000077 -> evidence (pending)

## Transitions

- 2026-12-05T17:19:53.996697+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T17:29:49.836228+00:00 active -> completed by agent-dev-20261205003406-502352
