// Full tray and its split into tiles. Model coordinates: Z = 0 is the back
// face of the plate, sockets open to +Z (front), rim and box stand out to
// -Z (towards the wall). See ballclock/tray.py for the reasoning.
include <../build/tray.scad>

$fn = 64;
eps = 0.01;
BIG = 2000;

// --- 2D helpers -----------------------------------------------------------

module capsule(a, b, r) {
    hull() { translate(a) circle(r = r); translate(b) circle(r = r); }
}

module polyline_strip(pts, r) {
    for (i = [0 : len(pts) - 2]) capsule(pts[i], pts[i + 1], r);
}

// Region left of a seam polyline (the line runs bottom to top).
module left_of(pts) {
    polygon(concat(pts, [[-BIG, pts[len(pts) - 1][1]], [-BIG, pts[0][1]]]));
}

// Overlap strip around a seam, widened at its screws and dowels.
module lap_strip(s) {
    polyline_strip(seam_lines[s], LAP_W);
    for (p = seam_screws[s]) translate(p) circle(r = SEAM_BOSS_R);
    for (p = seam_dowels[s]) translate(p) circle(r = DOWEL_R);
}

// --- solid tray -------------------------------------------------------------

module socket_cut(xy) {
    // 45 deg cone, floor at Z_FLOOR, radius sock_r_face at the front face
    r0 = sock_r_face - (T - Z_FLOOR);
    translate([xy[0], xy[1], Z_FLOOR])
        cylinder(r1 = r0, r2 = sock_r_face + 1, h = T - Z_FLOOR + 1);
}

module tray_body() {
    difference() {
        union() {
            // plate
            linear_extrude(T) polygon(plate_outline);
            // rim
            translate([0, 0, -RIM_H]) linear_extrude(RIM_H + eps)
                difference() { polygon(plate_outline); polygon(rim_inner); }
            // keyhole posts
            // stretched along the slot, so plastic stays above its top end:
            // the clock hangs on that end resting on the screw
            for (p = posts) translate([p[0], p[1], -RIM_H]) hull() {
                cylinder(r = POST_R, h = RIM_H + eps);
                translate([0, KEY_SLOT, 0]) cylinder(r = POST_R, h = RIM_H + eps);
            }
            box_walls();
        }
        for (c = cells) {
            socket_cut(c[0]);
            translate([c[1][0] - WIN / 2, c[1][1] - WIN / 2, GROOVE_D - eps]) cube([WIN, WIN, T]);
        }
        for (g = grooves)
            translate([g[0] - GROOVE_W / 2, g[1], -eps]) cube([GROOVE_W, g[2] - g[1], GROOVE_D + eps]);
        translate([0, 0, -eps]) linear_extrude(GROOVE_D + eps)
            for (c = channels) capsule(c[0], c[1], CHANNEL_W / 2);
        for (p = posts) keyhole(p);
        // pin holes for the front frame
        for (p = frame_pins) translate([p[0], p[1], T - PIN_DEPTH]) cylinder(d = PIN_D, h = PIN_DEPTH + eps, $fn = 16);
        // strip direction, engraved into the groove roof under the tape
        for (a = arrows) translate([a[0], a[1], GROOVE_D - eps]) linear_extrude(ARROW_DEPTH + eps)
            rotate(a[2] > 0 ? 0 : 180) arrow2d();
        box_cuts();
        // touch pad pocket on the inside of the top rim, thin wall to the
        // outside, and a ring on the outside where to touch
        ytop = max([for (p = plate_outline) p[1]]);
        translate([touch_xz[0] - TOUCH_W / 2, ytop - RIM_W - 1, touch_xz[1] - TOUCH_H / 2])
            cube([TOUCH_W, RIM_W - TOUCH_WALL + 1, TOUCH_H]);
        translate([touch_xz[0], ytop + eps, touch_xz[1]]) rotate([90, 0, 0]) difference() {
            cylinder(d = TOUCH_MARK_D, h = 0.4 + eps);
            translate([0, 0, -eps]) cylinder(d = TOUCH_MARK_D - 1.6, h = 0.4 + 3 * eps);
        }
        // light sensor, through the top rim, pointing up
        translate([sensor_xz[0], max([for (p = plate_outline) p[1]]) - 2 * RIM_W, sensor_xz[1]])
            rotate([-90, 0, 0]) cylinder(d = SENSOR_D, h = 3 * RIM_W);
    }
}

