# WORK-000045: Name label: Sketch-O-Tron 3000 in 1950s lettering on a joined backing, six font options

**Test-Run:** 20261201T201427-627988
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-01-design-a-3d-printed-name-label-req-chat-20261201-001.md
**Requirements:** SOT-MECH-008
**Evidence:** VER-000047

## Scope

Owner, 2026-12-01:
- a 3D printed label for the machine, in a very 1950s retro font that is still readable;
- "Sketch-O-Tron" on the first line and "3000" centred on the second;
- on a thin backing that holds all the letters together;
- colour set by height, so the letters contrast with the backing;
- several font options, designed and shown;
- it fits below the SD card and above the barrel jack and power switch, about 100 mm long.

## Implementation

- **Requirement:** SOT-MECH-008 (new) in `docs/requirements/sketch_o_tron_mechanical.md`; manifest line updated.
- **Fonts** (`hardware/cad/fonts/`): Lobster, Pacifico, Oleo Script Bold, Shrikhand, Righteous, Racing Sans One.
  - All SIL OFL 1.1, unchanged from the Google Fonts repository, each with its `OFL.txt`; `fonts/README.md`.
  - Shortlisted from 18 retro faces rendered side by side. Rejected: Atomic Age (T and r unreadable); Damion, Grand Hotel (strokes too fine).
- **`modules/name_label.scad`:**
  - Letters: two text lines, each with its ink centred.
  - Backing: offset closing (label_join 2.0) of the letters plus label_margin 1.2, then `fill()`, so it is one piece.
  - Stepped profile: 0.3 mm chamfer at the bed face, 0.8 mm round on the backing's front edge, 0.2 mm round on the letter tops.
  - `name_label_mounted()`: on the front wall at y_front.
  - `label_keepout()`: the microSD finger recess and the opening's rim, the jack nut and the switch nut, and the flat wall's edges, each grown by label_clr 1.0.
- **`config.scad`:**
  - Label section: label_option, label_len_max 100, label_line2 0.8, label_back_t 1.2, label_letter_h 1.0, label_margin, label_join, label_gap, label_edge_r, label_letter_r, label_foot_ch, label_clr.
  - The `label_options` table.
  - Preview colours c_label_back and c_label_text.
- **`label_fit.py` (new):**
  - Exports each line and the keep-outs from OpenSCAD.
  - With shapely, finds the longest "Sketch-O-Tron" up to 100 mm whose backing clears the keep-outs with 0.2 mm to spare up and down, and centres it in that room.
  - `--write` writes the table; `--check` compares it with a fresh fit.
- **Results (length x height):**
  - Lobster 77.9 x 22.4, Pacifico 77.9 x 23.5, Oleo 93.4 x 23.1.
  - Shrikhand 102.4 x 20.0, Righteous 102.4 x 22.7, Racing 102.4 x 21.6.
  - All 2.2 mm thick.
  - The scripts are shorter: their capitals reach the microSD recess first.
- **`main.scad`:** parts `name_label_<key>` (via label_key()) and the view `label_options`.
- **`complete_assembly.scad`:** the label on the front wall (label_option, now Righteous, until the owner chooses).
- **`interference.scad` / `build.py`:**
  - Solids: name_label, name_label_high, label_keepout.
  - CLEAR: name_label vs body and frame_clamped; each option vs label_keepout.
  - HIT: name_label_high vs label_keepout.
  - PARTS gains the six label options, read from config.scad.
  - VIEWS: detail_label and label_options.
- **`report.scad`:**
  - Info row for backing and letter thickness.
  - Checks: colour change on a 0.2 mm layer, letters at least 4 layers, chamfer plus round fit the backing, letter round at most 0.4.
  - Info row per option.

## Tests

- `python3 hardware/cad/build.py check`: PASS.
  - 121 checks passed, 0 failed; 94 pairs clear; 2 intended contacts; 13 of 13 required hits; 3 of 3 printed parts unchanged.
  - New label pairs: all six options CLEAR of the keep-outs; default CLEAR of body and frame; name_label_high HIT, 8.5 mm³.
- `python3 hardware/cad/build.py parts`: PASS. Every part exported, including six `CONCEPT_name_label_<key>.stl`; frozen parts as printed.
  - Label STLs stand on the bed (Z 0 to 2.20).
- `python3 hardware/cad/build.py views` and `drawings`: PASS (foreground, one after another).
- `python3 hardware/cad/label_fit.py --check`: the table matches a fresh fit.
- t2 run 20261201T201427-627988: PASS.

## Regression impact and documentation

- **Printed parts:** nothing to reprint. The label is a new part, glued on; body, clamps, gears, covers and caps are unchanged (frozen hashes PASS).
- **Previews:** the assembly views show the label on the front wall.
- **Documentation:**
  - print_guide (orientation row, colour change at 1.2 mm, options table);
  - assembly (gluing it after the nuts);
  - design_notes (name label section);
  - CAD README; exports README; fonts/README;
  - clearance report and parts manifest regenerated.
- **Open:** the owner chooses one option; label_option then names it. The jack and switch nut sizes are still placeholders: a bigger nut takes some of the 1 mm clearance.

## Traceability

REQ-CHAT-20261201-001 -> SOT-MECH-008 -> WORK-000045 -> VER-000047

## Transitions

- 2026-12-02T01:14:06.074448+00:00 created in active by agent-dev-20261201195455-dec200
- 2026-12-02T01:15:10.638516+00:00 active -> completed by agent-dev-20261201195455-dec200
