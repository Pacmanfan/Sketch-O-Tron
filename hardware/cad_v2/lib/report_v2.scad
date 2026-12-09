// Sketch-O-Tron V2 — motor and gear calculations from config_v2.scad (SOT-MECH-011), and how far each screw
// reaches into its insert (section 8, from lib/parts_v2.scad's fasteners() and magnets()).
//
// report_v2() echoes one line per row; build_v2.py writes them into documentation/gear_calculations.md and
// fails on a FAIL row. Every row rests on the values and tags of config_v2.scad: a row built on a [P]
// placeholder or an unverified [R] value says so. Nothing here is a measurement.
include <../config_v2.scad>
use <parts_v2.scad>

function _st(ok) = ok ? "PASS" : "FAIL";
function r2(x) = round(x * 100) / 100;
function r3(x) = round(x * 1000) / 1000;
module row(sec, name, value, unit, note = "") { echo("CALC", sec, name, value, unit, "INFO", note); }
module chk(sec, name, value, unit, ok, note = "") { echo("CALC", sec, name, value, unit, _st(ok), note); }

i_v1     = z_knob_v1 / z_pinion_v1;                     // V1 reduction
cd_v1    = gear_module * (z_pinion_v1 + z_knob_v1) / 2;
ev_rev   = 360 / m17_step_deg * step_division;          // step events per motor revolution (1.8 deg ASSUMED)
ev_knob  = ev_rev * i_v1;                               // step events per knob revolution
rk_v1    = pitch_r(gear_module, z_knob_v1);
z_min_hb = ceil(2 / pow(sin(gear_pressure), 2) * pow(cos(gear_helix), 3));   // fewest pinion teeth without undercut, helical (virtual teeth)
zc       = z_knob_max(gear_module, knob_tip_max_cov);   // most knob-gear teeth under a V1-style cover
zb       = z_knob_max(gear_module, knob_tip_max_bare);  // ... with no cover on the window side
motors   = [["owned motor (NEMA 17 class)", m17_body], ["NEMA 14 frame", m14_body]];
// the single-stage options of section 3: [motor, body, smallest centre distance, tooth sum, pinion, knob gear, ratio]
options  = [for (mo = motors) for (zk = [zc, zb]) let (cdm = cd_min_front(mo[1]), zs = ceil(2 * cdm / gear_module), zp = zs - zk)
            [mo[0], mo[1], cdm, zs, zp, zk, zk / zp]];

module report_v2() {
    // ---------------------------------------------------------------- 1. the V1 baseline
    s1 = "1. Baseline: V1 as built";
    row(s1, "teeth, motor pinion : knob gear", str(z_pinion_v1, " : ", z_knob_v1), "", "module 1, 20 degree pressure angle, 25 degree herringbone (V1 config.scad)");
    row(s1, "reduction (motor turns per knob turn)", r3(i_v1), "", "49 / 39");
    row(s1, "centre distance", cd_v1, "mm", "module x (39 + 49) / 2");
    chk(s1, "smallest centre distance with the owned motor in front of the toy", r3(cd_min_front(m17_body)), "mm", cd_v1 >= cd_min_front(m17_body),
        "knob_y + toy gap + rear wall + pocket clearance + half the motor body; rests on the REFERENCE knob position knob_y (V1 reports the same value)");
    row(s1, "step events per motor turn", ev_rev, "", str("360 / ", m17_step_deg, " deg (ASSUMED step angle) x ", step_division, " (half step, firmware kStepDivision)"));
    row(s1, "step events per knob turn", r2(ev_knob), "", "docs/PERFORMANCE.md quotes 502.6");
    row(s1, "knob angle per step event", r3(360 / ev_knob), "deg", "");
    row(s1, "knob angle per drawing unit", r3(360 / ev_knob * steps_per_unit), "deg", str(steps_per_unit, " step events per unit (firmware default and the owner's profile)"));
    row(s1, "drawing area in knob turns, X / Y", str(r2(area_units[0] * steps_per_unit / ev_knob), " / ", r2(area_units[1] * steps_per_unit / ev_knob)), "turns",
        str(area_units[0], " x ", area_units[1], " units from the owner's calibration (2026-12-05)"));
    row(s1, "gear backlash allowance, seen at the knob", r3(2 * gear_backlash / rk_v1 * 180 / PI), "deg",
        str(2 * gear_backlash, " mm at the pitch circle (", gear_backlash, " per gear) on the ", rk_v1, " mm knob gear pitch radius: about ", r2(2 * gear_backlash / rk_v1 * 180 / PI / (360 / ev_knob)), " step events. Design value, NOT measured"));
    row(s1, "extra backlash if the sleeve's play opens the centre distance fully", r3(2 * tan(gear_pressure) * journal_clr / rk_v1 * 180 / PI), "deg",
        str("2 tan(20 deg) x ", journal_clr, " mm radial play of the knob gear's sleeve; design value"));
    row(s1, "stylus travel per step event IF a knob turn moves it 32 mm", r3(mm_per_knob_rev / ev_knob), "mm", "PLACEHOLDER: the travel per knob turn is not measured");
    row(s1, "stylus travel per drawing unit, same assumption", r3(mm_per_knob_rev / ev_knob * steps_per_unit), "mm", "docs/PERFORMANCE.md quotes about 0.255 mm on this assumption");