// Triangle pointing +x, centred on the origin.
module mark2d() {
    r = MARK_SIDE / sqrt(3);
    polygon([for (a = [0, 120, 240]) [r * cos(a), r * sin(a)]]);
}

// Triangles pointing at the heat-set insert holes.
module insert_mark_cuts() {
    for (m = insert_marks) translate([m[0], m[1], m[2] - eps])
        linear_extrude(MARK_DEPTH + eps) rotate(m[3]) mark2d();
}

// Arrow pointing +y, centred on the origin.
module arrow2d() {
    head = ARROW_W * 0.75;
    translate([-ARROW_W / 6, -ARROW_L / 2]) square([ARROW_W / 3, ARROW_L - head + 0.01]);
    polygon([[-ARROW_W / 2, ARROW_L / 2 - head], [ARROW_W / 2, ARROW_L / 2 - head], [0, ARROW_L / 2]]);
}

module keyhole(p) {
    z0 = -RIM_H - eps;
    translate([p[0], p[1], 0]) {
        // head entry
        translate([0, 0, z0]) cylinder(d = KEY_HEAD_D, h = KEY_LIP + KEY_POCKET + eps);
        // shank slot through the lip, then the pocket the head slides into
        translate([0, 0, z0]) hull() {
            cylinder(d = KEY_SHANK_W, h = KEY_LIP + 2 * eps);
            translate([0, KEY_SLOT, 0]) cylinder(d = KEY_SHANK_W, h = KEY_LIP + 2 * eps);
        }
        translate([0, 0, z0 + KEY_LIP]) hull() {
            cylinder(d = KEY_HEAD_D, h = KEY_POCKET);
            translate([0, KEY_SLOT, 0]) cylinder(d = KEY_HEAD_D, h = KEY_POCKET);
        }
    }
}

// --- electronics box (walls are part of tile 1) -----------------------------

box_top = -(RIM_H - LID_RECESS - LID_T);  // walls stop here, the lid lies on them
lid_z = -(RIM_H - LID_RECESS);  // outer face of the lid

module box_walls() {
    x0 = box[0]; y0 = box[1]; x1 = box[2]; y1 = box[3];
    translate([0, 0, box_top]) linear_extrude(-box_top + eps) {
        difference() {
            translate([x0, y0]) square([x1 - x0, y1 - y0]);
            translate([x0 + BOX_WALL, y0 + BOX_WALL]) square([x1 - x0 - 2 * BOX_WALL, y1 - y0 - 2 * BOX_WALL]);
        }
        for (p = lid_bosses) translate(p) circle(r = LID_BOSS_R);
    }
}

module box_cuts() {
    x0 = box[0]; y0 = box[1]; x1 = box[2]; y1 = box[3];
    // lid recess: the lid sits on the walls, flush with the rim
    translate([x0 - eps, y0 - eps, -RIM_H - eps]) cube([x1 - x0 + 2 * eps, y1 - y0 + 2 * eps, LID_RECESS + LID_T + eps]);
    // inserts for the lid screws
    for (p = lid_bosses) translate([p[0], p[1], box_top - eps]) cylinder(d = INSERT_D, h = LID_INSERT_DEPTH);
    // wire notches at the foot of the walls, right above the grooves and
    // channels that pass under them
    for (n = wire_notches)
        translate([n[0], n[1], -NOTCH_H / 2]) rotate(n[2]) cube([n[3], BOX_WALL + 2, NOTCH_H + eps], center = true);
    // power jack through the bottom rim (y0 side)
    yi = y0 + BOX_WALL + 1;
    translate([jack_xz[0], yi, jack_xz[1]]) rotate([90, 0, 0]) cylinder(d = JACK_D, h = BIG);
}

