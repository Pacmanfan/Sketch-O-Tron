# WORK-000044: Gear cover revision 4: slide-lock with rigid hooks locked by the shaft cap, domed top

**Test-Run:** 20261130T200521-502988
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-11-30-the-gear-cover-is-still-not-co-req-chat-20261130-001.md
**Requirements:** SOT-MECH-003
**Evidence:** VER-000046

## Scope

Owner, 2026-11-30, on the revision 3 cover:
- it does not clip in and pulls straight off the main case;
- the clips don't latch, and the legs are too thin and break;
- it should be far more rounded, with an almost dome-like top;
- the pinion cap still needs to fit;
- redesign, generate the model, and show it on screen.

## Implementation

- **Cause.**
  - A snap tongue here is printed standing and bends across its layers, and the frozen slots leave 3.1 mm for tongue and hook.
  - A hook big enough to hold means a tongue that breaks (revision 2). A tongue that does not break holds nothing (revision 3).
  - Revision 3's 35 degree hook face was also a 55 degree overhang in print, so the edge did not form.
- **Revision 4: a slide lock, nothing bends.**
  - `config.scad`: cover_slide 1.45, cover_leg_clr, cover_hook_t/play, cover_lock_play 0.4, cover_dome [24, 12], cover_ceiling_gap 2.2, cover_shell, cover_lobe_r 15, cover_landing_flare. The tongue, barb and ring parameters are removed.
  - `access_panels.scad`, legs: each leg's outline is the intersection of what fits the printed slot locked and set back (`leg_stem_2d`, `leg_hook_2d`). The stem is against the edge its hook goes under; the hook is under the deck when locked and inside the slot when set back; a solid block above the deck runs into the wall.
  - Shell: a dome (quarter ellipse) over a flat bridged ceiling.
  - Cap landing at the crown: a cylinder with a 45 degree flare.
  - Countersunk cap opening.
  - Cap hollow 9.4 round the hub (the lock), with a flat ceiling step over the hub's rim (the pinion stop, 0.5).
- **Interference** (`interference.scad`, `build.py`): new cases cover_slid (set back, halfway), cover_slid_up, cover_cap_back and pinion_up.
- **Required hits:**
  - cover lifted, forward and sideways vs the body;
  - cover with cap backward vs the pinion;
  - knob gear lifted vs the pinion;
  - pinion lifted vs the cap.
- **Report** (`report.scad`): hook engagement (least, and with the cap's play), leg thickness, the hub passing the opening while sliding, the dome over the ceiling, the ceiling over the gears, cap checks. Fits and forces updated.
- **Print orientation** (`main.scad`): the cover upright on its legs. `coupon_snap` is cut from the new cover and printed upright.
- **Documentation:** print_guide, assembly (drop, slide, cap), design_notes (revision 4), SOT-MECH-003 amended.

## Tests

- Cover interference pairs, run directly while iterating: every clear pair clear, every required hit hit.
  - Clear: the cover locked; set back, at full depth, halfway, and 3 mm up; set back vs the knob gear, the pinion and the clamp screw.
  - Hit volumes: cover lifted 2.3 mm³, forward 9.9, left and right 3.0, cover with cap backward vs the pinion 3.7, pinion lifted vs the cap 5.4, knob gear lifted vs the pinion 1.0.
- `python3 hardware/cad/build.py check`, `parts`, `views` and `drawings`, run one after another in the foreground (a background run of `all` was stopped by the host for low memory):
  - 117 checks passed, 0 failed; 86 pairs clear; 2 intended contacts; 12 of 12 required hits; 3 of 3 printed parts unchanged.
  - Every part, preview and drawing written.
  - Exported STLs stand on the bed: gear_cover Z 0 to 22.26, pinion_cap 0 to 14.50, coupon_snap 0 to 20.16.
- t2 run 20261130T200521-502988: PASS.

## Regression impact and documentation

- **Printed parts:**
  - Must be printed: gear_cover x2 and pinion_cap x2 (the cap's hollow is now the lock).
  - Optional: coupon_snap.
  - Unchanged and frozen: main body, clamps. Also unchanged: gears.
- The cover is now 17.2 mm above the deck (was 13.1), and the cap top is at 76.91 (was 73.85).
- Nothing has been printed yet.

## Traceability

REQ-CHAT-20261130-001 -> SOT-MECH-003 -> WORK-000044 -> evidence (pending)

## Transitions

- 2026-12-01T00:06:33.723587+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-12-01T01:06:03.372493+00:00 active -> completed by agent-dev-20261123212513-b99e01
