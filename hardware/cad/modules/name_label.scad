// Sketch-O-Tron CAD — name label (REQ-CHAT-20261201-001).
//
// "Sketch-O-Tron" over "3000" in 1950s lettering. The letters stand on a thin
// backing that follows their outline and holds them in one piece. It is printed
// backing down. The owner changes filament at label_back_t, so the letters come
// out in a second colour.
//
// It is glued to the front wall, centred, between the microSD finger recess
// above and the jack and switch below. "3000" drops into the space between the
// two nuts.
//
// Six lettering options are listed in label_options in config.scad. Each is as
// long as fits the wall, up to label_len_max; hardware/cad/label_fit.py finds
// the sizes. The fonts are in ../fonts (SIL Open Font License, fonts/README.md).
include <../config.scad>
use <../fonts/lobster/Lobster-Regular.ttf>
use <../fonts/pacifico/Pacifico-Regular.ttf>
use <../fonts/oleoscript/OleoScript-Bold.ttf>
use <../fonts/shrikhand/Shrikhand-Regular.ttf>
use <../fonts/righteous/Righteous-Regular.ttf>
use <../fonts/racingsansone/RacingSansOne-Regular.ttf>

// [key, title, font, size of line 1, X shift of line 1, size of line 2, X shift of line 2,
//  line 2's baseline below line 1's, line 1's baseline above the table]
function label_opt(key) = let(i = search([key], label_options, 1, 0)[0])
    assert(is_num(i), str("unknown label option: ", key)) label_options[i];

// One line of lettering at OpenSCAD text size s, centred on its advance width.
// label_fit.py measures each line exactly like this.
module label_line_raw(font, txt, s = 10) text(txt, size = s, font = font, halign = "center", $fs = 0.1, $fa = 4);

// The letters in the plane of the label: line 1's baseline on y = 0, the ink of each line centred on x = 0.
module label_letters(o) {
    translate([o[4], 0]) label_line_raw(o[2], "Sketch-O-Tron", o[3]);
    translate([o[6], -o[7]]) label_line_raw(o[2], "3000", o[5]);
}

// The backing: the letters grown by label_margin, with every gap narrower than 2 x label_join filled in
// and any hole left inside filled (fill()). The result is one piece with no inside corner sharper than label_join.
module label_backing_2d(o) fill() offset(r = -label_join, $fn = 32) offset(r = label_join + label_margin, $fn = 32) label_letters(o);

// Inset of a quarter round of radius r, at height d above the start of the round.
function round_in(r, d) = r - sqrt(max(0, r * r - d * d));

// Stack of thin slabs [z0, z1, inset]: a stepped profile, as fine as the printer's layers.
// Each outline is closed by label_close after its inset (out, then back in, both mitred: the outline is
// unchanged). That merges parts of an outline that only touch at a point, which would give the STL a
// non-manifold edge: the contour of no area that Racing Sans One's "3" carries against its own outline, and
// a stroke that an inset narrows to a point (REQ-CHAT-20261201-002).
label_close = 0.005;
module slabs(list) for (s = list) translate([0, 0, s[0]]) linear_extrude(s[1] - s[0] + 0.002)
    offset(delta = -label_close) offset(delta = label_close) offset(delta = -s[2]) children();

function label_back_slabs(n = 4) = concat(
    // bed face: a 45 degree chamfer (no elephant's foot; a clean line against the wall)
    [for (i = [0 : n - 1]) let(z0 = i * label_foot_ch / n, z1 = z0 + label_foot_ch / n) [z0, z1, label_foot_ch - (z0 + z1) / 2]],
    [[label_foot_ch, label_back_t - label_edge_r, 0]],
    // front edge: a quarter round
    [for (i = [0 : n - 1]) let(z0 = label_back_t - label_edge_r + i * label_edge_r / n, z1 = z0 + label_edge_r / n)
        [z0, z1, round_in(label_edge_r, (z0 + z1) / 2 - (label_back_t - label_edge_r))]]);

function label_letter_slabs(n = 2) = let(zt = label_back_t + label_letter_h) concat(
    [[label_back_t - 0.01, zt - label_letter_r, 0]],
    [for (i = [0 : n - 1]) let(z0 = zt - label_letter_r + i * label_letter_r / n, z1 = z0 + label_letter_r / n)
        [z0, z1, round_in(label_letter_r, (z0 + z1) / 2 - (zt - label_letter_r))]]);

// The label in its printing orientation: backing on the bed (Z = 0), letters up.
module name_label(key = label_option) {
    o = label_opt(key);
    color(c_label_back) slabs(label_back_slabs()) label_backing_2d(o);
    color(c_label_text) slabs(label_letter_slabs()) label_letters(o);
}

// The label on the front wall of the body: its back on the wall, line 1's baseline o[8] above the table.
module name_label_mounted(key = label_option) {
    translate([0, y_front, label_opt(key)[8]]) rotate([90, 0, 0]) name_label(key);
}

// Everything on the front wall the label must keep clear of, grown by label_clr, as a solid in front of the wall:
// the microSD finger recess and the rim of the card opening, the jack and the switch with their nuts, and the
// edges of the flat wall (the rounded corners, the table and the deck).
function scoop_on_wall() = sqrt(2 * sd_scoop[0] * sd_scoop[1] - sd_scoop[1] * sd_scoop[1]);
module label_keepout_2d() {
    translate([sd_x, sd_z]) circle(r = scoop_on_wall() + label_clr, $fn = 96);
    translate([sd_x - sd_open[0] / 2 - 1.5 - label_clr, sd_z - sd_open[1] / 2 - 1.5 - label_clr]) square([sd_open[0] + 3 + 2 * label_clr, 100]);
    translate([jack_x, jack_z]) circle(r = jack_r + label_clr, $fn = 96);
    translate([switch_x, switch_z]) circle(r = switch_nut_d / 2 + label_clr, $fn = 96);
    difference() {
        translate([-300, -100]) square([600, 300]);
        translate([-(x_out - corner_r) + label_clr, label_clr]) square([2 * (x_out - corner_r - label_clr), deck_top - 2 * label_clr]);
    }
}
module label_keepout() translate([0, y_front, 0]) rotate([90, 0, 0]) linear_extrude(20) label_keepout_2d();

name_label();
