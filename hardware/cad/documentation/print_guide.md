# Print guide (revision 2)

Nothing here has been printed yet. Orientations and "no supports" are what
the parts were designed for, not test results.

**Before any large part:** print the coupons and adjust `config.scad`.

| Coupon | Settles |
|---|---|
| `coupon_knob_fit` | the socket on the real knob: press on, turn, pull off |
| `coupon_gear_mesh` | a thin pair of both gears on pins at the computed centre distance: mesh and backlash of this printer |
| `coupon_fits` | M3 holes, shaft bore, journal bore and ring, motor boss and slotted hole pattern |
| `coupon_bezel` | the board's hole pattern, LCD pocket and screen opening |
| `coupon_jack`, `coupon_switch` | the two front-wall holes |

## Material and settings

PETG for everything (the socket fingers need its toughness). 0.2 mm layers
or finer for the gears, 3 to 4 perimeters, 25 to 40 % infill. For the gears:
0.4 mm nozzle or smaller, slow outer perimeters, seam on a tooth root if the
slicer allows. `gear_backlash`, `press_clr`, `fit_clr` and `knob_grip` are
the fit parameters; a fit does not transfer between printers.

## Orientation

`build.py parts` exports every part already turned into this orientation.

| Part | On the bed | Supports | Notes |
|---|---|---|---|
| `main_body` | deck (upside down) | none | 247 x 108 mm: needs a 250 mm bed. Walls, bosses, posts and the rims under the ears rise from the deck. The deck top is the visible surface. |
| `base_plate` | flat | none | countersinks on the bed side |
| `knob_gear` | tooth face (upside down) | none | sleeve and socket fingers rise from the gear; the socket ceiling is inside the gear |
| `motor_pinion` | teeth | none | hub on top |
| `gear_cover` | roof (upside down) | none | |
| `pinion_cap` | roof (upside down) | none | |

## Checks after printing

* The knob gear turns freely in the deck bore and its fingers move.
* The two gears turn freely at the modelled centre distance (coupon first).
* The body stands flat on the table with both motors fitted: no rocking.
