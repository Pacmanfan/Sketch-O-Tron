# WORK-000046: Name label: owner chose Racing Sans One

**Test-Run:** 20261201T223622-1050327
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-01-alright-i-like-the-bottom-one--req-chat-20261201-002.md
**Requirements:** SOT-MECH-008
**Evidence:** VER-000048

## Scope

Owner, 2026-12-01, after seeing the six name-label options of REQ-CHAT-20261201-001
(listed 1-6 and shown in a column, Racing Sans One last): "alright, I like the bottom
one. Give me the STL file for it".

- Make Racing Sans One the label in the assembly (`label_option`).
- Hand over its STL, checked printable.

## Implementation

- **`config.scad`:** `label_option` = "racing" (was "righteous"). The assembly, the
  front-wall previews and the body / clamp-frame interference checks now use it. The
  other five options stay exported and checked on the wall.
- **`modules/name_label.scad`, `slabs()`:** each slab outline is closed by
  `label_close` = 0.005 mm after its inset (out, then back in, both mitred; the
  outline is unchanged).
  - Found while checking the STL: `CONCEPT_name_label_racing.stl` had one edge
    shared by four faces. Racing Sans One's "3" carries a contour of no area that
    touches its own outline.
  - A single closing before the insets fixed that edge, but moved the 0.07 mm inset
    of the letter tops onto a pinch at the S's tail (3 edges). Closing after every
    inset fixes both.
  - All six label STLs: every edge is shared by exactly two faces.
  - Sizes and volumes are unchanged (racing 102.39 x 21.58 x 2.20 mm, 2074 mm3).
- **Docs:**
  - SOT-MECH-008 gets a "Chosen" item, and the Requests line lists REQ-CHAT-20261201-002.
  - print_guide: print `name_label_racing`; it is marked chosen in the options table.
  - design_notes and assembly (step 2) name the chosen option.
- **Generated:** clearance_report (required hit 8.5 -> 4.2 mm3 with the racing
  label), parts_manifest (label STL hashes), assembly previews, detail_label, part and
  options previews, side and top drawings.

## Tests

- `python3 hardware/cad/build.py check`: PASS.
  - 121 checks; 94 pairs clear, 2 intended contacts.
  - 13 of 13 required hits; name_label_high vs label_keepout 4.2 mm3.
  - 3 of 3 printed parts unchanged.
  - name_label (racing) CLEAR of body and frame_clamped; all six options CLEAR of label_keepout.
- `build.py parts`, `views` and `drawings`: PASS.
- `label_fit.py --check`: the table matches a fresh fit.
- Edge-manifold check of the six label STLs (scratch script, tmp/label/pinch/stlcheck.py):
  0 edges not shared by exactly two faces.
- `scripts/run_tests.py --tier t2`: PASS.

## Regression impact and documentation

- No printed part changes: the body, clamp screw and foot are frozen and unchanged.
  The label is a new, separate, glued-on part.
- The closing in `slabs()` changes every label option by no more than 0.005 mm.
- Pre-existing, outside this request: other exported STLs also have edges not shared
  by exactly two faces (knob_gear 1764, coupon_gear_mesh 1792, pinion_cap 483,
  gear_cover 24, main_body 17, pressure_foot 10, coupon_snap 2). Reported to the
  owner; not changed here.

## Traceability

REQ-CHAT-20261201-002 -> SOT-MECH-008 -> WORK-000046 -> evidence (pending)

## Transitions

- 2026-12-02T03:22:38.097695+00:00 created in active by agent-dev-20261201222232-192f06
- 2026-12-02T03:36:52.678309+00:00 active -> completed by agent-dev-20261201222232-192f06
