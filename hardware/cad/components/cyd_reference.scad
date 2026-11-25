// Reference only — the CYD board (ESP32-2432S028) as an envelope.
// NEVER part of a printable export.
// Local frame of the board as it is modelled in the reference files:
//   x along the long side, y along the short side, z out of the screen;
//   origin at the PCB centre on the PCB's FRONT (display) face.
include <../config.scad>
use <../lib/util.scad>

module cyd_reference() {
    color("#e8c21a") difference() {
        box([-cyd_pcb_l / 2, -cyd_pcb_w / 2, -cyd_pcb_t], [cyd_pcb_l / 2, cyd_pcb_w / 2, 0]);
        for (x = [-1, 1], y = [-1, 1]) zcyl(cyd_hole_d, -cyd_pcb_t - 1, 1, [x * cyd_hole_dx / 2, y * cyd_hole_dy / 2]);
    }
    color("#20242a") box([-cyd_lcd_l / 2, -cyd_lcd_w / 2, 0], [cyd_lcd_l / 2, cyd_lcd_w / 2, cyd_lcd_h]);
    color("#5fa8ff") box([cyd_active_dx - cyd_active_l / 2, -cyd_active_w / 2, cyd_lcd_h],
                         [cyd_active_dx + cyd_active_l / 2, cyd_active_w / 2, cyd_lcd_h + 0.05]);
    // photoresistor on the front, beside the screen (reference position, placeholder height)
    color("#d04a2a") translate([cyd_ldr[0], cyd_ldr[1], 0]) cylinder(d = 3.5, h = cyd_ldr_h);
    // micro-USB receptacle (back side, short edge)
    color("#c0c0c0") box([cyd_usb_edge * (cyd_pcb_l / 2 - 5), cyd_usb_offset - cyd_usb_w / 2, -cyd_pcb_t - cyd_usb_h],
                         [cyd_usb_edge * (cyd_pcb_l / 2 + 0.6), cyd_usb_offset + cyd_usb_w / 2, -cyd_pcb_t]);
    // microSD socket (back side, long edge)
    color("#a0a0a0") box([cyd_sd_x0, cyd_sd_side * (cyd_pcb_w / 2 - 15), -cyd_pcb_t - cyd_sd_h],
                         [cyd_sd_x1, cyd_sd_side * cyd_pcb_w / 2, -cyd_pcb_t]);
    // envelope of the components on the back (placeholder height)
    color("#30343a", 0.35) box([-cyd_pcb_l / 2 + 6, -cyd_pcb_w / 2 + 4, -cyd_pcb_t - cyd_back_h],
                               [cyd_pcb_l / 2 - 6, cyd_pcb_w / 2 - 4, -cyd_pcb_t]);
}

cyd_reference();
