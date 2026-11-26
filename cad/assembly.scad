// Whole clock in place, with balls, for previews.
include <tray.scad>
show_balls = true;
show_lid = true;
dark = true;  // black PETG look; false = light shades to see the back
function shade(k) = dark ? (k % 2 ? [0.16, 0.16, 0.18] : [0.1, 0.1, 0.12])
                         : (k % 2 ? [0.62, 0.66, 0.7] : [0.5, 0.55, 0.6]);
for (k = [0 : tiles - 1]) color(shade(k)) tile(k);
for (i = [0 : 3]) color(dark ? [0.08, 0.08, 0.1] : [0.4, 0.45, 0.5]) frame_piece(i);
if (show_lid) color(dark ? [0.12, 0.12, 0.14] : [0.85, 0.6, 0.3]) box_lid();
if (show_balls) color([0.96, 0.96, 0.93])
    for (c = cells) translate([c[0][0], c[0][1], ball_z]) sphere(d = ball_d, $fn = 48);