// --- tiles --------------------------------------------------------------------

// Space owned by the tile on the left of seam s. In the overlap strip it
// owns only the back part (z <= T - LAP_H - LAP_ZGAP, including the rim),
// the right tile owns the front part.
module left_space(s) {
    zf = T - LAP_H;
    union() {
        translate([0, 0, zf - LAP_ZGAP]) linear_extrude(BIG)
            offset(delta = -SEAM_GAP) difference() { left_of(seam_lines[s]); lap_strip(s); }
        translate([0, 0, -BIG]) linear_extrude(BIG + zf - LAP_ZGAP)
            offset(delta = -SEAM_GAP) union() { left_of(seam_lines[s]); lap_strip(s); }
    }
}

module right_space(s) {
    zf = T - LAP_H;
    union() {
        translate([0, 0, zf]) linear_extrude(BIG)
            offset(delta = -SEAM_GAP) union() {
                difference() { translate([-BIG / 2, -BIG / 2]) square(BIG); left_of(seam_lines[s]); }
                lap_strip(s);
            }
        translate([0, 0, -BIG]) linear_extrude(BIG + zf)
            offset(delta = -SEAM_GAP) difference() {
                difference() { translate([-BIG / 2, -BIG / 2]) square(BIG); left_of(seam_lines[s]); }
                lap_strip(s);
            }
    }
}

// Screw holes and inserts across seam s.
module seam_cuts(s) {
    zf = T - LAP_H;
    for (p = seam_screws[s]) translate([p[0], p[1], 0]) {
        translate([0, 0, -eps]) cylinder(d = SCREW_D, h = zf);
        translate([0, 0, -eps]) cylinder(d = HEAD_D, h = HEAD_H + eps);
        translate([0, 0, zf - eps]) cylinder(d = INSERT_D, h = INSERT_HOLE);
    }
}

// Dowel holes in the left tile's ledge.
module dowel_holes(s) {
    zf = T - LAP_H;
    for (p = seam_dowels[s]) translate([p[0], p[1], zf - LAP_ZGAP - DOWEL_L - 0.5])
        cylinder(d = DOWEL_D + 0.4, h = DOWEL_L + 0.5 + eps);
}

module seam_adds(s) {
    zf = T - LAP_H;
    // dowels on the right tile's tongue
    for (p = seam_dowels[s]) translate([p[0], p[1], zf - DOWEL_L]) cylinder(d = DOWEL_D, h = DOWEL_L + eps);
}

module tile(k) {
    difference() {
        union() {
            intersection() {
                tray_body();
                if (k > 0) right_space(k - 1);
                if (k < tiles - 1) left_space(k);
            }
            if (k > 0) seam_adds(k - 1);
        }
        insert_mark_cuts();
        if (k > 0) seam_cuts(k - 1);
        if (k < tiles - 1) { seam_cuts(k); dowel_holes(k); }
    }
}

// Print orientation: face down on the bed.
module tile_print(k) {
    translate([0, 0, T]) rotate([180, 0, 0]) tile(k);
}

// --- front frame (separate parts) ---------------------------------------------

