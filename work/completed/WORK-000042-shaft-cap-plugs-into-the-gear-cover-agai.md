# WORK-000042: Shaft cap plugs into the gear cover again: spigot and shoulder restored under the domed top

**Test-Run:** 20261129T222211-2015964
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-11-29-so-the-original-pinion-cap-had-req-chat-20261129-004.md
**Requirements:** SOT-MECH-003
**Evidence:** VER-000044

## Scope

Owner, 2026-11-29: "the original pinion cap had a cylinder that 'plugged into' the main body. This version does not. Compare the previous version to this one and restore." Follows REQ-CHAT-20261129-003.

| | First cap (before 9020b6b) | 9020b6b | Restored |
|---|---|---|---|
| Top | flat | round | round |
| Body | 26 x 11.4, on the roof | 25.8 cylinder, no shoulder | 26 x 12, on the roof |
| Spigot | 21.8 x 2 in a 22 opening | none: the whole cylinder in a 26 opening | 21.8 in a 22 opening, held over 2.5 mm |
| Print | top down | standing | standing (brim) |

In 9020b6b the cap has no shoulder, so nothing sets how deep it sits.

## Implementation

- `config.scad`:
  - cap_hole_d is back to pinion_hub_d + 4 (22).
  - The spigot is cap_hole_d/2 - press_clr, and the body cap_hole_d/2 + skin (26), as on the first caps.
  - cap_hole_ch is 1.0, a countersink. cap_collar_h and cap_collar_w are new; cap_r is removed.
- `access_panels.scad`:
  - The cap profile: the spigot through the roof and collar, a 45 degree flare into the countersink, the body seated on the roof, the round top.
  - The cover gains a 1.5 mm collar under the roof round the opening, and the opening is countersunk.
- `report.scad`:
  - New checks: straight spigot length (at least the first caps' 2 mm), the shoulder ring on the roof, the ledge overhang when printed standing, the collar clear of the pinion.
  - Updated cap info and fit rows.

## Tests

- `python3 hardware/cad/build.py all`:
  - 118 checks passed, 0 failed; 77 pairs clear (including the cover and the cap, the pinion and the cap); 2 intended contacts; 11 of 11 required hits; 3 of 3 printed parts unchanged; 68 parts, previews and drawings rendered.
  - New checks: spigot held over 2.5 mm, shoulder ring 1.0 mm on the roof, ledge 1.1 mm when printed standing, collar 2.0 mm above the pinion.
- Exported `CONCEPT_pinion_cap.stl` stands on its spigot's end, Z 0 to 15.5. The first export placed it 1.5 mm below the bed (`main.scad` used the old spigot length), which was found by checking the STL and fixed.
- t2 run 20261129T222211-2015964: PASS.

## Regression impact and documentation

- **Printed parts:** gear_cover x2 and pinion_cap x2 from this commit (both changed since 9020b6b); coupon_snap is unchanged. The earlier flat caps fit again (gripped over 1 mm). Main body, clamps and gears are unchanged.
- **Documentation:** print_guide.md, assembly.md, design_notes.md, and the generated clearance_report.md, parts manifest, previews and drawings.
- Nothing has been printed yet.

## Traceability

REQ-CHAT-20261129-004 -> SOT-MECH-003 -> WORK-000042 -> evidence (pending)

## Transitions

- 2026-11-30T03:12:08.572764+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-30T03:22:42.240631+00:00 active -> completed by agent-dev-20261123212513-b99e01
