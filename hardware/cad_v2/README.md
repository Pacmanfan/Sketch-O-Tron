# Sketch-O-Tron V2 — mechanical redesign (concept model)

The V2 redesign the owner specified in `docs/PHYSICAL_DESIGN_SPEC_V2.md`:

* a 1950s atomic-age body with a slimmer front fascia;
* a perimeter clamping collar from the toy's front edge to the drawing window;
* NEMA 14 investigated, so the motors sit closer to the knobs with a better gear ratio;
* the power button and USB on the left side, the barrel jack on the right;
* a recessed microSD;
* a folding kickstand.

Requirement **SOT-MECH-011**; requests REQ-CHAT-20261205-023 (audit, measurement list, layout
study), REQ-CHAT-20261207-002 (concept model and pictures), REQ-CHAT-20261208-001 (the
concept redrawn on the owned motors, with a heavier kickstand) and REQ-CHAT-20261208-002 (the
concept's bodies as STL files).

**Status: Milestone 1 (audit) done. A complete concept model exists, drawn partly on assumed
values. Nothing is released for printing.** On 2026-12-07 the owner asked for the whole machine with
renderings and allowed assumptions for the missing measurements. The model is a concept to
look at and to decide on: every assumed value is tagged `[A]` and listed in
`documentation/assumptions_v2.md` with the measurement that replaces it. No part is released
for printing while the model rests on an assumed or placeholder value.

**2026-12-08: the concept's bodies as STL files**, by the owner's request ("export all the
models as stl into a new directory"). `python3 hardware/cad_v2/build_v2.py stl` writes 31
files into `exports/concept-stl/` (generated, not in git), each named `CONCEPT_V2_<part>.stl`
and drawn where it sits in the machine, with a `README.txt` that lists them. They are the
concept's shapes to look at, turn and measure: on assumed values, with no print orientation,
split or tolerance worked out. See "Concept STL files" below.

**2026-12-08: the owner chose the owned motors** (NEMA 17 size) over NEMA 14, and asked for a
thicker kickstand that cannot open too far. The concept is redrawn: 37 : 49 gears, the motors
in two pods under the console, a solid kickstand panel on a steel pin with a stop rib in the
chassis. `documentation/concept_v2.md`, section 0, lists what changed.

![V2 concept](exports/renders/v2_three_quarter.png)

**V1 is not touched.** `hardware/cad/` stays the current, printed design. Its frozen parts
(`hardware/cad/frozen_parts.json`) are exported and compared by `build_v2.py check` as well.

| Document | What it holds |
|---|---|
| `documentation/concept_v2.md` | **The concept:** the body, the parts, the clamp, motors and gears, connectors, kickstand, service, what the check verifies, where it departs from the brief, what is not modelled |
| `documentation/assumptions_v2.md` | Every assumed value, the measurement that replaces it and what changes if it is wrong |
| `documentation/audit_v1_baseline.md` | **The audit** (brief section 2): inventory, layout, gear ratio, interfaces, known problems, where the CAD, docs, firmware and prototype disagree, what works, what V2 must fix |
| `documentation/measurements_required.md` | Every measurement and physical test V2 needs: where, how, which tool, what it decides |
| `documentation/gear_calculations.md` | Generated: the ratio, resolution, step rates, the layout limits on the ratio, the heights the motor sets, the room for side connectors, and the concept's own pair with the owned motor (section 7) |
| `documentation/motor_comparison.md` | The owned motor against NEMA 14 candidates, from published data; the owner's decision of 2026-12-08 for the owned motor |
| `documentation/layout_options.md` | Where the motors, the USB, the side connectors, the collar and the kickstand can go, and which measurement each decision waits for |

## Build

```bash
python3 hardware/cad_v2/build_v2.py check   # tags, values mirrored from V1, firmware values, calculations,
                                            # reference renders, the concept model's scenes and its
                                            # interference checks, no printable file but the concept's
                                            # STL files, V1 frozen parts unchanged
python3 hardware/cad_v2/build_v2.py views   # exports/previews/v2_*.png (the layout study)
python3 hardware/cad_v2/build_v2.py renders # exports/renders/v2_*.png (the concept model, 21 pictures)
python3 hardware/cad_v2/build_v2.py renders v2_front v2_left   # only these
python3 hardware/cad_v2/build_v2.py stl     # exports/concept-stl/CONCEPT_V2_*.stl and README.txt (31 bodies, under a minute)
python3 hardware/cad_v2/build_v2.py stl chassis hood           # only these
```

The pictures are OpenSCAD renderings (flat shading, no reflections), drawn at twice their
size and reduced. `renders` takes a few minutes.

OpenSCAD comes from `$OPENSCAD` if it is set. Otherwise the check uses the development build
(`OpenSCAD-dev*.AppImage`), from the Desktop or from `~/Applications`, where AppImageLauncher
moves an AppImage it integrates. Failing both, it uses V1's lookup. The development build is
preferred because the frozen-part hashes are byte hashes of its STL output: another OpenSCAD
build reports every frozen part as changed even though nothing changed. The test suite
`sot_cad_v2` (`scripts/test_manifest.json`) runs `check`.

## Concept STL files

`python3 hardware/cad_v2/build_v2.py stl` writes `exports/concept-stl/` (the owner's request
of 2026-12-08). The directory is generated, about 32 MB, and git ignores it, like V1's
`hardware/cad/exports/concept-stl/`.

| Group | Files, each `CONCEPT_V2_<name>.stl` |
|---|---|
| Shapes a print would be made from (11) | `chassis`, `belly_hatch`, `dash`, `hood`, `kickstand_panel`, `knob_gear_left`, `knob_gear_right`, `pinion_left`, `pinion_right`, `motor_carrier_left`, `motor_carrier_right` |
| Bright trim (5) | `bezel_rings`, `badge`, `hood_locks`, `screen_bezel`, `belt_trim` |
| Felt and rubber (4) | `hood_felt_strips`, `feet`, `chin_pads`, `kickstand_foot_sleeve` |
| Bought parts, drawn for reference (9) | `motor_left`, `motor_right`, `hinge_pin_and_magnets`, `side_panel_left`, `side_panel_right`, `display_board`, `electronics_modules`, `cables`, `toy` |
| The whole machine in one file (2) | `machine` (without the toy), `machine_on_the_toy` |

* Millimetres. Every file is drawn where the body sits in the machine (the coordinates
  below), so the files load together into the assembled machine; nothing is laid flat for a
  print bed.
* The list is `PARTS` in `assembly_v2.scad`, and `one_part()` there draws each body
  (`scene="part"`). A module that holds several materials gives one of them through `$only`
  (`lib/parts_v2.scad`, `P()`): the printed carrier apart from the motor in it.
* `README.txt` in the directory is written by the same command: what the files are and are
  not, and each file's size, triangle count and place.
* Every file is a closed surface; the command refuses one with a hole. In some bodies (the
  chassis, the dash, the knob gears, the whole machine) surfaces touch along a line, which a
  slicer may report as non-manifold edges.
* A body is not always one printed piece: a motor carrier's file holds the carrier and the
  pan that closes its pod; a knob gear's file holds gear ring, hubcap and dot.
* Not exported: the seam line between hood and dash and the picture on the screen, which
  exist for the renders only.

**These are not parts released for printing.** They rest on the assumed values of
`documentation/assumptions_v2.md`; no print orientation, split, support or tolerance has
been worked out and nothing has been test-printed. A print from them shows the concept's
shape and size; it is not expected to fit the toy or the motors.

## Layout

```text
config_v2.scad       every V2 parameter, tagged [V] verified, [R] reference, [P] placeholder,
                     [A] assumed for the concept, [D] design, [F] firmware (compared with the
                     firmware), [C] computed; "= V1 name" marks a value that must equal V1's
                     (the check compares them)
assembly_v2.scad     the concept model: scenes "assembled", "display", "open", "nest",
                     "exploded", "internals", "section", and "check" (the interference checks)
lib/skin_v2.scad     the body's one surface and its split along the beltline
lib/parts_v2.scad    every part of the concept, and the bought parts drawn for reference
main_v2.scad         the layout study's views: "reference", "motor_options", "cyd_sides"
lib/reference_v2.scad  reference geometry: toy, knobs, window boundary, clamping band, motor
                       envelopes, gear outlines, CYD with its USB and microSD
lib/report_v2.scad   the calculations behind documentation/gear_calculations.md
build_v2.py          check / views / renders
exports/previews/    v2_reference_top.png, v2_motor_options.png, v2_reference_iso.png
exports/renders/     the concept model's pictures (listed in documentation/concept_v2.md)
```

## Coordinates

V2 measures from the toy itself:

* X = 0 is the toy's centre line;
* Y = 0 is its front (bottom) edge, and Y runs away from the user;
* Z = 0 is its lowest point (the ridge under the back), with the toy flat.

The kickstand tilts the machine, and these coordinates move with it.

## Rules V2 keeps

* A missing measurement is never passed off as known. In the layout study a [P] value draws
  magenta and is listed for measurement. In the concept model a missing value is an [A]
  value: stated, listed in `documentation/assumptions_v2.md`, and replaced by its measurement.
* No part is released for printing before the measurements. The only printable files here are
  the concept's bodies in `exports/concept-stl/`, named `CONCEPT_V2_*` and described in the
  `README.txt` beside them; `check` fails on any other STL, 3MF, AMF or G-code, on a file there
  that the model does not list, and on concept files without that `README.txt`.
* The concept model's parts must not collide: `check` intersects them group by group
  (`documentation/concept_v2.md`, section 11). That is a statement about the model, not about
  the real toy or a printed part.
* Visible printed parts are smooth: rounded edges, no 90° corners, no windows or slots in
  visible walls, round cap tops. They are to print without supports; the concept has not been
  examined for that yet.
* Every change that alters a printed part says which parts must be reprinted.
