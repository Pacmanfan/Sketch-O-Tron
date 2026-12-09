# WORK-000139: V2 concept redrawn on the owned NEMA 17 motors, with a heavier kickstand that has a positive opening limit

**Test-Run:** 20261208T204552-3220032
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-08-let-s-redesign-v2-to-use-the-s-req-chat-20261208-001.md
**Requirements:** SOT-MECH-011
**Evidence:** VER-000151
**Test-Suites:** sot_cad_v2

## Scope

The owner, after seeing the first V2 concept (2026-12-08): "let's redesign v2 to use the same
motors that we're using now - the nema 17 size instead of the smaller 14 ones. the kickstand
needs to be thicker and sturdier. It also needs a way to ensure it doesn't swing too wide open.
update designs and show again."

This work redraws the concept model on the owned motors as measured (41.75 mm square, 37.75 mm
long, shaft 20 mm, not shortened) and replaces the kickstand. It closes the motor question of
SOT-MECH-011 by the owner's decision. It exports nothing to print and changes no V1 part.

Not in scope: printable files, a NEMA 14 carrier, print orientation, strength calculations
beyond the stand's estimate, any physical validation, the firmware's steps per unit.

## Implementation

- `hardware/cad_v2/config_v2.scad`: the motor parameters are the owned motor's; gear pair
  37 : 49 at 43 mm (the smallest whole-tooth pair that keeps this motor in front of the toy:
  42.74 mm needed); the motor's height follows from the shaft ending 0.6 mm under the gear
  housing's roof; `belly_z` is a design value again and the motor pods (`pod_z`, walls, radii)
  are new; the front end moved 6.8 mm forward on the same dash plane (the larger motor's front
  face); the kickstand's parameters (panel, pin, tail, stop rib, magnets, cheeks) replace the
  arms' ones; the machine's assumed mass is 1.15 kg. Every line still carries a status tag.
- `hardware/cad_v2/lib/parts_v2.scad`: two rounded pods under the console; the cartridge (plate
  on the motor's face, a front and an inboard wall, the pan that closes the pod, tabs with two
  screws each); the sill under the rear of the bottom plate (two cheeks, rear wall, centre
  knuckle, stop rib); the kickstand as one solid panel with a tail behind the hinge, a Ø 4 pin,
  magnets for both positions and a sleeve on the foot edge; the pinion's phase follows its
  tooth count (an odd count needs none); cables redrawn on the console's floor; the kickstand's
  channel through the console and its heel stops are gone.
- `hardware/cad_v2/assembly_v2.scad`: the stand's figures (display angle on the dome feet and
  the foot's sleeve, lean, support, load on the foot, what the stop holds) and a DRIVE line; a
  section through the kickstand (`cut = "stand"`); check `stand` at five angles with the pin
  and the magnets; new checks `table` and `flat`.
- `hardware/cad_v2/lib/report_v2.scad`: section 7, the concept's own pair with the owned motor
  (centre distance against the smallest that fits, knob gear against the covered limit,
  undercut, step rate at top speed: three of them PASS/FAIL rows).
- `hardware/cad_v2/build_v2.py`: 9 scenes and 16 checks; two new pictures
  (`v2_kickstand_rear`, `v2_kickstand_stop`); captions.
- `hardware/cad_v2/exports/renders/v2_*.png`: all 21 pictures rendered again.
- Decisions taken on the way: the top of the machine stays where it was and the motor's length
  goes underneath, in pods rather than a deeper console, so that the kickstand panel can lie
  between them; the opening limit is a face of the chassis, not a magnet or a detent; the
  pod opening's corners were sharpened to 0.6 mm after checks `drive` and `motor_out` found
  the motor's corner in a 3 mm fillet.

## Tests

- Suite `sot_cad_v2` (`python3 hardware/cad_v2/build_v2.py check`): 9 scenes build without a
  warning, 16 interference checks are empty, `gear_calculations.md` regenerated with no failed
  row (section 7 included), V1's frozen parts unchanged.
- The scripts/run_tests.py run is linked as **Test-Run:**. The suite took 238 s in it; its estimate in
  `scripts/test_manifest.json` (190 s, used for the plan only) is left as it is.

## Regression impact and documentation

- V1 (`hardware/cad/`) is not touched; the check compares its frozen parts and they are
  unchanged. **No printed part is invalidated: nothing has to be reprinted.** V2 still exports
  no printable file.
- The firmware is not touched. If V2 is built with 37 : 49, the steps per unit change from 4
  to 4.216 (or the area is calibrated again): recorded in `gear_calculations.md` section 7,
  not implemented.
- Requirement: SOT-MECH-011 amended (V2 uses the owned motors; the kickstand's opening is
  limited by a positive stop that is part of the body) in
  `docs/requirements/sketch_o_tron_mechanical.md` and `docs/requirements/requirements.txt`.
- Documents: `hardware/cad_v2/documentation/concept_v2.md` rewritten (section 0 lists what
  changed; section 12 the departures from the brief, among them the deeper lower body, the
  longer front and the stowed stand over the electronics hatch); `assumptions_v2.md` (A-06,
  A-13, the three measurements to take first); dated notes in `measurements_required.md`,
  `layout_options.md`, `motor_comparison.md`; `hardware/cad_v2/README.md`.
- The stand's loads are estimates on assumed masses; the magnets' hold is not calculated.

## Traceability

REQ-CHAT-20261208-001 -> SOT-MECH-011 -> WORK-000139 -> VER-000151

## Transitions

- 2026-12-09T01:15:08.978689+00:00 created in active by agent-dev-20261208201500-fe188f
- 2026-12-09T01:56:08.664098+00:00 active -> completed by agent-dev-20261208201500-fe188f
