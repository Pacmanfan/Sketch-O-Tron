# V2 print guide

SOT-MECH-011, REQ-CHAT-20261208-003. The owner's decisions of 2026-12-08: the printer is
a Bambu Lab X1C (256 × 256 × 256 mm), every part is PLA, the assumed values are handled
**gauges first**, the three large shells keep their styling and are printed the right way up
with tree supports from the build plate on hidden faces only, and the X1C has no AMS, so the
silver trim is printed separately in silver and glued on. The owner's decisions of 2026-12-09
(REQ-CHAT-20261209-001): the hood's thumb screws are printed (a silver knob on an M3 cap
screw), the magnets are the ones the owner has (Ø 7.93 × 1.7 and Ø 5.9 × 3), and every M3
screw into a printed part goes into a heat-set insert (section 5).

**Nothing here has been printed yet.** The model still rests on assumed values (`[A]` in
`config_v2.scad`, `assumptions_v2.md`). The gauges exist to check them on the real toy, the
real motor and the real display board before the large parts are printed.

`python3 hardware/cad_v2/build_v2.py print` writes the print set to
`hardware/cad_v2/exports/print/` (generated, not in git): one `V2_<part>.stl` per part,
already turned the way it goes on the bed and standing on Z = 0, and a `README.txt` listing
each file with its size, its orientation and its supports. For every file the command
checks that the surface is a clean closed solid, that it fits the bed less a 2 mm margin,
and that it has no overhang steeper than 45° from the vertical (one degree allowed for the
facets of round shapes) and no flat span wider than 30 mm, except where the list allows
supports.

## 1. Gauges: print and use these first

| File | On the bed | What it checks | What to do with the reading |
|---|---|---|---|
| `V2_gauge_toy.stl` | flat, engraved face up | the toy's front edge, the drawing window's near and side edges and the toy's sides, read in millimetres from the knob axes; that the knob gears' sockets drop over the knobs | Drop it over both knobs. Read each slot's scale where the edge shows. EDGE → `knob_y` (M-A6); EDGE + WINDOW → `window_y0` (M-A5); SIDE + W-SIDE → `window_margin_x` (M-A5); 189.5 + both SIDE readings → `toy_w` (M-A1). If it rocks on a collar at a knob's base, report that too (M-A7). |
| `V2_gauge_motor.stl` | flat, walls and pinion up | the motor's hole square and boss, the carrier's corner walls; the pinion's keyed bore and its set screw's short insert; a post with a long insert's hole, as the chassis has twelve | Screw the plate to a motor with four M3 × 6. The four screws must start without force and the plate lie flat on the boss's face (M-C5, M-C6). Press a short insert into the trimmed pinion's side hole and a long one into the post (section 5): both must sit flush and straight, with no plastic bulging out. Push the pinion onto the shaft with the shaft's flat toward the insert; it must go on by hand and not turn on the shaft, and an M3 × 6 set screw must bear on the flat. |
| `V2_gauge_display.stl` | the dash's face down, the posts up | the display opening over the screen's active area (`cyd_window`, A-08, M-E4), the panel's pocket, the board's four posts | Press four short M3 inserts into the posts, lay the board's panel in the pocket and screw the board on with four M3 × 4. The whole lit area of the screen must show through the opening, with no dark rim inside it. |

Put the readings into `config_v2.scad` (each value names the measurement it comes from), then
run `python3 hardware/cad_v2/build_v2.py check` and `print` again. Only then print the parts.

## 2. Material and settings

PLA for everything. 0.4 mm nozzle, 0.2 mm layers (0.12 to 0.16 for the gears and the
pinions), 3 walls (4 round the heat-set inserts), 15 % gyroid infill for the shells, 40 % for
the gears, the pinions and the motor cartridges. The fits are `fit_clr` 0.25, `press_clr`
0.10, `knob_clr_v2`, `gear_backlash` 0.15 and the insert holes `insert_hole_d` 4.0: they come
from the V1 prints and a fit does not transfer between printers. The gauges show it first.

