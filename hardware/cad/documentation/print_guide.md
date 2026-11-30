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
| `main_body` | deck (upside down) | **under the back stretch of each side rail** | 252.5 x 139.4 mm: needs a bed at least 253 mm wide (earlier versions of this guide said 246: that left out the rim of the ears). Walls, bosses, posts and the rims under the ears rise from the deck. The deck top is the visible surface. The stretch of each side rail at the clamp (with the U) starts 4.5 mm above the bed and hangs off the front part of the rail: it needs supports. Earlier versions of this guide wrongly said no supports; the owner's slicer added them (2026-11-28). Printed and frozen: do not print it again |
| `base_plate` | flat | none | countersinks on the bed side |
| `knob_gear` | tooth face (upside down) | none | herringbone teeth: the flanks lean 25 degrees, no support needed; sleeve and socket fingers rise from the gear. The socket is open right through: it ends 2 mm above the toy's face whatever the knob's height, and its fingers are 6.55 mm long like those of the printed gears, whose fit on the knob is fine. **Gears printed before 2026-11-26 21:23 have the socket 2.7 mm too high: print them again** |
| `motor_pinion` | teeth | none | herringbone teeth; hub on top; the insert hole is a horizontal 4 mm hole. Press the insert in with a soldering iron before fitting |
| `gear_cover` | roof (upside down) | none | **revision 3 (REQ-CHAT-20261129-003): print two; the tongues of the earlier covers break.** The three tongues hang from the roof inside the wall and rise from the bed; each is flat, 1.6 mm thick at its root tapering to 0.8, with a 2 mm fillet at the root. The rounded top edge ends in a 45 degree face at the bed, and each hook has a 35 degree face: no support. Use enough walls that the tongues print solid. Try `coupon_snap`'s piece of cover in a slot of the printed body first: press on and pull off a few dozen times |
| `pinion_cap` | standing on its spigot | none (brim) | **revision 3: round top.** As on the first caps, a 21.8 mm spigot plugs into the cover and the 26 mm body sits on the roof (REQ-CHAT-20261129-004). The spigot flares at 45 degrees into the opening's countersink, so the ledge under the body overhangs only 1.1 mm; the hollow has a 45 degree roof. The bed contact is a ring 1.1 mm wide: use a brim, and remove any elephant's foot from the spigot. The earlier flat caps still fit (their 2 mm spigot is gripped over its lower 1 mm, below the countersink) |

## Checks after printing

* The knob gear turns freely in the deck bore and its fingers move.
* A motor pushes into its pocket by hand and does not rock; a cover snaps on and pulls off by hand.
* The two gears turn freely at the modelled centre distance (coupon first).
* The body stands flat on the table with both motors fitted: no rocking. The motors hang 8 mm above the table.

## Clamp parts

Three parts per clamp, two clamps, the same parts on both sides (nothing is
mirrored). None needs support. The screws and feet printed from `464bdf8`
stay (frozen, like the main body: `frozen_parts.json`); **only the frame is
new** (REQ-CHAT-20261128-001: it is keyed into the U of the body's rail). `print_material` in `config.scad` is set to
"ABS": it selects the clearance of the thread and of the foot's thread. Set
it to "PLA" and export again for PLA.

| Part | On the bed | Why this way | Notes |
|---|---|---|---|
| `clamp_frame` | its front face (lying down), 44 x 57 mm, 24.8 high | the layers follow the C: jaw, spine and riser are loaded along the layers, never across them; the pad on the jaw has 45 degree ramps | 4 or more perimeters, 40 % infill or more, and solid around the threaded bore. **The thread lies on its side**: no support in it; expect the roof of the bore to sag a little and run the screw through to clear it. The key under the riser is narrower than the frame: its lower face prints as an overhang about 2.5 x 8 mm held on two sides; no support |
| `clamp_screw` | the top of the knob (thread pointing up) | the threads are round and true; the flanks of both threads and the cone under the head are at 45 degrees | 100 % infill, or 5 perimeters so that the 11.8 mm core is solid. Slow, with cooling, for the neck and the small threaded head at the top |
| `pressure_foot` | its contact face | printed from `464bdf8` and kept: do not print again | |

Print `coupon_thread` before the frames: a small block with the frame's
thread, lying the same way, and a short screw.

The main body is printed deck down as before. Its side rails have two short
bridges each: 18.8 mm over the U that takes the clamp frame's key and about 9 mm over the
relief for the gear cover's snap tongue. Behind the ears the rails are lower
where the clamp frames cross them, and that stretch needs supports (above).

Check after printing: the screw turns through the frame by hand over its
whole length; the foot screws onto the head (left-hand thread: clockwise
seen from above, about two and a half turns), then turns freely on it and
cannot be pulled off. The frame's key slides into the U of the body's rail
and the frame sits there without rocking.

Acetone smoothing (ABS): keep the solvent off the threads (the frame's, the
screw's and the small one on its head and in the foot), and let the parts air for a few days
before tightening hard. The strength figures in `clamp_system.md` do not
count on smoothing.
