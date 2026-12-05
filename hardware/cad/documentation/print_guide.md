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
| `knob_gear` | tooth face (upside down) | none | herringbone teeth: the flanks lean 25 degrees, no support needed; sleeve and socket fingers rise from the gear. The socket is open right through and its fingers are 6.55 mm long like those of the earlier printed gears. **2026-12-04 (REQ-CHAT-20261204-002): print two.** The gears slipped on the knobs because the printed case stands off the toy's face: the socket now reaches 4 mm further down (on a case sitting flush it would end 2 mm below the face and rub) and the grip ribs press 0.15 mm into the knob instead of 0.10. Earlier gears, including those printed before 2026-11-26 21:23 (socket 2.7 mm higher still), are replaced |
| `motor_pinion` | teeth | none | herringbone teeth; hub on top; the insert hole is a horizontal 4 mm hole. Press the insert in with a soldering iron before fitting |
| `gear_cover` | upright, standing on its three legs | **from the build plate only: under the rim and inside** (both hidden) | **revision 4 (REQ-CHAT-20261130-001): print two.** The earlier covers did not lock or broke. Nothing on it bends: the legs are rigid and hook under the deck when the cover is slid; the cap locks it. The dome prints upright without support; the flat ceiling inside spans the cavity (bridge, or let the slicer support it). The rim sits 5 mm above the bed on the legs, so it needs supports; its underside sits on the deck and is not seen. Try `coupon_snap`'s piece of cover in a slot of the printed body first |
| `pinion_cap` | standing on its spigot | none (brim) | **revision 4: print two; they lock the covers.** Round top; a 21.8 mm spigot plugs into the cover and the 26 mm body sits on the landing at the dome's crown. Its hollow fits the pinion's hub with 0.4 mm: that keeps the cover from sliding back off its hooks. The earlier caps (0.8 mm round the hub) fit but lock too loosely. The bed contact is a ring 1.5 mm wide: use a brim, and remove any elephant's foot from the spigot |
| `name_label_<option>` | backing down, letters up | none | **New (REQ-CHAT-20261201-001): print `name_label_racing`, the option the owner chose (REQ-CHAT-20261201-002).** "Sketch-O-Tron" over "3000" on a 1.2 mm backing that follows the letters. **Colour by height: change filament at Z = 1.2 mm** (after layer 6 at 0.2 mm layers); the letters are the 1.0 mm above it. 0.2 mm layers or finer, 0.4 mm nozzle; let the slicer print thin walls (Arachne or "detect thin walls") so the narrow joins of the script letters are kept. The bed face has a 0.3 mm chamfer and the front edge a 0.8 mm round. See the options table below |

### Name label options

All six fit the front wall with at least 1 mm to the microSD finger recess,
the jack and switch nuts and the wall's edges (`build.py check`). Each is as
long as it can be, up to the owner's 100 mm. The script faces are shorter
because their tall capitals reach the recess first. Sizes are of the printed
part (length x height x thickness).

| Option | STL | Style | Size, mm | Strokes under 0.8 mm |
|---|---|---|---|---|
| 1 Lobster | `CONCEPT_name_label_lobster.stl` | diner script | 77.9 x 22.4 x 2.2 | 3.7 % (fine swashes) |
| 2 Pacifico | `CONCEPT_name_label_pacifico.stl` | drive-in script | 77.9 x 23.5 x 2.2 | none |
| 3 Oleo Script Bold | `CONCEPT_name_label_oleo.stl` | soda-fountain script | 93.4 x 23.1 x 2.2 | 0.3 % |
| 4 Shrikhand | `CONCEPT_name_label_shrikhand.stl` | poster italic | 102.4 x 20.0 x 2.2 | 0.3 % |
| 5 Righteous | `CONCEPT_name_label_righteous.stl` | streamline / space-age | 102.4 x 22.7 x 2.2 | 0.5 % |
| **6 Racing Sans One (chosen)** | **`CONCEPT_name_label_racing.stl`** | hot-rod italic | 102.4 x 21.6 x 2.2 | 0.7 % |

The previews are `exports/previews/label_options.png` (all six as printed),
`part_name_label_<option>.png` and `detail_label.png` (on the front wall).
To fit a different length or font, change the label values in `config.scad`
and run `python3 hardware/cad/label_fit.py --write`.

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