PLA softens at about 55 °C. The motors run warm in their pods; if a cartridge's plate
softens or the pinion slips after a long drawing, the cartridges and the pinions are the parts
to print again in PETG (this changes no geometry).

## 3. Parts

| File | Print | On the bed | Supports |
|---|---|---|---|
| `V2_chassis.stl` | 1 | upright, as in the machine | tree, from the build plate only, under the bottom plate, the console's belly, the kickstand's bay, the pods' undersides and the hatch's ear pockets. **Block supports in the two side coves**: their ceilings are 5 mm deep and print without (slightly rougher than the outside). |
| `V2_dash.stl` | 1 | tilted back 18°: the screen's face level and on top, the front of its seam on the bed | tree, from the build plate only, inside: under the roof, the hood ledge, the display board's four posts and the panel's pocket |
| `V2_hood.stl` | 1 | upright, standing on its four lugs | tree, from the build plate only, under its underside (the face over the toy, the felt's beam) and inside the gear housings |
| `V2_knob_gear.stl` | 2 | the teeth on the bed, the cap's dome up | none (the socket's roof, under the knob, bridges 29 mm) |
| `V2_pinion.stl` | 2 | the gear's face on the bed, the hub up | none |
| `V2_motor_cartridge_right.stl`, `_left.stl` | 1 each | on the outer face of the wall toward the middle | none |
| `V2_kickstand.stl` | 1 | upside down: the face toward the console on the bed | none (that face's edges are a 45° bevel, the pin's bore a teardrop) |
| `V2_belly_hatch.stl` | 1 | the outer face on the bed | none |

Supports touch faces that something rests on in two places, both inside the dash: the four
display posts' ends (the board's seat) and the panel's pocket round the opening. Check
that the post ends are flat before fitting the board (a few strokes with a file).

## 4. Trim, in silver filament

| File | Print | On the bed | Then |
|---|---|---|---|
| `V2_screen_bezel.stl` | 1 | the face that sits in its seat | glue into the seat round the display opening |
| `V2_bezel_ring.stl` | 2 | flat | glue onto each gear housing's top, round the hubcap |
| `V2_badge.stl` | 1 | the letters up | the name and the 3000 on their backing: glue into the seat in the hood |
| `V2_hood_knob.stl` | 2 | standing on its underside, the pocket up | press an M3 × 8 cap screw's head into the pocket (section 5) |
| `V2_belt_trim_right.stl`, `_left.stl` | 1 each | flat on its back | see below |

**The beltline bead** is a 3D curve that cannot be printed as it lies on the body without
supports on a visible face. It is printed as two flat strips, the bead unrolled: each runs
from the middle of the nose back to the side wall's rear corner. Glue each into its seat in
the chassis (the seat is 0.4 mm deep and continues in the dash and the hood: the bead covers
the seam, but it is glued to the chassis only, so the dash and the hood still lift off).
Start at the nose, where the two strips meet end to end. The front corners have a 15 mm
radius: warm the strip there (a hair dryer, or water at about 70 °C) and press it round.
Then glue it along the side.

## 5. Screws, inserts and magnets

