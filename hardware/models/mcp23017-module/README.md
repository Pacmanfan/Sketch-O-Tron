# MCP23017 I/O expander module — mechanical placeholder model

A simple, parametric 3D model of a 21 x 26 mm MCP23017 (16-bit I2C I/O
expander) breakout board, for designing an enclosure or mount around it.
It was drawn from parameters, not from a measured board and not from a
manufacturer drawing.

> **Check before you build.** Only the 21 x 26 mm PCB outline was given. The
> header layout, pin counts, positions, PCB thickness and the absence of
> mounting holes are assumptions (marked ASSUMED below). Measure the physical
> module with calipers and correct the parameters before anything is made to
> fit around this model.

## Files

| File | What it is |
|---|---|
| `module_geometry.py` | All parameters and the geometry description. Edit values here. Standard library only. |
| `generate_stl.py` | Writes the binary STL files. Standard library only. |
| `generate_step.py` | Writes the STEP files. Needs CadQuery. |
| `verify_stl.py` | Prints bounding box, PCB footprint, closed-mesh check and volume of the STL files. Standard library only. |
| `mcp23017_module.scad` | The same model as an OpenSCAD source with the same parameter names. Written by hand and **not rendered** (OpenSCAD was not installed); its default values were compared with `module_geometry.py` by script. |
| `mcp23017_module_headers-top.stl` / `.step` | Headers soldered with plastic and long pins on the component side. |
| `mcp23017_module_headers-bottom.stl` / `.step` | Headers with plastic and long pins under the board (breadboard style). |
| `mcp23017_module_headers-none.stl` / `.step` | Bare board, headers not fitted. |

The STEP files are assemblies of named, coloured solids (`pcb`, `ic_body`,
`row_xmin_body`, `row_xmin_pin1`, ...). The STL files hold the same solids as
separate closed shells that touch face to face but do not overlap.

## Units and coordinate system

- Units: millimetres.
- Origin: a corner of the PCB, on the **bottom** face of the PCB.
- X runs along the 21 mm side, Y along the 26 mm side, Z points up.
- The PCB occupies x 0..21, y 0..26, z 0..1.6. The IC sits on the top face
  (z = 1.6). Which physical corner of the real board is the origin, and which
  end of the board carries which signals, is not defined by this model.

## Regenerating

```sh
# STL (no dependencies)
python3 generate_stl.py                 # all three header variants
python3 generate_stl.py --headers top --set side_row_pin_count=12
python3 verify_stl.py

# STEP (needs CadQuery, e.g. in a virtualenv: pip install cadquery)
python generate_step.py
```

Change values in `module_geometry.py` (and mirror them in
`mcp23017_module.scad`), or override single values with
`--set name=value`, e.g. `--set "mount_holes=[(2.5,2.5),(18.5,23.5)]"`.

## Parameters

GIVEN = stated by the requester. STANDARD = generic dimension of the package
or of ordinary 2.54 mm pin headers, not specific to this board. ASSUMED = not
confirmed for this board.

| Parameter | Value | Status | Note |
|---|---|---|---|
| `pcb_width` | 21.0 | GIVEN | X |
| `pcb_length` | 26.0 | GIVEN | Y |
| `pcb_thickness` | 1.6 | ASSUMED | Usual FR4 thickness; seller listings say "about 1.6" |
| `ic_body_length` | 10.2 | STANDARD | SSOP-28 body (the module is assumed to use the SSOP-28 part) |
| `ic_body_width` | 5.3 | STANDARD | Body only; the leads (about 7.8 mm tip to tip) are not modelled |
| `ic_body_height` | 1.75 | STANDARD | Block sits flat on the PCB |
| `ic_center_x`, `ic_center_y` | 10.5, 13.0 | ASSUMED | Board centre |
| `ic_long_axis` | `"y"` | ASSUMED | IC long side parallel to the 26 mm edge |
| `headers` | `"top"` | ASSUMED | `top` / `bottom` / `none`; all three are generated |
| `header_pitch` | 2.54 | STANDARD | |
| `header_body_width` | 2.54 | STANDARD | |
| `header_body_height` | 2.5 | STANDARD | |
| `pin_size` | 0.64 | STANDARD | Square pin |
| `pin_length_total` | 11.5 | STANDARD | Approximate; varies by header make |
| `pin_length_above_body` | 6.0 | STANDARD | |
| `side_row_pin_count` | 10 | ASSUMED | Pins per long-edge row; 10 is the most that fits in 26 mm |
| `side_row_spacing` | 17.78 | ASSUMED | Distance between the two rows (7 x 2.54), rows 1.61 mm in from each long edge |
| `side_row_center_y` | 13.0 | ASSUMED | Rows centred along the board |
| `end_row_pin_count` | 0 | ASSUMED | Optional third row along a short edge; off |
| `end_row_edge` | `"ymax"` | ASSUMED | Only used if the end row is on |
| `end_row_edge_offset` | 1.61 | ASSUMED | Only used if the end row is on |
| `end_row_center_x` | 10.5 | ASSUMED | Only used if the end row is on |
| `mount_holes` | `[]` | ASSUMED | No mounting holes could be confirmed, so none are modelled |
| `mount_hole_diameter` | 2.2 | ASSUMED | Only used if `mount_holes` is filled in |

## Things to check on the real board

- **Pin count does not add up.** The MCP23017 has 26 signals worth breaking
  out (16 port pins, VCC, GND, SCL, SDA, RESET, INTA, INTB, A0-A2). Two rows
  of 10 give only 20 positions. The real board therefore has more pads
  somewhere (a third row on a short edge, a second inner row, or solder
  jumpers for the address pins). A short web search confirmed the 21 x 26 mm
  size for the CJMCU-2317 style module but turned up no layout drawing. Use
  `end_row_pin_count` or change the row parameters once you have looked at
  the board.
- Row spacing and distance of the rows from the edges.
- Whether the headers are fitted, and on which side.
- PCB thickness and whether there are mounting holes.
- Other parts on the board (resistors, capacitors, jumpers) are not modelled;
  the IC block (1.75 mm) is taken as the tallest part.

## Envelope of the generated files

| Variant | X | Y | Z |
|---|---|---|---|
| headers top | 0 .. 21 | 0 .. 26 | -1.4 .. 10.1 |
| headers bottom | 0 .. 21 | 0 .. 26 | -8.5 .. 3.35 |
| headers none | 0 .. 21 | 0 .. 26 | 0 .. 3.35 |

Pin geometry: 11.5 mm total = 6.0 above the plastic + 2.5 plastic + 3.0
below the plastic. With a 1.6 mm board the solder-side stub therefore sticks
out 1.4 mm past the board, uncut. Real soldered joints are usually similar or
shorter.