// Piece i: 0 = left C, 1 = top, 2 = bottom, 3 = right C. In place it stands
// on the front face (z = T) around the balls.
module frame_piece(i) {
    xl = frame_cuts[0]; xr = frame_cuts[1];
    g = FRAME_CUT_GAP / 2;
    ymid = (min([for (p = plate_outline) p[1]]) + max([for (p = plate_outline) p[1]])) / 2;
    region = i == 0 ? [[-BIG, -BIG], [xl - g, -BIG], [xl - g, BIG], [-BIG, BIG]]
           : i == 3 ? [[xr + g, -BIG], [BIG, -BIG], [BIG, BIG], [xr + g, BIG]]
           : i == 1 ? [[xl + g, ymid], [xr - g, ymid], [xr - g, BIG], [xl + g, BIG]]
           :          [[xl + g, -BIG], [xr - g, -BIG], [xr - g, ymid], [xl + g, ymid]];
    difference() {
        translate([0, 0, T]) linear_extrude(FRAME_H)
            intersection() {
                difference() { polygon(plate_outline); polygon(frame_inner); }
                polygon(region);
            }
        for (p = frame_pins) translate([p[0], p[1], T - eps]) cylinder(d = PIN_D, h = PIN_DEPTH + eps, $fn = 16);
    }
}

// Print orientation: the face that sits on the tray goes on the bed.
module frame_print(i) {
    translate([0, 0, -T]) frame_piece(i);
}

// --- box lid labels ----------------------------------------------------------
// Futura ships with macOS; elsewhere set a geometric sans you have installed
// (e.g. -D 'LID_BOLD="Jost:style=Bold"'), then check the previews, since a
// wider font may run into the notch or the screw heads. Small text is bold:
// its strokes stay wider than a 0.4 mm nozzle from 2.4 mm up; the medium cut
// is only used from 4 mm.
LID_BOLD = "Futura:style=Bold";
LID_MEDIUM = "Futura:style=Medium";
LID_LABEL_DEPTH = 0.6;
LID_LINE = 0.6;  // rules and frames

module lid_t(s, h, font = LID_BOLD, halign = "left", sp = 1) {
    text(s, size = h, font = font, halign = halign, valign = "baseline", spacing = sp);
}
module lid_caps(s, h, halign = "left") { lid_t(s, h, LID_BOLD, halign, 1.08); }  // tracked capitals
module lid_rule(a, b, v) { translate([a, v - LID_LINE / 2]) square([b - a, LID_LINE]); }
module lid_frame(a, b, r = 1.5) {
    difference() {
        offset(r = r) offset(delta = -r) translate(a) square(b - a);
        offset(r = r - LID_LINE) offset(delta = -r) translate(a + [LID_LINE, LID_LINE])
            square(b - a - 2 * [LID_LINE, LID_LINE]);
    }
}
module lid_ring(r, w) { difference() { circle(r = r, $fn = 48); circle(r = r - w, $fn = 48); } }

// DC jack polarity symbol: the centre pin is the dot
module jack_polarity(centre_positive = true) {
    w = 0.7; ring = 2.3; off = 6.4; arc = 2.7;
    module sign(plus) { lid_ring(ring, w); square([2.2, w], center = true); if (plus) square([w, 2.2], center = true); }
    translate([-off, 0]) sign(!centre_positive);  // sleeve side
    translate([off, 0]) sign(centre_positive);    // centre side
    difference() { lid_ring(arc, w); translate([1.0, -5]) square([10, 10]); }
    circle(r = 1.0, $fn = 24);
    translate([0, -w / 2]) square([off - ring, w]);
    translate([-(off - ring), -w / 2]) square([off - ring - arc + w / 2, w]);
}

