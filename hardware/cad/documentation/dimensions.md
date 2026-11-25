# Dimensions: status and what still has to be measured

`config.scad` tags every value: **[V]** measured by the owner, **[R]** from
a named reference and not checked against the part, **[P]** placeholder,
**[D]** design choice, **[C]** computed. `build.py check` refuses an
untagged value and prints the counts.

## Verified [V]

| Item | Value | Source |
|---|---|---|
| Motor body | 41.75 x 41.75 x 37.75 | owner, 2026-11-24 |
| Motor boss | dia about 22 x 2 | owner |
| Motor shaft | dia 5, 20 above the boss | owner |

## Reference, not verified [R]

| Item | Value | Source |
|---|---|---|
| Toy body | 227.5 x 186 x 31.9, corner radius 2 | Printables 153135 (no model number) |
| Knob spacing, height above bottom edge | 190.38, 18.56 | same (single source) |
| Knob diameter, height above the face | 28.29, 10.9 | same; two adapter designs use a 28.3 bore; one of them says the knob is 14 tall |
| CYD PCB and hole pattern | 86 x 50, holes 78 x 42, dia 3.2 | manufacturer drawing |
| LCD module, active area | 69.2 x 50, 57.6 x 43.2 | LCD datasheet |
| LCD height above the PCB | 3.5 | community stand-in model |
| micro-USB and microSD positions | see `config.scad` | community stand-in model |

## Measurement checklist

Measure with calipers; enter the value in `config.scad`; change the tag to [V].

**Etch A Sketch**

- [ ] `eas_w`, `eas_h`, `eas_t` — body width, height, thickness
- [ ] `eas_corner_r`, `eas_back_edge_r` — corner radius in plan view; radius or chamfer of the back edges along the bottom and the sides
- [ ] Is the bottom edge face flat and square to the back for at least 20 mm of height? Any ribs, feet or a label recess on the back within 3 mm of the bottom edge or the side edges?
- [ ] `knob_spacing`, `knob_y` — knob centre to centre; knob centre above the bottom edge (and to the side edge)
- [ ] `knob_d`, `knob_h` — knob diameter over the knurl; height of the knob top above the front face
- [ ] `knob_flutes`, `knob_flute_depth` — flute count and depth (only for the knurled cup)
- [ ] Is the knob top flat? Is there a gap between knob and front face?
- [ ] `eas_screen_y0`, `eas_screen_margin_x` — distance from the bottom edge to the screen opening; from the side edges
- [ ] Torque needed to turn a knob (a spring scale on a string around the knob is enough)

**CYD board** (the development board, MAC ...1f:60)

- [ ] `cyd_pcb_t`, `cyd_lcd_h` — PCB thickness; top of the touch panel above the PCB
- [ ] `cyd_active_dx` and the active area's position on the board (is it centred?)
- [ ] `cyd_back_h` — tallest part on the back
- [ ] `cyd_usb_edge`, `cyd_usb_offset`, `cyd_usb_w`, `cyd_usb_h` — which short edge, position along it, size
- [ ] `cyd_sd_x0`, `cyd_sd_x1`, `cyd_sd_side`, `cyd_sd_h` — which long edge, position; how far an inserted card sticks out
- [ ] Which way up the firmware draws relative to the USB connector (for `cyd_flip`)
- [ ] Connectors on the back that need cable room (positions)

**Motors**

- [ ] `motor_hole_pitch`, `motor_screw_d`, `motor_thread_depth` — hole square, thread, usable depth
- [ ] Does the shaft have a flat? Corner chamfers of the body? Where does the cable leave, and how long is it?
- [ ] Label text / model, step angle, rated current (for the driver choice)

**Not selected yet** (placeholders until chosen)

- [ ] Barrel jack: `jack_thread_d`, `jack_nut_af`, `jack_body_len`, `jack_flat`
- [ ] Switch: `switch_cut_l`, `switch_cut_w`, `switch_body_depth`, `switch_bezel_*`, `switch_panel_t`
- [ ] Motor pulleys: `motor_pulley_od`, `motor_pulley_len`
- [ ] Micro-USB cable: `usb_open`, `usb_plug_len`
- [ ] Driver boards, regulator: sizes and hole patterns (tray layout)

## Key computed dimensions

See `clearance_report.md` (generated) and the sheets in
`../exports/drawings/`. At the time of writing: 239.3 wide, 114.6 deep
(71.5 in front of the toy, 43.0 over it at the knobs), 89.9 high above the
desk; motor to knob 58.6; motor mounting face 60.5 above the desk.
