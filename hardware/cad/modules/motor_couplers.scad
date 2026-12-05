// Sketch-O-Tron CAD — the knob interface: the socket inside each knob gear.
//
// The socket is what touches the toy. It slips over the unmodified knob when
// the attachment is pressed down and comes off when it is lifted; no
// adhesive, no fastener. knob_fit selects how it grips:
//   "split"   the socket wall is slit into fingers, each with a grip rib
//             (interference knob_grip). The ribs are wide, shallow swells of
//             the finger wall with a ramp at the entry, so the knob pushes
//             the finger aside instead of shearing the rib off (the first
//             version had narrow ribs with a square end; they broke on the
//             owner's test print). The fingers give, so the knob is
//             not crushed and the fit tolerates print and knob variation. DEFAULT.
//   "ribs"    a closed bore with crush ribs (stiffer; for a loose knob)
//   "plain"   a closed bore with knob_clr clearance (alignment only, no grip)
//   "knurled" ridges that key into the knob's flutes (needs the measured
//             flute count and depth)
// The socket ends knob_floor_gap - knob_socket_ext above the toy's face (as
// modelled, with the case flush) and is open at the top, so how far it
// reaches down the knob does not depend on the knob's height. The owner's
// printed case stands off the face, so the socket is 4 mm longer than that
// gap allows on a flush case (REQ-CHAT-20261204-002).
// The knob dimensions are reference values, not measurements: print the
// knob-fit coupon on the real knob first.
include <../config.scad>
use <../lib/util.scad>

// The socket wall on the Z axis at its working height: from z_socket0 up to z_top.
module knob_socket(z_top) {
    rib = knob_clr + knob_grip;
    difference() {
        zcyl(collet_od, z_socket0, z_top);
        zcyl(socket_d, z_socket0 - 1, z_top + 1);
        translate([0, 0, z_socket0 - 0.01]) cylinder(d1 = socket_d + 1.6, d2 = socket_d, h = 0.8);   // lead-in
        if (knob_fit == "split")
            for (i = [0 : collet_fingers - 1]) rotate((i + 0.5) * 360 / collet_fingers)
                translate([socket_d / 2 - 1, -collet_slot / 2, z_socket0 - 1]) cube([collet_wall + 2, collet_slot, min(collet_slot_len, z_top - z_socket0) + 1]);   // fingers as long as on the printed gears
    }
    // grip features, kept inside the socket
    difference() { intersection() {
        zcyl(socket_d + 0.2, z_socket0 + 0.8, z_knob_top);
        union() {
            if (knob_fit == "split" || knob_fit == "ribs")
                for (i = [0 : collet_fingers - 1]) rotate(i * 360 / collet_fingers)
                    zcyl(2 * grip_rib_r, z_socket0 + 0.8, z_socket0 + (knob_fit == "split" ? 0.8 + grip_rib_len : z_knob_top - z_socket0), [socket_d / 2 + grip_rib_r - rib, 0]);
            if (knob_fit == "knurled")
                for (i = [0 : knob_flutes - 1]) rotate(i * 360 / knob_flutes)
                    translate([socket_d / 2 - knob_flute_depth - knob_clr, 0, z_socket0 + 1]) rotate(45)
                        cube([PI * knob_d / knob_flutes / 2, PI * knob_d / knob_flutes / 2, z_knob_top - z_socket0 - 1]);
        }
    }
        // ramp at the entry: the ribs grow from nothing to their full height
        translate([0, 0, z_socket0 + 0.79]) cylinder(d1 = socket_d + 0.3, d2 = socket_d - 2 * rib, h = grip_lead);
    }
}

knob_socket(z_knob_top);
