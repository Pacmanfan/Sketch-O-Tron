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
| `main_body` | deck (upside down) | none | 252 x 130 mm: needs a bed at least 252 mm wide (earlier versions of this guide said 246: that left out the rim of the ears). Walls, bosses, posts and the rims under the ears rise from the deck. The deck top is the visible surface. |
| `base_plate` | flat | none | countersinks on the bed side |
| `knob_gear` | tooth face (upside down) | none | herringbone teeth: the flanks lean 25 degrees, no support needed; sleeve and socket fingers rise from the gear; the socket ceiling is inside the gear |
| `motor_pinion` | teeth | none | herringbone teeth; hub on top; the insert hole is a horizontal 4 mm hole. Press the insert in with a soldering iron before fitting |
| `gear_cover` | roof (upside down) | none | the three snap tongues rise with the wall; their hooks are 0.6 mm overhangs |
| `pinion_cap` | roof (upside down) | none | |

## Checks after printing

* The knob gear turns freely in the deck bore and its fingers move.
* A motor pushes into its pocket by hand and does not rock; a cover snaps on and pulls off by hand.
* The two gears turn freely at the modelled centre distance (coupon first).
* The body stands flat on the table with both motors fitted: no rocking. The motors hang 5 mm above the table.

## Clamp parts

All four print without support. Print one of each as exported and one
mirrored (mirror in the slicer).

| Part | On the bed | Notes |
|---|---|---|
| `clamp_tower` | its front wall | the lock slot then opens sideways and upward; the axle hole lies flat: run a 4.4 mm drill through it if the bolt binds. Layers run parallel to the clamping load |
| `swing_arm` | underside of the hook | the hex recess for the bolt head is a 7 mm bridge. The top of the hook is the contact surface: use a fine top layer, no ironing marks across it |
| `cam_plate` | flat side | ramps up. Print slowly: the ramps and the seat are the working surfaces |
| `lock_lever` | top face | followers up |

PLA is stiffer and wears better on the cam but creeps under a constant
load; ABS is tougher and creeps less but is harder to print flat. Both are
untested here. After fitting, grease the cam lightly (plastic-safe grease).
