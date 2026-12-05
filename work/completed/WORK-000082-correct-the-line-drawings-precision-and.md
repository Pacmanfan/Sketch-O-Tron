# WORK-000082: Correct the line drawings' precision and recall minima in the documents

**Test-Run:** 20261205T140847-628109
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-05-the-documentation-of-the-galle-req-chat-20261205-019.md
**Requirements:** SOT-GAL-007
**Decision:** ADR-000213
**Evidence:** VER-000084

## Scope

Correct the line drawings' precision and recall minima in the documents

## Implementation

- `tools/vectorize/README.md`, `docs/ART_GALLERY.md`, `docs/requirements/sketch_o_tron.md` (SOT-GAL-007 verification), `evidence/VER-000083-work-000081-pass.md` (marked as corrected): precision >= 0.958 (impossible-triangle) and recall >= 0.946 (seashell), the values of `examples/gallery/svg/measures.tsv`, instead of >= 0.96 / >= 0.95, which were the search log's two-decimal display rounded up. Commit c9e093d's message keeps the rounded values; this correction supersedes it.

## Tests

- Documentation only: the t2 tier's audits (doc_integrity, drift, invariants); the values checked against `examples/gallery/svg/measures.tsv` with a one-line script (min precision 0.958, min recall 0.946, mean accuracy 94.55).

## Regression impact and documentation

- None outside the corrected statements; no code changed.

## Traceability

REQ-CHAT-20261205-019 -> SOT-GAL-007 -> WORK-000082 -> evidence (pending)

## Transitions

- 2026-12-05T19:08:28.710097+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T19:08:57.739963+00:00 active -> completed by agent-dev-20261205003406-502352
