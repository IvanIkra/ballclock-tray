// Variant B jig: a cup that holds the ball with a guide for a drill or a
// soldering iron tip. The hole comes out at the bottom of the ball; when
// gluing, turn the ball so the hole sits over the LED window.
include <common.scad>

hole_d = 9;        // finished hole in the ball
guide_clear = 0.4;
cup_depth = 14;
base_t = 18;       // guide length under the ball
body_d = ball_d + 16;

difference() {
    cylinder(d = body_d, h = base_t + cup_depth);
    translate([0, 0, base_t + sock_r]) sphere(r = sock_r);
    translate([0, 0, -eps]) cylinder(d = hole_d + guide_clear, h = base_t + sock_r);
    // finger notches to lift the ball out
    for (a = [0, 180])
        rotate(a) translate([body_d / 2, 0, base_t + cup_depth])
            scale([1, 1, 0.8]) sphere(r = 12);
}
