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
| `coupon_thread` | the clamp thread: a short nut and screw. Settles `thread_clr_pla` / `thread_clr_abs` before the clamps are printed |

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
* The body stands flat on the table with both motors fitted: no rocking. The motors hang 8 mm above the table.

## Clamp parts

Five parts per clamp, two clamps, the same parts on both sides (nothing is
mirrored). None needs support. Set `print_material` in `config.scad` to
"PLA" or "ABS" before exporting: it selects the thread clearance.

| Part | On the bed | Why this way | Notes |
|---|---|---|---|
| `clamp_frame` | one of its two flat faces (lying down), 49 x 99 mm | the layers follow the C: jaw, spine and top beam are loaded along the layers, never across them | 4 or more perimeters, 40 % infill or more. The window is a vertical shaft; the screw hole and the pad pocket are horizontal round holes (15.5 and 23 mm) and print without support |
| `clamp_screw` | the top of the knob (thread pointing up) | the thread is round and true; both flanks are at 45 degrees | 100 % infill, or 5 perimeters so that the 11.8 mm core is solid. Slow, with cooling: it is a slender tower near the top. The core is loaded in compression; torsion crosses the layers |
| `nut_block` | either 30 x 30 face (thread upright) | the thread is round and true | 4 perimeters or more around the bore, 40 % infill or more |
| `pressure_pad` | its top (contact face up) | one 14 mm bridge over the key slot | the contact face is then the top layer: no ironing needed, but no blobs |
| `pad_key` | flat | | 100 % infill |

Check after printing: the screw turns through the nut block by hand over its
whole length; the nut block slides into the window; the pad turns freely on
the end of the screw with the key in.

PLA is stiffer and holds a thread better but creeps under a constant load;
ABS is tougher and creeps less, shrinks more and bonds less well between
layers. Neither is tested here.
