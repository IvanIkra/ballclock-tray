// Electronics box lid, outer face down on the bed.
// -D jack=false: solid lid, no notch for the panel jack
include <tray.scad>
jack = true;
translate([0, 0, RIM_H - LID_RECESS]) box_lid(jack);
