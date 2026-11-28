# Print guide (revision 2)

Nothing here has been printed yet. Orientations and "no supports" are what
the parts were designed for, not test results.

**Before any large part:** print the coupons and adjust `config.scad`.

| Coupon | Settles |
|---|---|
| `coupon_knob_fit` | the socket on the real knob: press on, turn, pull off |
| `coupon_gear_mesh` | both herringbone gears at full width on pins at the computed centre distance (put them on together, meshed): mesh and backlash of this printer |
| `coupon_fits` | M3 holes, insert hole for the board mounts, pinion bore, journal bore and ring, motor boss bore |
| `coupon_motor_pocket` | the motor pocket with its crush ribs, the boss bore and the four screw holes: push a motor in; it must go in by hand and not rock, and the four screws must start in the motor's threads |
| `coupon_snap` | one cover snap and its slot: press in, pull out, repeat |
| `coupon_bezel` | the board in the deck: hole pattern, LCD opening, whether the screen is flush, and whether the light hole is over the photoresistor |
| `coupon_jack`, `coupon_switch` | the two front-wall holes |
| `coupon_thread` | the clamp thread: a block with the frame's thread, lying as in the frame, and a short screw. Settles `thread_clr_pla` / `thread_clr_abs` / `thread_clr_lying` before the clamps are printed |

## Material and settings

PLA or ABS for everything (the clamp addendum allows only rigid PLA or ABS; no flexible filament). 0.2 mm layers
or finer for the gears, 3 to 4 perimeters, 25 to 40 % infill. For the gears:
0.4 mm nozzle or smaller, slow outer perimeters, seam on a tooth root if the
slicer allows. `gear_backlash`, `press_clr`, `fit_clr`, `journal_clr` and `knob_grip` are
the fit parameters, with `bay_rib`, `boss_clr` and `snap_barb` for the motor pockets and covers; a fit does not transfer between printers.

## Orientation

`build.py parts` exports every part already turned into this orientation.

| Part | On the bed | Supports | Notes |
|---|---|---|---|
| `main_body` | deck (upside down) | none | 252.5 x 139.4 mm: needs a bed at least 253 mm wide (earlier versions of this guide said 246: that left out the rim of the ears). Walls, bosses, posts and the rims under the ears rise from the deck. The deck top is the visible surface. |
| `base_plate` | flat | none | countersinks on the bed side |
| `knob_gear` | tooth face (upside down) | none | herringbone teeth: the flanks lean 25 degrees, no support needed; sleeve and socket fingers rise from the gear. The socket is open right through (REQ-CHAT-20261127-001): it ends 2 mm above the toy's face whatever the knob's height. **Gears printed before 2026-11-26 21:23 have the socket 2.7 mm too high: print them again** |
| `motor_pinion` | teeth | none | herringbone teeth; hub on top; the insert hole is a horizontal 4 mm hole. Press the insert in with a soldering iron before fitting |
| `gear_cover` | roof (upside down) | none | the three snap tongues rise with the wall; their hooks are 0.6 mm overhangs |
| `pinion_cap` | roof (upside down) | none | |

## Checks after printing

* The knob gear turns freely in the deck bore and its fingers move.
* A motor pushes into its pocket by hand and does not rock; a cover snaps on and pulls off by hand.
* The two gears turn freely at the modelled centre distance (coupon first).
* The body stands flat on the table with both motors fitted: no rocking. The motors hang 8 mm above the table.

## Clamp parts

Three parts per clamp, two clamps, the same parts on both sides (nothing is
mirrored). None needs support. The frames and screws printed from `464bdf8`
are current and stay (they are frozen, like the main body: `frozen_parts.json`);
only the foot is new. `print_material` in `config.scad` is set to
"ABS": it selects the clearance of the thread and of the foot's thread. Set
it to "PLA" and export again for PLA.

| Part | On the bed | Why this way | Notes |
|---|---|---|---|
| `clamp_frame` | one of its two flat faces (lying down), 43 x 57 mm | the layers follow the C: jaw, spine and riser are loaded along the layers, never across them; the pad on the jaw has 45 degree ramps | 4 or more perimeters, 40 % infill or more, and solid around the threaded bore. **The thread lies on its side**: no support in it; expect the roof of the bore to sag a little and run the screw through to clear it |
| `clamp_screw` | the top of the knob (thread pointing up) | the threads are round and true; the flanks of both threads and the cone under the head are at 45 degrees | 100 % infill, or 5 perimeters so that the 11.8 mm core is solid. Slow, with cooling, for the neck and the small threaded head at the top |
| `lock_foot` | its top face (upside down) | the pad under the arm stands 0.3 mm lower than the contact face, so the contact face cannot go on the bed. The thread is upright (45 degree flanks); the floor of the chamber is printed as a bridge about 12 mm across | 100 % infill; bridge settings for the chamber floor. Remove any elephant's foot from the top rim (the thread starts there). Replaces `pressure_foot`, which no longer exists |

Print `coupon_thread` before the frames: a small block with the frame's
thread, lying the same way, and a short screw.

The main body is printed deck down as before. Its side rails have two short
bridges each: 18.8 mm over the notch that takes the lock foot's arm and about 9 mm over the
relief for the gear cover's snap tongue. Behind the ears the rails are lower
where the clamp frames cross them.

Check after printing: the screw turns through the frame by hand over its
whole length; the lock foot screws onto the head inside the frame (left-hand
thread: clockwise seen from above, about two and a half turns; its arm just
clears the spine), then turns freely on it and cannot be pulled off.

Acetone smoothing (ABS): keep the solvent off the threads (the frame's, the
screw's and the small one on its head and in the foot), and let the parts air for a few days
before tightening hard. The strength figures in `clamp_system.md` do not
count on smoothing.
