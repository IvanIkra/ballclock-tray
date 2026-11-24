// Shared tray features. Z = 0 is the back face; sockets open towards +Z.
include <../build/layout.scad>

$fn = 96;

eps = 0.01;
sock_r = (ball_d + sock_clear) / 2;
z_roof = groove_d;                  // groove roof (tape LEDs face +Z here)
z_bottom = groove_d + floor;        // lowest point of an A/B socket
plate_t = z_bottom + sock_depth;    // front face
z_cut = z_bottom + cut_h;           // variant C seat plane

// Spherical socket cut into the front face at (x, y).
module socket_cut(xy, variant) {
    translate([xy[0], xy[1], z_bottom + sock_r])
        if (variant == "C")
            intersection() {
                sphere(r = sock_r);
                translate([-sock_r, -sock_r, z_cut - z_bottom - sock_r])
                    cube([2 * sock_r, 2 * sock_r, 2 * sock_r]);
            }
        else
            sphere(r = sock_r);
}

// LED window from the groove roof up into the socket.
module window_cut(xy) {
    translate([xy[0] - win / 2, xy[1] - win / 2, z_roof - eps])
        cube([win, win, plate_t]);
}

// Vertical tape groove on the back.
module groove_cut(x, y0, y1) {
    translate([x - groove_w / 2, y0, -eps])
        cube([groove_w, y1 - y0, groove_d + eps]);
}

// Text engraved into the back face, readable from the back.
module back_label(xy, txt, size = 7, depth = 0.6) {
    translate([xy[0], xy[1], -eps])
        linear_extrude(depth + eps)
            mirror([1, 0, 0])
                text(txt, size = size, halign = "center", valign = "center",
                     font = "Liberation Sans:style=Bold");
}
