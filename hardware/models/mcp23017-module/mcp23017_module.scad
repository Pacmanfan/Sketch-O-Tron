// MCP23017 16-bit I2C I/O expander breakout module -- mechanical placeholder.
// Units: mm.  Origin: PCB corner on the PCB BOTTOM face.
// X = 21 mm side, Y = 26 mm side, Z up (PCB is z = 0 .. pcb_thickness).
//
// Same parameter names and default values as module_geometry.py -- keep the
// two in step.  GIVEN = stated by the requester, STANDARD = generic package /
// header dimension, ASSUMED = not confirmed for this board, measure it.

/* [PCB] */
pcb_width     = 21.0;   // X  GIVEN
pcb_length    = 26.0;   // Y  GIVEN
pcb_thickness = 1.6;    // ASSUMED

/* [IC, SSOP-28] */
ic_body_length = 10.2;  // STANDARD
ic_body_width  = 5.3;   // STANDARD
ic_body_height = 1.75;  // STANDARD
ic_center_x    = 10.5;  // ASSUMED
ic_center_y    = 13.0;  // ASSUMED
ic_long_axis   = "y";   // [x, y]  ASSUMED

/* [Pin headers] */
headers               = "top";  // [top, bottom, none]  ASSUMED
header_pitch          = 2.54;   // STANDARD
header_body_width     = 2.54;   // STANDARD
header_body_height    = 2.5;    // STANDARD
pin_size              = 0.64;   // STANDARD
pin_length_total      = 11.5;   // STANDARD (approx.)
pin_length_above_body = 6.0;    // STANDARD
side_row_pin_count    = 10;     // ASSUMED
side_row_spacing      = 17.78;  // ASSUMED (7 x 2.54)
side_row_center_y     = 13.0;   // ASSUMED
end_row_pin_count     = 0;      // ASSUMED (0 = no row on a short edge)
end_row_edge          = "ymax"; // [ymin, ymax]  ASSUMED
end_row_edge_offset   = 1.61;   // ASSUMED
end_row_center_x      = 10.5;   // ASSUMED

/* [Mounting holes] */
mount_holes         = [];       // list of [x, y]  ASSUMED (none confirmed)
mount_hole_diameter = 2.2;      // ASSUMED, only used if mount_holes is set

$fn = 32;

// One header strip running along +X from the first pin centre at the origin,
// drawn for headers = "top" (plastic on z = pcb_thickness).
module header_row(count) {
    tail = pin_length_total - pin_length_above_body - header_body_height;
    color([0.08, 0.08, 0.08])
        translate([-header_pitch / 2, -header_body_width / 2, pcb_thickness])
            cube([count * header_pitch, header_body_width, header_body_height]);
    color([0.85, 0.7, 0.25])
        for (i = [0 : count - 1])
            translate([i * header_pitch - pin_size / 2, -pin_size / 2,
                       pcb_thickness - tail])
                cube([pin_size, pin_size, pin_length_total]);
}

// Flip a "top" header to the bottom side of the PCB when requested.
module header_side() {
    if (headers == "top") children();
    else if (headers == "bottom")
        translate([0, 0, pcb_thickness]) mirror([0, 0, 1]) children();
}

module mcp23017_module() {
    color([0.35, 0.15, 0.55])
        difference() {
            cube([pcb_width, pcb_length, pcb_thickness]);
            for (h = mount_holes)
                translate([h[0], h[1], -1])
                    cylinder(d = mount_hole_diameter, h = pcb_thickness + 2);
        }

    ic_sx = ic_long_axis == "x" ? ic_body_length : ic_body_width;
    ic_sy = ic_long_axis == "x" ? ic_body_width : ic_body_length;
    color([0.12, 0.12, 0.12])
        translate([ic_center_x - ic_sx / 2, ic_center_y - ic_sy / 2, pcb_thickness])
            cube([ic_sx, ic_sy, ic_body_height]);

    if (side_row_pin_count > 0) {
        start_y = side_row_center_y - (side_row_pin_count - 1) * header_pitch / 2;
        for (x = [pcb_width / 2 - side_row_spacing / 2,
                  pcb_width / 2 + side_row_spacing / 2])
            header_side()
                translate([x, start_y, 0]) rotate([0, 0, 90])
                    header_row(side_row_pin_count);
    }

    if (end_row_pin_count > 0) {
        y = end_row_edge == "ymin" ? end_row_edge_offset
                                   : pcb_length - end_row_edge_offset;
        start_x = end_row_center_x - (end_row_pin_count - 1) * header_pitch / 2;
        header_side()
            translate([start_x, y, 0]) header_row(end_row_pin_count);
    }
}

mcp23017_module();
