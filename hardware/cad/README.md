# Sketch-O-Tron V1 — attachment CAD (OpenSCAD)

A parametric model of the removable attachment that turns the two knobs of
an unmodified Etch A Sketch: two stepper motors below the knobs, the CYD
touchscreen in a tilted console between them, one bridge that carries
everything and clips onto the toy's bottom edge.

**Status: concept.** The model renders, every printed part exports, and the
clearance and interference checks pass — against dimensions of which only
the motors' were measured. The toy and the board come from third-party
models, and the jack, the switch, the drivers and several details are
placeholders. **Do not print parts to fit from this yet**; print the test
coupons and take the measurements in `documentation/dimensions.md` first.
Nothing has been printed or assembled.

![assembly](exports/previews/assembly.png)

| | |
|---|---|
| Specification | `docs/PHYSICAL_DESIGN_SPEC.md` |
| Requirements | `docs/requirements/sketch_o_tron_mechanical.md` (SOT-MECH-001..006) |
| Design decisions and what was rejected | `documentation/design_notes.md` |
| Dimensions: verified / reference / placeholder, and what to measure | `documentation/dimensions.md` |
| Clearance report (generated) | `documentation/clearance_report.md` |
| Parts to buy, fasteners | `documentation/hardware_requirements.md` |
| Printing | `documentation/print_guide.md` |
| Assembly, installation on the toy, wiring routes | `documentation/assembly.md` |

## Build

```bash
python3 hardware/cad/build.py all        # check + parts + views + drawings
python3 hardware/cad/build.py check      # parameter tags, clearance report, interference test
python3 hardware/cad/build.py parts      # exports/concept-stl/CONCEPT_<part>.stl
python3 hardware/cad/build.py views      # exports/previews/*.png
python3 hardware/cad/build.py drawings   # exports/drawings/*.svg, *.png
python3 hardware/cad/build.py check -D 'transmission="gear"'   # any config value can be overridden
```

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
lib/               util (helpers, gear and pulley profiles), report (clearance
                   checks), interference (pair test), drawings (dimensioned sheets)
modules/           the printed parts
  main_bridge          the backbone: motor bays, centre section, bottom-edge wall
  retention_system     clips, cheeks, contact pads
  motor_mount          drive plate: motor mount and knob spindle bearing
  transmission         knob pulley / gears, printed motor pulley
  motor_couplers       knob cup
  cyd_enclosure        console with bezel and board mounting
  electronics_compartment  tray and its bosses
  power_input, power_switch  jack and switch openings
  cable_management     tie anchors, cable ports
  access_panels        console rear cover, shoulder covers, belt covers
  test_coupons         small prints that settle a fit
components/        reference objects (toy, CYD, motor, jack, switch) — never exported
assemblies/        complete and exploded assembly
exports/           previews and drawings (committed); concept STLs (generated, not committed)
documentation/     see the table above
```

The suggested structure of the specification was followed with three
changes: one `motor_mount.scad` serves both sides (the left part is its
mirror image), the bezel is part of `cyd_enclosure.scad` because it is one
printed part with the enclosure, and `lib/` and `test_coupons.scad` were added.

## Coordinates

The toy lies flat, screen up. X to the right, Y from the toy's bottom edge
toward its top (the user is at -Y), Z up from the toy's back face.
