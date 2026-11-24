// Stage 1 mock-up: three sockets of one strip column, variants A, B, C.
include <common.scad>

wall = 4;          // plastic around the socket rim
open_r = sqrt(sock_r * sock_r - (sock_r - sock_depth) * (sock_r - sock_depth));

module body() {
    hull()
        for (c = test_cells)
            translate([c[1][0], c[1][1], 0])
                cylinder(r = open_r + wall, h = plate_t);
}

difference() {
    body();
    for (c = test_cells) {
        socket_cut(c[1], c[0]);
        window_cut(c[2]);
    }
    // groove runs out of both ends so the tape and wires can pass
    groove_cut(0, -200, 200);
    // variant letters on the back, beside each socket
    for (c = test_cells)
        back_label([c[1][0] + sign(c[1][0] - c[2][0]) * 8, c[1][1]], c[0]);
}
