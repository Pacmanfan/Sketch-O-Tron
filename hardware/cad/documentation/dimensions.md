# Dimensions: status and what still has to be measured

`config.scad` tags every value: **[V]** from the owner, **[R]** from a
named reference and not checked against the part, **[P]** placeholder,
**[D]** design choice, **[C]** computed. `build.py check` refuses an
untagged value and prints the counts.

## Verified [V]

| Item | Value | Source |
|---|---|---|
| Motor body | 41.75 x 41.75 x 37.75 | owner, 2026-11-24 |
| Motor boss | dia about 22 x 2 | owner |
| Motor shaft | dia 5, 20 above the boss | owner |
| Switch (push-on/push-off) | 12.5 mm hole, 25 mm behind the panel | owner, 2026-11-24 |
| Barrel jack | 11 mm hole, 25 mm behind the panel | owner, 2026-11-24 |
| Toy thickness, knobs not counted, ridge under the back included | about 29.0 (first reading 29.5) | owner, 2026-11-26 |
| Ridge under the toy's back | 2.5 high, 1 wide, 3 in from the edge | owner, 2026-11-26 |
| Knob spacing, centre to centre | about 189.5 (measured several times) | owner, 2026-11-26 |
| Knob gear socket on the knob (knob diameter, clearance, grip ribs) | fit is fine on the printed gears | owner, 2026-11-28 (fit, not a measurement) |
| The rail's U in the printed body | square and clean, printed on supports | owner, 2026-11-28 (look, not a measurement) |

## Reference, not verified [R]

| Item | Value | Source |
|---|---|---|
| Toy body | 227.5 x 186, corner radius 2 (it gave 31.9 for the thickness; measured since) | Printables 153135 (no model number) |
| Knob distance behind the bottom edge | 18.56 | same single source (it gave 190.38 for the knob spacing; measured since) |
| Knob diameter, height above the face | 28.29, 10.9 | same; two adapter designs use a 28.3 bore; one of them says the knob is 14 tall |
| CYD PCB and hole pattern | 86 x 50, holes 78 x 42, dia 3.2 | manufacturer drawing |
| LCD module, active area | 69.2 x 50, 57.6 x 43.2 | LCD datasheet |
| LCD height above the PCB | 3.5 | community stand-in model |
| micro-USB position | see `config.scad` | community stand-in model |

## Measurement checklist

Measure with calipers; enter the value in `config.scad`; change the tag to [V].

**Before printing the knob gears again** (REQ-CHAT-20261127-001, -20261128-001):

- [x] The socket's fit on the knob (diameter, clearance, grip ribs): **fine on the printed gears** (owner, 2026-11-28). The new gear keeps that fit exactly, including the 6.55 mm finger length
- [ ] `knob_h` — height of the knob top above the toy's front face. The socket ends at a fixed height from the face whatever the knob's height: 2 mm below it with the case flush, because the owner's case stands off the face and the socket was made 4 mm longer (REQ-CHAT-20261204-002); the grip ribs are wholly on the knob if it stands at least 4.8 mm above the face plus the case's stand-off (reference: 10.9)
- [ ] How far the printed case stands off the toy's face at the shoes, clamped as for drawing (the owner: "not quite flush", 2026-12-04). The knob gear's socket clears the face only while this is more than 2 mm; a gear that rubs on the face means it is less
- [ ] The bore in the **printed** body that the knob gear's sleeve runs in (inside diameter, model 38.8). The gear's sleeve is 38.0; a bore that came out smaller than 38.4 would bind it
- [ ] Is there anything around the base of the knob, within 16 mm of its centre, that stands above the face? The socket's fingers now come down to 2 mm below the face with the case flush, so only the case's stand-off keeps them clear of it

**Etch A Sketch — these decide whether the gears land on the knobs**