    // ---------------------------------------------------------------- 2. speeds and step rates
    s2 = "2. Speeds and step rates with the V1 gears";
    for (v = [speed_default, speed_clean, speed_lost]) {
        ev = v * steps_per_unit;
        row(s2, str(v, " units/s", v == speed_default ? " (default)" : v == speed_clean ? " (the maximum; drew cleanly)" : " (lost about 5 mm on one axis along the edges)"),
            str(ev, " ev/s; motor ", r2(ev / ev_rev), " rev/s = ", r2(ev / ev_rev * 60), " rpm; knob ", r2(ev / ev_knob), " rev/s = ", r2(ev / ev_knob * 60), " rpm"), "",
            v == speed_lost ? "the firmware sent every step: the loss was between the motor and the stylus (owner's test, 2026-12-05)" : "");
    }
    row(s2, "provisional step-event limit", max_step_rate, "ev/s", str("motor ", r2(max_step_rate / ev_rev), " rev/s; set from the bus model, not measured on the motors"));
    row(s2, "executor lag seen above", lag_rate, "ev/s", "motors free-running, bus at 100 kHz on the owner's board (docs/PERFORMANCE.md 2026-12-02); not diagnosed");
    row(s2, "acceleration", accel, "units/s^2", str(accel * steps_per_unit, " ev/s^2 = ", r2(accel * steps_per_unit * 2 * PI / ev_rev), " rad/s^2 at the motor (1.8 deg ASSUMED)"));

    // ---------------------------------------------------------------- 3. what limits the ratio
    s3 = "3. What limits a single-stage ratio with the motor in front of the toy (V1's topology)";
    row(s3, "knob axis to the drawing window", r2(knob_to_window), "mm", "to the window's corner; PLACEHOLDER window position, REFERENCE knob position");
    row(s3, "largest knob-gear tip radius, gear under a V1-style cover", r2(knob_tip_max_cov), "mm", str("less ", gear_clear, " to the cover and ", skin, " of cover wall; window margin ", window_clr));
    row(s3, "largest knob-gear tip radius, no cover on the window side", r2(knob_tip_max_bare), "mm", "");
    chk(s3, "most knob-gear teeth at module 1: with cover / bare", str(zc, " / ", zb), "", zc >= z_knob_v1,
        "the V1 gear (49) must fit the covered limit, or the inputs disagree with the printed design");
    row(s3, "fewest pinion teeth without undercut (25 degree herringbone)", z_min_hb, "", "2 / sin^2(20 deg) x cos^3(25 deg); the hub and shaft bore set a practical minimum too");
    for (o = options)
        chk(s3, str(o[0], ", ", o[1], " mm body: knob gear ", o[5], o[5] == zc ? " (covered)" : " (bare)"),
            str("centre >= ", r2(o[2]), " mm, ", o[4], " : ", o[5], " at ", gear_module * o[3] / 2, " mm, ratio ", r3(o[6])), "",
            o[4] >= z_min_hb, str("ratio ceiling (continuous) ", r3(pitch_r(gear_module, o[5]) / (o[2] - pitch_r(gear_module, o[5]))), "; rests on the REFERENCE knob position and the PLACEHOLDER window"));