// Outer face, read from the back of the clock: u runs left to right and v
// bottom to top as seen from there (u = 0 is the middle of the lid).
module lid_outside_2d(centre_positive) {
    // power panel right above the jack
    lid_frame([14.6, 28.2], [38.6, 53.2]);
    translate([26.6, 46.4]) jack_polarity(centre_positive);
    translate([26.6, 37.0]) lid_t("5V · 4A", 3.5, halign = "center");
    translate([26.6, 31.0]) lid_t("DC 5.5×2.5", 2.4, halign = "center");
    // beside the badge in the corner, and a rule under the dotted name
    translate([-26.4, 48.3]) lid_caps("HANDMADE", 2.4);
    lid_rule(-35.6, 11.8, 34.6);
    // captions right-aligned to a gutter, values after it
    g = -25.4; v = -23.6;
    translate([g, 28.6]) lid_caps("WEB", 2.4, "right");
    translate([v, 28.4]) lid_t("ballclock.local", 4.0, LID_MEDIUM);
    translate([g, 14.2]) lid_caps("WI-FI", 2.4, "right");
    translate([v, 14.0]) lid_t("BallClock-Setup", 4.0, LID_MEDIUM);
    translate([g, 7.4]) lid_caps("RESET", 2.4, "right");
    translate([v, 7.2]) lid_t("hold the pad twice", 2.6);
}

// Inner face, read as is with the lid off: what goes where on the board.
module lid_inside_2d() {
    translate([125.5, 46.6]) lid_caps("WIRING", 3.2);
    lid_rule(96, 162, 43.0);
    for (r = [[38, "DATA", "GPIO4"], [32, "PAD", "GPIO8"], [26, "LDR", "GPIO9"]])
        translate([122, r[0]]) { lid_caps(r[1], 2.6, "right"); translate([1.6, 0]) lid_t(r[2], 3.0); }
    translate([140.5 - LID_LINE / 2, 25]) square([LID_LINE, 16]);
    translate([143.5, 38]) lid_caps("FUSE", 2.6);
    translate([143.5, 32]) lid_t("MF-R300", 2.8);
    translate([143.5, 26]) lid_t("3 A hold", 2.8);
    translate([135, 13.5]) lid_caps("BALLCLOCK TRAY", 2.8, "center");
    translate([135, 8.0]) lid_caps("OPEN HARDWARE · MIT", 2.4, "center");
}

// jack = false: a solid lid for a cable fed straight through the rim hole
// instead of the panel jack. centre_positive: the polarity symbol on the
// lid; set it to match the label of your adapter. inside = false leaves the
// inner face blank.
module box_lid(jack = true, centre_positive = true, inside = true) {
    x0 = box[0]; y0 = box[1]; x1 = box[2]; y1 = box[3];
    xc = (x0 + x1) / 2;
    c = 0.3;
    difference() {
        translate([x0 + c, y0 + c, lid_z]) cube([x1 - x0 - 2 * c, y1 - y0 - 2 * c, LID_T]);
        for (p = lid_bosses) translate([p[0], p[1], lid_z - eps]) {
            cylinder(d = SCREW_D, h = LID_T + 2 * eps);
            cylinder(d = HEAD_D, h = LID_HEAD_H);
        }
        // notch for the jack nut and body, open on the jack side
        if (jack) translate([jack_notch[0], jack_notch[1] - 1, lid_z - eps])
            cube([jack_notch[2] - jack_notch[0], jack_notch[3] - jack_notch[1] + 1, LID_T + 2 * eps]);
        // name on the outside in the clock's pixel font, one dot per pixel
        for (p = lid_text_dots) translate([p[0], p[1], lid_z - eps])
            cylinder(d = LID_DOT_D, h = LID_DOT_DEPTH + eps, $fn = 16);
        // maker's badge, cells merged into one shape
        translate([0, 0, lid_z - eps]) linear_extrude(LID_BADGE_DEPTH + eps)
            for (p = lid_badge) translate(p) square(LID_BADGE_CELL + 0.01, center = true);
        // labels outside, mirrored since they are read from the back
        translate([xc, 0, lid_z - eps]) mirror([1, 0, 0])
            linear_extrude(LID_LABEL_DEPTH + eps) lid_outside_2d(centre_positive);
        if (inside) translate([0, 0, lid_z + LID_T - LID_LABEL_DEPTH])
            linear_extrude(LID_LABEL_DEPTH + eps) lid_inside_2d();
    }
}
