# Print guide

Nothing here has been printed yet. Orientations and "no supports" are what
the parts were designed for, not test results.

**Before any large part:** print the coupons and adjust `config.scad`.

| Coupon | Settles |
|---|---|
| `coupon_knob_rings` | bore of the knob cup on the real knob (three sizes) |
| `coupon_knob_grip` | the crush ribs on the real knob |
| `coupon_clip` | clip stiffness and the snap under the toy's back edge |
| `coupon_fits` | M3 pilot and clearance holes, bearing seat, journal, shaft bore, drive hex, motor boss and hole pattern |
| `coupon_pulley` | the printed tooth profile against the belt |
| `coupon_jack`, `coupon_switch` | the two panel openings |

## Material and settings

* PETG for all structural parts (clips need its toughness; PLA creeps and
  is brittle in the clips). 0.2 mm layers, 3 to 4 perimeters, 25 to 40 %
  infill; more perimeters matter more than infill.
* TPU (about 95A) for the pads and stop caps. They are optional: with
  `use_pads = false` the printed faces touch the toy.
* Clearances: `fit_clr` (sliding), `press_clr` (press), `cup_clr` (cup on the
  knob). Do not expect a press fit to transfer between printers.

## Orientation

`build.py parts` exports every part already turned into this orientation.

| Part | On the bed | Supports | Notes |
|---|---|---|---|
| `main_bridge` | floor | none | Footprint 239 x 98 mm: needs a bed at least 240 mm in one direction; it does not fit a 220 x 220 bed, and a split bridge is not modelled. Clip beams bend in the layer plane. Rear bosses grow from the wall at 45 degrees. |
| `drive_plate_*` | top face (upside down) | none | Stop posts and shroud print upward. The bearing lip is a 45 degree cone. |
| `belt_cover` | top face (upside down) | none | |
| `knob_pulley` | top flange (upside down) | none | Flanges are 45 degree cones. Round, so place the seam inside the teeth zone if the slicer allows. |
| `knob_cup` | hub (hex opening down) | none | The ceiling bridges the 10 mm hex pocket. |
| `console_shell` | bezel face | none | Best surface on the bezel. Stand-offs print upright; the top wall leans 30 degrees. The two cut-outs in the top wall have short bridges. |
| `console_rear_cover`, `shoulder_cover`, `electronics_tray` | flat | none | |
| pads, caps | flat | none | TPU |

## Checks after printing

* The clip noses move freely in their slots (1.2 mm slots can fuse).
* The bearing presses into the plate by hand or with light pressure, the
  journal into the bearing likewise; the cup slides on the hex under its own
  weight.
* The drive plates lie flat on the bays.