**Every M3 screw that goes into a printed part goes into a brass heat-set insert**; none cuts
its own thread in the plastic. The model lists every screw in one table
(`lib/parts_v2.scad`, `fasteners()`), and `build_v2.py check` proves for each one that the
insert's hole is clear and has at least 2 mm of plastic round it, that the screw passes
through printed parts only in its clearance and insert holes (so it neither cuts a thread nor
bottoms), and that it reaches at least two thirds of its insert (`gear_calculations.md`,
section 8, gives each screw's reach). The only M3 screws without an insert are the motors':
they go into the motor's own thread.

| Where | Insert | Screw | Reach into the insert |
|---|---|---|---|
| The dash's ledge into its two posts on the console floor | 2 long | M3 × 8 countersunk | 4.8 of 5.7 |
| The belly hatch's two ears into the bosses above them | 2 long | M3 × 8 countersunk | 4.4 of 5.7 |
| The motor cartridges' pans into the pods' end walls | 8 long | M3 × 8 countersunk | 5.6 of 5.7 |
| The display board onto its four posts in the dash | 4 short | M3 × 4 pan head | 2.4 of 3.0 |
| The hood's knobs through the side walls into its rear lugs | 2 short | M3 × 8 cap, in the knob | 3.0 of 3.0 |
| The pinions' set screws onto the shaft's flat | 2 short | M3 × 6 set screw | 2.0 of 3.0 |
| Each motor to its cartridge's plate | none: the motor's thread | M3 × 6 cap | 3.5 into the motor |

Press the inserts with the soldering iron and an insert tip at about 220 °C, square to the
face, until each is flush. The long ones in the hatch's bosses go in from inside the
console, from above: the screw then pulls each against the boss's floor. The pinion's short
insert goes into the side of its hub, under the teeth.

**The hood's knobs.** Heat an M3 × 8 cap screw's head with the same tip and press it,
thread first through the knob's floor, down into the knob's pocket until it sits on the
floor (the pocket is 0.2 mm smaller than the head, so its knurl bites; a drop of
cyanoacrylate glue does the same cold). Tightening pulls the head onto the knob's floor, not
on the press fit. Each knob stands in a counterbore in the side wall; turn it in until it
stops, by hand only: the hood's height is set by the surfaces it rests on, not by the knob.

**The magnets** are the owner's: Ø 7.93 × 1.7 where the model had Ø 8 × 2, and Ø 5.9 × 3
at the kickstand's open stop, whose short tail has no room for the wider one. Each pocket is
0.2 mm wider than its magnet and as deep as the magnet plus 0.1; the model checks that every
pocket keeps 0.8 mm of plastic round it and behind it (`magnets()`). The two pairs at the
dash's nose lie square to the seam, which climbs about 14° there. Glue each magnet in, its
face 0.1 mm under the pocket's face.

| Magnet | Count | Where |
|---|---|---|
| Ø 7.93 × 1.7 | 8 | the dash's nose (2 in the dash, 2 in the chassis); kickstand stowed (2 in the panel, 2 in the console's floor, under a 0.4 mm skin) |
| Ø 5.9 × 3 | 4 | kickstand open (2 in the tail, 2 in the stop rib's face) |

## 6. Bought parts

| Part | Count | Where |
|---|---|---|
| M3 heat-set insert, 5.7 mm long (`insert_len`) | 12 | the pods' end walls (8), the hatch's bosses (2), the dash's posts on the console floor (2); one more for the motor gauge |
| M3 heat-set insert, 3.0 mm long (`cyd_insert_len`) | 8 | the display board's posts in the dash (4), the hood's rear lugs (2), the pinions' hubs (2); five more for the gauges |
| M3 × 6 cap screw | 8 | each motor to its cartridge's plate (4 each) |
| M3 × 8 cap screw | 2 | in the hood's printed knobs |
| M3 × 8 countersunk screw | 12 | the pans' ears into the pods (8), the hatch's ears (2), the dash's ledge into its posts (2) |
| M3 × 4 pan head screw | 4 | the display board onto its posts |
| M3 × 6 set screw (grub screw), 1.5 mm hex | 2 | one in each pinion's hub, in its insert, onto the shaft's flat |
| Steel pin Ø 4 × 168 | 1 | the kickstand's hinge |
| Magnet Ø 7.93 × 1.7 (the owner's) | 8 | see section 5 |
| Magnet Ø 5.9 × 3 (the owner's) | 4 | see section 5 |
| Felt strip 1.2 mm | 1 | under the hood's beam |
| Rubber strip or sleeve | 1 | the kickstand's foot edge |
| Stick-on feet, 1.5 mm; dome feet | 4; 2 | under the pods and the sill; the chin |

Mind the magnets' polarity: each pair must attract. Mark one face of every magnet before
pressing it in.

## 7. What the print set does not cover yet

The modules on the hatch are held with double-sided foam tape (no standoffs are modelled);
what keeps the hinge pin from sliding out is not modelled; the cable clips are not modelled.
Nothing here has been printed: the first prints of each part are the test of these files.
