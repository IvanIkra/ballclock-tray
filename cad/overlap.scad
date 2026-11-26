// Check: neighbouring tiles must not intersect. Rendering this with s = 0..2
// must give an empty object.
include <tray.scad>
s = 0;
intersection() { tile(s); tile(s + 1); }