    // ---------------------------------------------------------------- 4. what a higher ratio does
    s4 = "4. What a higher reduction does, keeping the drawing unit the same length";
    for (i = concat([i_v1], [for (o = options) o[6]], [2.0, 2.5, 3.0])) {
        ev = speed_clean * steps_per_unit * i / i_v1;
        state = ev <= lag_rate ? "within the rate that ran without lag" : ev <= max_step_rate ? "above the measured lag onset, within the provisional limit" : "ABOVE the provisional limit: lower top speed, faster bus or full step";
        row(s4, str("ratio ", r3(i)),
            str("steps/unit ", r2(steps_per_unit * i / i_v1), "; knob ", r3(360 / (ev_rev * i)), " deg/event; ", round(ev), " ev/s at ", speed_clean, " units/s; torque x ", r2(i / i_v1), " vs V1"), "",
            str(state, ". Torque factor before gear losses and before the motor's torque falls with the higher speed"));
    }

    // ---------------------------------------------------------------- 5. heights the motor sets (V1 topology, from the table)
    s5 = "5. Heights the motor sets in V1's topology (above the table)";
    face = toy_lift + 0.2 + toy_t;    // V1: jaws toy_lift high, ridge 0.2 above them
    row(s5, "toy's front face / reference knob top", str(r2(face), " / ", r2(face + knob_h)), "mm", "V1 stack: toy_lift 8 + 0.2 + toy 29.0");
    for (mo = [["owned motor", m17_len], ["NEMA 14, shortest candidate", m14_len_short], ["NEMA 14, longest candidate", m14_len_long]]) {
        d = deck_top_for(mo[1], toy_lift);
        row(s5, str(mo[0], ", ", mo[1], " mm long: deck top"), r2(d), "mm",
            str(d - face >= 0 ? "above" : "below", " the toy's face by ", r2(abs(d - face)), " mm (motor standing at V1's toy_lift, 3 mm deck)"));
    }
    chk(s5, "V1 deck top reproduced", r2(deck_top_for(m17_len, toy_lift)), "mm", abs(deck_top_for(m17_len, toy_lift) - 48.75) < 0.01, "V1's clearance report: 48.75");

    // ---------------------------------------------------------------- 6. room for the left-side switch and USB forward of the motor
    s6 = "6. Room forward of the motor for side connectors, inside V1's outline";
    y_cav_front = -toy_gap - rear_wall - cavity_depth;   // inside of V1's front wall
    for (o = [["owned motor at V1's 44 mm", m17_body, cd_v1], ["NEMA 14 frame at its smallest centre distance", m14_body, gear_module * ceil(2 * cd_min_front(m14_body) / gear_module) / 2]]) {
        room = (knob_y - o[2] - o[1] / 2) - y_cav_front;
        row(s6, o[0], r2(room), "mm",
            str("motor body front face to the inside of V1's front wall (V1 reports 12.69 for its motor). A side-wall switch needs its ", switch_hole_d,
                " mm hole and its nut or collar (PLACEHOLDER ", switch_nut_d, " mm) in this room: ", room >= switch_nut_d + 2 ? "it fits" : "it does not fit",
                " without moving the front face"));
    }

