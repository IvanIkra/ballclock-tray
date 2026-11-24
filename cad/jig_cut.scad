// Variant C jig: the ball drops into a seat so that a cap of cut_h sticks
// out of the flat underside. The underside is the cut plane: lay the jig
// over the edge of a table (the tab clamps there) and run a sharp or hot
// blade flat along it. Printed as is, underside on the bed, no supports.
include <common.scad>

plate = ball_d + 24;
plate_t_j = 8;
tab = 60;          // clamp tab
cut_r = sqrt(sock_r * sock_r - (sock_r - cut_h) * (sock_r - cut_h));

difference() {
    union() {
        translate([-plate / 2, -plate / 2, 0]) cube([plate, plate, plate_t_j]);
        translate([plate / 2 - eps, -plate / 4, 0]) cube([tab, plate / 2, plate_t_j]);
    }
    // ball centre sits sock_r - cut_h above the cut plane (z = 0)
    translate([0, 0, sock_r - cut_h]) sphere(r = sock_r);
}

echo(cut_diameter = 2 * cut_r);
