# Sketch-O-Tron V1 — attachment CAD (OpenSCAD), revision 2

A parametric model of a low-profile attachment, lowered onto the knobs and clamped to the toy, that turns the
two knobs of an unmodified Etch A Sketch lying flat on a table: two stepper
motors in front of the toy, a printed herringbone-gear pair
per knob, the CYD touchscreen lying flat between the motors, switch and
barrel jack in the front wall.

**Status: concept.** The model renders, every printed part exports, and the
clearance, gear-mesh and interference checks pass — against dimensions of
which only the motors, the switch hole and the jack hole come from the
owner. The toy and the board come from third-party models. **Do not print
parts to fit from this yet**: print the test coupons and take the
measurements in `documentation/dimensions.md` first. The owner has printed
the body, the clamp screws and the feet (`frozen_parts.json`), built the
electronics and run the motors on the toy (`docs/PERFORMANCE.md`).

**Building one:** the step-by-step build guide with the bill of materials is
`docs/build/index.html`.

![assembly](exports/previews/assembly.png)

Revision 2 replaces the first concept (belt drive, tilted console, clips;
commit `3c8ce60`) as required by `docs/PHYSICAL_DESIGN_SPEC_REV2.md`.

| | |
|---|---|
| Specification | `docs/PHYSICAL_DESIGN_SPEC.md`, revised by `docs/PHYSICAL_DESIGN_SPEC_REV2.md` |
| Requirements | `docs/requirements/sketch_o_tron_mechanical.md` (SOT-MECH-001..007) |
| Design decisions, validation against the revision's checklist | `documentation/design_notes.md` |
| Dimensions: verified / reference / placeholder, and what to measure | `documentation/dimensions.md` |
| Clearance, gear and interference report (generated) | `documentation/clearance_report.md` |
| Parts to buy, fasteners | `documentation/hardware_requirements.md` |
| Printing | `documentation/print_guide.md` |
| Assembly, installation on the toy, wiring routes | `documentation/assembly.md` |
| The clamps: how they work, how the frame's key in the rail's U holds the body, before/after sizes, the thread, the foot's captive thread, the jaw's pad, estimated loads and weakest regions, putting the attachment on, departures from the specification | `documentation/clamp_system.md` |
| Audit of every fit and placement (2026-11-27): what is printed, what changed, what is still unverified | `documentation/audit.md` |
| Which parts to print: every STL with its plastic volume and hash; the printed (frozen) parts | `exports/parts_manifest.md`, `frozen_parts.json` |

## Build

```bash
python3 hardware/cad/build.py all        # check + parts + views + drawings
python3 hardware/cad/build.py check      # parameter tags, clearance report, interference test, printed parts unchanged
python3 hardware/cad/build.py parts      # exports/concept-stl/CONCEPT_<part>.stl and exports/parts_manifest.md
python3 hardware/cad/build.py views      # exports/previews/*.png
python3 hardware/cad/build.py drawings   # exports/drawings/*.svg, *.png
python3 hardware/cad/build.py check -D z_knob=59 -D z_pinion=29   # any config value can be overridden
python3 hardware/cad/build.py views -D 'look="owner"'               # the owner's colours instead of a colour per part
```

The previews give every printed part a colour of its own (`look = "parts"`
in `config.scad`). The owner's colours (`look = "owner"`: red body, clamps
and gears, silver gear covers and pinion caps, black letters on red) are used
for the user manual's pictures (`docs/manual/build_manual.py --cad-only`).
Colours change no exported part.

**Main body revision 3 (concept, REQ-CHAT-20261203-013):** `modules/main_body_r3.scad`,
parameters `r3_*` in `config.scad`; an atomic-age outside with every interface of the
printed body kept and the base plate on heat-set inserts. The views `r3_*` show it in the
owner's colours (`main.scad` parts `r3_assembly`, `r3_exploded`, `r3_body`); the printed
revision 2 stays the frozen body until the owner approves it.

It needs OpenSCAD 2021.01 or newer (developed with the 2025.11 development
build and its Manifold back end); it is found through `$OPENSCAD`, the
`PATH`, or an AppImage on the Desktop. Interactive use: open `main.scad`
and set `part`.

## Layout

```text
config.scad        every dimension, each tagged [V] verified, [R] reference,
                   [P] placeholder, [D] design choice, [C] computed
main.scad          entry point: views and every printable part in printing orientation
build.py           checks, exports, previews, drawings
lib/               util (helpers, involute gear outline), report (checks),
                   interference (pair test), drawings (dimensioned sheets)
modules/           the printed parts
  main_bridge          the main body: motor pockets, deck, ears over the knobs
  motor_mount          motor pockets: boss bore, crush ribs, four screw holes (part of the body)
  transmission         knob gear and motor pinion
  motor_couplers       the knob socket inside the knob gear
  retention_system     installation arrows
  clamp_system         the two compact screw clamps: shoes, side guides and side rails in the
                       body; clamp frame with the thread, the jaw's pad and the key in the body's rail, clamp screw, screw-on pressure foot
                       (documentation/clamp_system.md)
  cyd_enclosure        flat CYD mounting and bezel (part of the body)
  electronics_compartment  base plate / service panel
  power_input, power_switch  front-wall openings
  cable_management     cable routes, tie bars
  access_panels        snap-fit gear covers, shaft caps
  test_coupons         small prints that settle a fit
  name_label           the name label on the front wall, six lettering options (REQ-CHAT-20261201-001)
fonts/             the label's fonts (SIL Open Font License; fonts/README.md)
label_fit.py       sizes each label option to the front wall; writes label_options in config.scad (needs shapely)
components/        reference objects (toy, CYD, motor, jack, switch) — never exported
assemblies/        complete and exploded assembly
exports/           previews and drawings (committed); concept STLs (generated, not committed)
documentation/     see the table above
```

File names are those of the first concept so that the history stays
readable; `main_bridge.scad` now holds the main body.

## Coordinates

The toy lies flat, screen up. X to the right, Y away from the user (Y = 0
is the toy's bottom edge, the attachment's body is at negative Y), Z up
from the **table**: the toy's back, both motor bottoms and the body's
bottom are in the plane Z = 0.