    // ---------------------------------------------------------------- 7. the concept model's pair: the owned motor
    s7 = "7. The concept model's gear pair, with the owned motor (owner's decision, 2026-12-08)";
    i_v2 = z_knob_v2 / z_pinion_v2;
    spu  = steps_per_unit * i_v2 / i_v1;
    z_min_spur = ceil(2 / pow(sin(gear_pressure), 2));
    row(s7, "teeth, motor pinion : knob gear", str(z_pinion_v2, " : ", z_knob_v2), "", "module 1, 20 degree pressure angle, SPUR teeth (the toy lifts out with its knob gears; a motor leaves downward)");
    row(s7, "reduction (motor turns per knob turn)", r3(i_v2), "", str("V1: ", r3(i_v1), "; knob torque x ", r3(i_v2 / i_v1), " with the same motor, before gear losses"));
    chk(s7, "centre distance against the smallest that keeps the motor in front of the toy", str(cd_v2, " >= ", r3(cd_min_front(mot_body))), "mm", cd_v2 >= cd_min_front(mot_body),
        str("the motor's rear face is ", r3(-(motor_y + mot_body / 2)), " mm in front of the toy's front edge; rests on the REFERENCE knob position knob_y"));
    chk(s7, "knob gear inside the covered limit of section 3", str(z_knob_v2, " <= ", zc), "", z_knob_v2 <= zc, "rests on the ASSUMED window position (A-01)");
    chk(s7, "pinion teeth against the fewest without undercut (spur)", str(z_pinion_v2, " >= ", z_min_spur), "", z_pinion_v2 >= z_min_spur, "2 / sin^2(20 deg)");
    row(s7, "step events per knob turn", r2(ev_rev * i_v2), "", str("V1: ", r2(ev_knob), " (1.8 deg ASSUMED step angle, half step)"));
    row(s7, "steps per drawing unit that keep a unit the same length", r3(spu), "", str("now ", steps_per_unit, "; or keep ", steps_per_unit, " and calibrate the area again (it comes out ", round(area_units[0] * i_v2 / i_v1), " x ", round(area_units[1] * i_v2 / i_v1), " units)"));
    chk(s7, str("step rate at ", speed_max, " units/s with the unit kept the same length"), round(speed_max * spu), "ev/s", speed_max * spu <= lag_rate, str("the executor ran without lag up to ", lag_rate, " ev/s (2026-12-02)"));
    row(s7, "motor, boss and shaft as measured", r2(mot_len + mot_shaft_len), "mm", str("from the gear housing's roof down: face at Z ", r2(motor_face_z), ", bottom at Z ", r2(motor_bot_z), " (Z = 0 is the toy's lowest point); the shaft is not shortened"));
    row(s7, "motor pods below the console's underside", r2(belly_z - pod_z), "mm", str("pods at Z ", r2(pod_z), ", console at Z ", belly_z, "; table to the toy's lowest point ", r2(-table_z), " mm"));
    row(s7, "body in front of the motor's front face", r2(motor_front_y - nose_y), "mm", "the side coves (power button and USB on the left, jack on the right) and the front corners need this room");

    // ---------------------------------------------------------------- 8. screws, inserts and magnets
    s8 = "8. Screws, inserts and magnets";
    for (f = fasteners()) let(L = f[3], a = f[6], b = f[6] + f[5], n = len(f[8]), e = max(0, min(b, L) - max(a, 0)))
        if (L > 0) chk(s8, str(f[0], ": ", n, " x ", f[4], ", reach into the ", L == insert_len ? "long" : "short", " insert"), str(r2(e), " of ", L), "mm",
            e >= insert_engage * L - 1e-6, str(f[1], "; at least ", round(insert_engage * 100), " percent of the insert. The hole, its wall (", insert_wall, " mm) and the screw's path are checked in the model (inserts, insert_walls, screws)"));
        else row(s8, str(f[0], ": ", n, " x ", f[4], ", reach into the motor's thread"), r2(b), "mm", str(f[1], "; the thread's depth is not known (M-C5)"));
    for (m = magnets()) row(s8, str("magnet, ", m[0], ": ", len(m[5]), " pieces"), str(m[3][0], " x ", m[3][1]), "mm", str(m[1], "; the owner's magnets (pocket ", r2(m[3][0] + 2 * magnet_clr), " wide; its wall and floor are checked in the model: magnets)"));
}

report_v2();
