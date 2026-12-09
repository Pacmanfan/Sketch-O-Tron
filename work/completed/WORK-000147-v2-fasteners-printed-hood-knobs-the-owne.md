# WORK-000147: V2 fasteners: printed hood knobs, the owner's magnets, an insert for every M3 screw (checked)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-09-hood-fastening-the-quarter-tur-req-chat-20261209-001.md
**Requirements:** SOT-MECH-011
**Evidence:** VER-000163

## Scope

The owner's message of 2026-12-09 on the V2 print set (REQ-CHAT-20261209-001) and answers:
- the hood's thumb screws are to be 3D printed: a printed knob on an M3 cap screw (owner's choice);
- the dash's nose magnets: redesign to the magnets on hand (measured 7.93 x 1.7, 5.9 x 3, 9.95 x 1.75;
  "choose a size that fits"; all twelve magnets);
- "ensure that all posts requireing a m3 screw have a matching threaded insert area - this was an issue
  with almost all posts on the previous design".
V2 only (hardware/cad_v2/); V1 is frozen and unchanged.

## Implementation

- `lib/parts_v2.scad`: one table of every M3 screw (`fasteners()`: part, insert, screw, length, where it
  begins, positions and directions) and one of every magnet (`magnets()`), with the shapes the checks use
  (`insert_core`, `insert_wall`, `screw_shank`, `magnet_wall`) and the magnet pockets cut from the table.
  Found and fixed by them: the pinion's set screw cut its own thread in a 2.7 mm hole (now a short insert
  in the hub, M3 x 6 set screw; the requirement already asked for an insert); the display board's M3 x 6
  screws would bottom in the 3.1 mm insert holes and the posts left 1.5 mm of wall (now M3 x 4, posts
  d 8); the hatch's clearance hole stopped 0.3 mm short of its insert (now continuous); the pan's inserts
  kept 1.85 mm of wall toward the opening (ears 8.4 long); the nose magnets were vertical under a seam
  that climbs 14 degrees, so both pockets lacked material (now square to the seam, the lower pad follows
  it); the 3 mm stop magnet keeps its floor.
- The hood's thumb screws: `lock_knob()` (Ø 12, ten rounded lobes, round top, chamfered pocket rim) with
  an M3 x 8 cap screw pressed in, in a counterbore 1.3 deep; the lock moved from Y 37 to 36 so that the
  counterbore keeps 1.2 mm to the side wall's rear end.
- `config_v2.scad`: magnets [V] 7.93 x 1.7 and 5.9 x 3, `magnet_clr`, `lock_knob`, `lock_sink`,
  `insert_wall` 2.0, `insert_engage` 0.66, `pan_tab` 8.4; `screw_pilot_d` removed (no screw self-taps).
- `assembly_v2.scad`: checks inserts, insert_walls, screws, magnets; print entry `hood_knob` (x2, silver);
  part `hood_knobs`. `lib/report_v2.scad`: section 8, each screw's reach into its insert.
- `lib/gauges_v2.scad`: the motor gauge carries a long insert's post (the pinion carries the short one).
- `lib/skin_v2.scad`: `seam_z(y)`.

## Tests

- `python3 hardware/cad_v2/build_v2.py check` (suite `sot_cad_v2`): four new interference checks
  (inserts, insert_walls, screws, magnets) and report section 8 (reach >= 2/3 of each insert, FAIL row
  otherwise). The checks were seen to fail: an insert_wall of 4 mm fails every insert; the magnet check
  failed on the nose and the tail before the fixes above.
- `python3 hardware/cad_v2/build_v2.py print`: the print set with the knob.
- Results: V1 mirror 70/70, firmware 6/6, render 3/3, concept model 29/29 (with inserts, insert_walls,
  screws, magnets), calculations 67 rows 0 failed, V1 frozen parts 3/3; print set 18 of 18; concept STL
  31 of 31; renders 21. Negative runs: insert_wall = 4 fails every insert; m3_clear_d = 2.6 fails the
  screw paths.

**Test-Run:** 20261209T121545-2500518

## Regression impact and documentation

- Changed parts (none printed yet, so no reprint): chassis, dash, hood, pinions, motor cartridges (pan
  ears), kickstand (stop magnets), motor gauge; new: hood knob.
- Documentation: print_guide_v2.md (section 5 screws, inserts and magnets; bought parts), concept_v2.md,
  README.md, measurements_required.md, SOT-MECH-011 (sketch_o_tron_mechanical.md, requirements.txt),
  gear_calculations.md (generated).

## Traceability

REQ-CHAT-20261209-001 -> SOT-MECH-011 -> WORK-000147 -> evidence (pending)

## Transitions

- 2026-12-09T16:51:12.492208+00:00 created in active by agent-dev-20261208201500-fe188f
- 2026-12-09T17:21:32.571052+00:00 active -> completed by agent-dev-20261208201500-fe188f
