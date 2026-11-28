# WORK-000034: Clamp frame keyed into the rail's U; gear covers that clip; re-audit with clearance and force tables

**Test-Run:** 20261128T114114-2151460
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-owner-2026-11-28-re-audit-and--req-chat-20261128-001.md
**Requirements:** SOT-MECH-001, SOT-MECH-003, SOT-MECH-006, SOT-MECH-007
**Evidence:** VER-000035

## Scope

Owner, 2026-11-28: the gear covers lift off the deck; the lock foot is a
poor solution: the clamp frame itself must fit squarely and firmly into the
U of the body's side rail; re-audit every dimension, the knobs, gearing and
clearances; clearance and force tables; renders and exploded views. The
main body stays as printed. Also: the knob diameter fit is fine; the knob
gears were made too short by the toy-thickness change without the owner
being told (acknowledged; documented in audit.md section 1).

## Implementation

- Clamp frame keyed into the rail's U (`config.scad` spine_gap, key_*,
  frame_front_clr, frame_rear, ride_lift, s_down; `clamp_system.scad`
  frame2d, frame_key, clamp_frame, frame_at_s): key fills the U (0.15 mm per
  post, 0.3 mm above the floor), shoulders 0.3 mm over the posts, spine
  0.2 mm from the rail, front face 0.15 mm behind the ear, 0.8 mm relief in
  the shoulder/spine corner for the rail's sharp edge. Pad moved inward
  (jaw_pad_clr 2.8), screw axis 11.5 mm in, jaw reach 21, so the toy is down
  3.0 mm before home and the key enters the rail in the last 2.5 mm.
- Lock foot removed; pressure foot restored byte-identical to 464bdf8 and
  frozen; clamp frame unfrozen (replaced).
- Gear cover (`access_panels.scad` cover_tongue, cover_tongue_window,
  gear_cover; `config.scad` cover_*): tongues 0.05 mm from the slot edge
  their barb hooks, front barb turned inward, 0.85 mm barbs with 45 degree
  faces, ring over the open knob gear. Body slot module unchanged (frozen).
  `coupon_snap` updated.
- Knob gear: finger slots limited to 6.55 mm (collet_slot_len), as on the
  printed gears whose fit is fine.
- Checks (`report.scad`, `interference.scad`, `build.py`): keyed-frame
  checks, cover checks, fit table and force table in clearance_report.md;
  required hits for the body vs the frame (4), the cover vs the body (5), the
  knob gear vs the cover; the frame tested at six points of its travel with
  the toy and body raised as the pad lifts them; multi-angle exploded views
  and per-part renders.
- Documentation: audit.md (re-audit), clamp_system.md, print_guide.md (body
  rail stretch needs supports), assembly.md, design_notes.md, dimensions.md,
  hardware_requirements.md, README.md, GALLERY.md; requirements SOT-MECH-003,
  -007.

## Tests

- `python3 hardware/cad/build.py all`: 105 checks passed, 0 failed; 77 pairs
  clear, 2 intended contacts, 11 of 11 required hits, 0 failures; 3 of 3
  printed parts unchanged; 68 parts, views and drawings rendered. The first
  run found a 0.4 mm3 collision of the frame's corner fillet with the rail's
  top edge; fixed with key_corner_relief and re-run.
- t2 run 20261128T114114-2151460: PASS (structure, doc integrity, invariants, drift).

## Regression impact and documentation

- Main body, clamp screws and pressure feet are byte-identical to the
  printed files. New prints: 2 clamp frames, 2 gear covers, 2 knob gears.
  Nothing printed or tested yet.

## Traceability

REQ-CHAT-20261128-001 -> SOT-MECH-001, SOT-MECH-003, SOT-MECH-006, SOT-MECH-007 -> WORK-000034 -> evidence (pending)

## Transitions

- 2026-11-28T16:21:38.463687+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-28T16:41:39.486759+00:00 active -> completed by agent-dev-20261123212513-b99e01