- [x] `knob_spacing` — knob centre to centre (189.5, owner, 2026-11-26)
- [ ] `knob_y` — knob centre to the bottom edge (it sets the smallest gear centre distance)
- [ ] `knob_d`, `knob_h` — knob diameter over the knurl; height of the knob top above the front face
- [x] `eas_t` — body thickness, back to front face: about 29.0, ridge included (owner, 2026-11-26). Measure again to 0.2 mm if the foot runs short
- [ ] `eas_w` — body width (the body of the attachment is drawn to it; nothing grips it)
- [ ] `eas_screen_y0`, `eas_screen_margin_x` — where the drawing screen's opening starts, from the bottom edge and from the side edge (decides the largest knob gear)
- [ ] `knob_flutes`, `knob_flute_depth` — only for the knurled socket
- [ ] Is the knob top flat? Is the bottom edge of the toy straight and square?
- [ ] Torque needed to turn a knob (a spring scale on a string around the knob is enough)

**CYD board**

- [ ] `cyd_lcd_h` — top of the touch panel above the PCB: **this decides whether the screen is flush**
- [ ] `cyd_ldr`, `cyd_ldr_h` — where the photoresistor is on the front of the board (from the two nearest board edges) and how tall it is
- [ ] `cyd_lcd_l`, `cyd_lcd_w` — outline of the LCD module (the deck opening is cut to it), and whether it is centred on the PCB
- [ ] `cyd_pcb_t` — PCB thickness
- [ ] `cyd_active_dx` and the active area's position on the board
- [ ] `cyd_back_h` — tallest part on the back (sets the electronics height)
- [ ] `cyd_sd_x0`, `cyd_sd_x1` — where along its edge the microSD slot is, and how far an inserted card sticks out
- [ ] `cyd_usb_edge`, `cyd_usb_offset` — which short edge, position along it
- [ ] Which way up the firmware draws relative to the USB connector (for `cyd_flip`)

**For the clamps**

- [ ] `eas_w` — the toy's width where the clamps sit (61 mm behind its bottom edge), to 0.2 mm. The side guides have 0.75 mm clearance each
- [x] `eas_t` — the toy's thickness at its side edge there: about 29.0 (owner)
- [ ] Is the toy's side straight and vertical there, or rounded / tapered?
- [x] Is the back flat for 20 mm in from the side edge? No: a ridge 2.5 high, 1 wide, 3 in from the edge (owner). Still open: does it run all the way round, and is the 3 mm to its outer face or its middle? The jaw's pad leaves 0.6 mm beside it
- [ ] Is the front frame flat from 2.5 to 20.5 mm in from the side edge (the pressure foot stands there, directly on the case) and around the knob? Does the knob have a raised base?
- [ ] The thread clearance that runs freely on the printer and material used (`coupon_thread`; `thread_clr_pla`, `thread_clr_abs`, `thread_clr_lying`), and the clearance of the foot's short thread (`foot_clr_pla`, `foot_clr_abs`): it must start by hand and not pull off
- [ ] Where the drawing screen starts beside the clamp: the riser's inner end is 24 mm in from the toy's side edge, above the face; the foot ends 20.5 mm in

**Motors**

- [ ] the boss diameter exactly (it is given as "about 22"; the deck bore centres the motor on it) and the body's corner chamfers
- [ ] `cyd_insert_d`, `cyd_insert_len` — the M3 inserts for the board mounts: hole diameter and length (model: 4.0, 3.0; at most 3.1 fits)
- [ ] `motor_hole_pitch`, `motor_screw_d`, `motor_thread_depth` — mounting holes in the motor face: spacing of the square (model: 31), thread (model: M3) and usable depth (model: 4). The deck's screw holes are placed from these
- [ ] `motor_shaft_flat`, `shaft_flat_len` — the flat as ground: depth (model: 0.5) and length from the shaft end (model: 12)
- [ ] Where the cable leaves the motor and how long it is
- [ ] Label text / model, step angle, rated current (for the driver choice)

**Pinion insert**

- [ ] `insert_hole_d`, `insert_len` — hole diameter and length the chosen M3 insert needs

**Switch and jack**

- [ ] `switch_nut_d`, `jack_nut_af` — size of the nut or collar on the panel
- [ ] Panel thickness they can clamp (the wall is 2.4 mm)

**Not selected yet**

- [ ] Driver boards, regulator: sizes and hole patterns
