# WORK-000041: Gear cover with stronger hidden snap tongues and rounded edges; V3 schematic label fixes

**Test-Run:** 20261129T214920-1672535
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-11-29-fix-and-regenerate-them-also-t-req-chat-20261129-003.md
**Requirements:** SOT-MECH-003, SOT-ELEC-013
**Evidence:** VER-000043
**Test-Suites:** sot_electrical_v3

## Scope

Owner, 2026-11-29:
1. Fix and regenerate the two label faults in the V3 wiring diagram. The A4 "MCP23017" title and its bus line ran past the box's right edge, and R2's "2.2k" sat on the SDA wire.
2. The gear cover's tabs keep breaking: redesign them to be stronger.
3. Round the cover's edges: smooth, no 90 degree angles.
4. Make the pinion caps more rounded on top, almost bulbous, at about the same size. Then, after the first render: "more like a half/quarter sphere on top. It should not extend beyond the cylindrical portion".
5. Bring up a rendering when done.

The printed main body (and its slots) stays as printed.

## Implementation

- **Schematic** (`hardware/electrical/v3/wiring.py`):
  - The A4 box title and bus line are set by hand: "MCP23017" at 11 px, then "I2C 0x20" and "400 kHz" on two lines.
  - R2 sits wholly above the SDA line, with its lead crossing SDA as a wire, drawn with a hop.
  - Outputs regenerated (svg, png). The box cannot widen: pins and wires sit close on both sides.
- **Cause of the breaking tongues:** a tongue hangs from the roof and is printed standing, so bending it loads the layers across. The revision 2 tongue reached about 23 MPa across the layers at a sharp root corner, against about 15 MPa for ABS. The old check allowed 1.5 % strain, a value for material loaded along its layers, and so passed a tongue that broke.
- **Gear cover revision 3:**
  - Files: `config.scad` (cover_rise, cover_round*, cover_wall, cover_inner_r, cover_tongue_t0/t1/hw, cover_root_r, cover_tongue_gap, cover_reach, cover_lobe_r; cover_barb 0.6 and cover_barb_face 35; computed tongue functions, lobe and lug sizes) and `access_panels.scad` (gear_cover_outline, profile-hull shell, cover_tongue, barb_cut).
  - The shell is built from the hull of outline slices: a 5 mm round top edge ending in a 45 degree face at the bed, a 1 mm round bottom edge, a 1.6 mm wall and a 2.5 mm inside corner.
  - Tongues: flat, tapering from 1.6 to 0.8 mm, with a 2 mm fillet at the root on the stretched face, sitting inside the wall. The cover is 2.5 mm taller, which makes the tongues longer.
  - Each barb hooks 0.6 mm along the tongue's axis at every point across it, following the slot's curve, and is trimmed to the slot's angle.
  - The outline gains two lobes over the knob tongues and a larger front lobe, so the outside has no windows.
  - The cap opening is chamfered.
  - `cover_outline()` (the body's) is unchanged, so the main body is byte-identical.
- **Pinion cap:** a straight cylinder, 25.8 mm across and pressed into a 26 mm opening (was 22), with a round top that is never wider than the cylinder.
  - The top is part of a 15 mm sphere, joined to the cylinder by a 4 mm round; the cap is 12 mm high.
  - Its hollow has a 45 degree roof. It is printed standing on the cylinder's end (`main.scad`).
  - The first version (a bulb on a neck) was replaced at the owner's request.
  - The earlier caps do not fit the new opening.
- **Checks** (`report.scad`):
  - New: tongue stress across the layers, computed numerically with the root fillet, against print_z_strength / strength_factor. It replaces the strain check.
  - New: flex room at the tongue corners, clearance to the slot ends, tongues inside the wall, tongue tips above the body's relief, lobes inside the deck's edge, shell thickness under the round, and the cap's clearances to the shaft end, hub and roof.
  - The screen, frame and clamp-knob checks now use the exact outline (support function of the hull).
  - Force and fit rows updated.
- **Test coupon:** `coupon_snap`'s cover piece is now cut from the real cover.

## Tests

- `python3 hardware/electrical/v3/wiring.py check`: 0 errors, generated files current, 9 of 9 mutations rejected.
- `python3 hardware/cad/build.py all` (final design): 114 checks passed, 0 failed; 77 pairs clear, 2 intended contacts, 11 of 11 required hits (including the cover held in every direction and lifted against its barbs); 3 of 3 printed parts unchanged; 68 parts, previews and drawings rendered.
- t2 run 20261129T214920-1672535: PASS (structure, doc integrity, invariants, drift, sot_electrical v1/v2/v3).
- Estimates:

  | Tongue stress | Limit (ABS) | Revision 2 | Press on | Pull off |
  |---|---|---|---|---|
  | 9.8 MPa | 10 MPa | about 23 MPa | 5.6 N | 19.7 N |

## Regression impact and documentation

- **Printed parts:**
  - Must be printed: gear_cover x2.
  - Must be printed: pinion_cap x2 (the earlier caps do not fit the 26 mm opening).
  - Optional: coupon_snap (a test piece).
  - Unchanged: main body, clamp frames, screws and feet, knob gears, pinions, base plate.
- **Documentation:** print_guide.md, assembly.md, design_notes.md, requirement SOT-MECH-003 (amended), and the generated clearance_report.md, parts manifest, previews and drawings.
- Nothing has been printed or tested on the toy.

## Traceability

REQ-CHAT-20261129-003 -> SOT-MECH-003, SOT-ELEC-013 -> WORK-000041 -> evidence (pending)

## Transitions

- 2026-11-30T02:15:55.101591+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-30T02:49:59.441976+00:00 active -> completed by agent-dev-20261123212513-b99e01
