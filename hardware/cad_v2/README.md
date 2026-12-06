# Sketch-O-Tron V2 — mechanical redesign (concept skeleton)

The V2 redesign the owner specified in `docs/PHYSICAL_DESIGN_SPEC_V2.md`:

* a 1950s atomic-age body with a slimmer front fascia;
* a perimeter clamping collar from the toy's front edge to the drawing window;
* NEMA 14 investigated, so the motors sit closer to the knobs with a better gear ratio;
* the power button and USB on the left side, the barrel jack on the right;
* a recessed microSD;
* a folding kickstand.

Requirement **SOT-MECH-011**; request REQ-CHAT-20261205-023.

**Status: Milestone 1 (audit) done. Milestones 2 and 4 started as far as the verified values
allow. Nothing to print.** V2 holds reference geometry, a layout study and calculations. Its
next steps wait for the measurements in `documentation/measurements_required.md`.

**V1 is not touched.** `hardware/cad/` stays the current, printed design. Its frozen parts
(`hardware/cad/frozen_parts.json`) are exported and compared by `build_v2.py check` as well.

| Document | What it holds |
|---|---|
| `documentation/audit_v1_baseline.md` | **The audit** (brief section 2): inventory, layout, gear ratio, interfaces, known problems, where the CAD, docs, firmware and prototype disagree, what works, what V2 must fix |
| `documentation/measurements_required.md` | Every measurement and physical test V2 needs: where, how, which tool, what it decides |
| `documentation/gear_calculations.md` | Generated: the ratio, resolution, step rates, the layout limits on the ratio, the heights the motor sets, the room for side connectors |
| `documentation/motor_comparison.md` | The owned motor against NEMA 14 candidates, from published data; the decision rule |
| `documentation/layout_options.md` | Where the motors, the USB, the side connectors, the collar and the kickstand can go, and which measurement each decision waits for |

## Build

```bash
python3 hardware/cad_v2/build_v2.py check   # tags, values mirrored from V1, firmware values, calculations,
                                            # reference renders, no printable file, V1 frozen parts unchanged
python3 hardware/cad_v2/build_v2.py views   # exports/previews/v2_*.png
```

OpenSCAD comes from `$OPENSCAD` if it is set. Otherwise the check uses the development build
(`OpenSCAD-dev*.AppImage`), from the Desktop or from `~/Applications`, where AppImageLauncher
moves an AppImage it integrates. Failing both, it uses V1's lookup. The development build is
preferred because the frozen-part hashes are byte hashes of its STL output: another OpenSCAD
build reports every frozen part as changed even though nothing changed. The test suite
`sot_cad_v2` (`scripts/test_manifest.json`) runs `check`.

## Layout

```text
config_v2.scad       every V2 parameter, tagged [V] verified, [R] reference, [P] placeholder,
                     [D] design, [F] firmware (compared with the firmware), [C] computed;
                     "= V1 name" marks a value that must equal V1's (the check compares them)
main_v2.scad         views: "reference", "motor_options", "cyd_sides"
lib/reference_v2.scad  reference geometry: toy, knobs, window boundary, clamping band, motor
                       envelopes, gear outlines, CYD with its USB and microSD
lib/report_v2.scad   the calculations behind documentation/gear_calculations.md
build_v2.py          check / views
exports/previews/    v2_reference_top.png, v2_motor_options.png, v2_reference_iso.png
```

## Coordinates

V2 measures from the toy itself:

* X = 0 is the toy's centre line;
* Y = 0 is its front (bottom) edge, and Y runs away from the user;
* Z = 0 is its lowest point (the ridge under the back), with the toy flat.

The kickstand tilts the machine, and these coordinates move with it.

## Rules V2 keeps

* No value is guessed. A [P] value draws magenta in the pictures and is listed for
  measurement.
* No printable part exists before the measurements: `check` fails on any STL or 3MF here.
* Visible printed parts will be smooth: rounded edges, no 90° corners, no windows or slots in
  visible walls, round cap tops. They print without supports: bed-side rounds end in a 45°
  face, domes face up.
* Every change that alters a printed part says which parts must be reprinted.
