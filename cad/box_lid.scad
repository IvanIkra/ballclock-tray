// Electronics box lid, outer face down on the bed.
// -D jack=false: solid lid, no notch for the panel jack
// -D centre_positive=false: the polarity symbol for a centre-negative adapter
include <tray.scad>
jack = true;
centre_positive = true;
translate([0, 0, RIM_H - LID_RECESS]) box_lid(jack, centre_positive);
