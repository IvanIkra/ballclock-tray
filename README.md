# BallClock tray

A wall clock made of 128 table tennis balls lit by a WS2812B strip, built on a
3D-printed tray instead of glued balls on HDF. The shape and the strip layout
follow [AlexGyver/BallClock](https://github.com/AlexGyver/BallClock); the tray,
the electronics box and a stand-alone firmware for the ESP32-S3 SuperMini are
new.

<p align="center">
  <img src="docs/media/looks.gif" width="640" alt="The clock switching between several looks: warm digits, fire, rainbow, a beating heart, a swirl, DNA">
</p>

Status: the clock is built and working. A mock-up with three ball variants (whole, drilled, cut)
picked whole balls; it is in the git history up to commit 674feb5.

- [In action](#in-action)
- [Parts](#parts)
- [Layout](#layout)
- [Build](#build)
- [Tray](#tray)
- [Electronics](#electronics)
- [Assembly](#assembly)
- [Clock firmware](#clock-firmware)
- [Android app](#android-app)
- [Recipient card](#recipient-card)

## In action

At night the light sensor switches the clock to dim red digits. When a lamp
comes on it wakes up in full colour, then fades back once the lamp is off:

<p align="center">
  <img src="docs/media/night.gif" width="640" alt="Dim red digits in a dark room, full rainbow colours when a desk lamp comes on, then dim again">
</p>

| Minute change: fall | Hourly animation: fireworks |
| --- | --- |
| <img src="docs/media/minute-fall.gif" width="400" alt="Digits dropping out and new ones falling in"> | <img src="docs/media/fireworks.gif" width="400" alt="Fireworks bursting behind the time"> |

Some of the looks:

![A grid of eighteen photos of the clock with different backgrounds and digit styles](docs/media/gallery.jpg)

## Parts

| Part | Qty | Notes |
| --- | --- | --- |
| Table tennis balls 40 mm, white, no print | 128 + ~10 | spares for rejects; measure them, see [Layout](#layout) |
| WS2812B strip, 30 LED/m, 10 mm wide, IP30 | 5 m | 4.24 m used, 20 pieces |
| ESP32-S3 SuperMini (4 MB flash) | 1 + 1 | no pin headers; a spare, clone boards vary |
| 74AHCT125N, DIP-14 | 1 | 3.3 V → 5 V data level shifter |
| Resistor 330 Ω | 1 | in the data line |
| Photoresistor + resistor 10 kΩ | 1 + 1 | light sensor |
| TTP223 touch module | 1 | about 15 × 11 mm, pad A either way |
| Capacitor 1000 µF 10 V, 105 °C, 8 × 12 mm | 1 | |
| PTC fuse Bourns MF-R300 (3 A hold) | 1 | right after the jack; measure it unpowered before soldering, it should be 0.02–0.05 Ω |
| Wall adapter 5 V 4 A, plug 5.5 × 2.5 | 1 | no mains inside the clock; a thin bench-supply lead with a loose plug can drop 0.7 V at 1 A and reset the board, so test with this adapter |
| Panel DC jack 5.5 × 2.5, M11 thread | 1 | sizes in `JACK_*`, `ballclock/tray.py` |
| Heat-set inserts M3, ⌀4 × 5 mm | 8 + spares | measure, set `INSERT_D` |
| Screws M3 × 8, socket head (DIN 912) | 8 | 6 for the seams, 2 for the lid |
| Wire 0.5 mm², red and black | ~0.5 m each | power feed from the box to the buses |
| Wire 20AWG, three colours | ~3 m | jumpers, three per channel |
| Thin insulated wire | ~3 m | the two buses and the sensor wires |
| Hot glue, 1.75 mm filament offcuts | | balls; pins for the front frame |
| Black matte PETG | ~1 kg | PLA works too; PETG takes the hot glue and the strip heat better |

## Layout

`ballclock/geometry.py` is the single source of truth for the model, the
drawings and the firmware: ball centres, the hexagonal outline, LED positions,
strip order and the LED tables. The strip layout is a port of `N()` from
`BallClockGen.html`; the unit tests check it against `xyToLed` in the original
firmware.

- 7 rows of 17-18-19-20-19-18-17 balls, ~816 × 258 mm
- 30 LED/m strip in 20 vertical columns, serpentine: 1, 5, 7 × 17, 3 LEDs
- an LED is up to 11 mm off its ball centre (±10 mm horizontally, ±4.5 mm
  vertically), because the strip pitch (33.15 mm) differs from the ball pitch

**Measure before printing anything.** The defaults are 40.0 mm balls (39.6–40.0
measured, the largest taken) and a 33.15 mm LED pitch. Modern plastic "40+"
balls vary, and the socket is only 0.6 mm wider than the ball. Measure several
balls with a caliper and the length of 10 LED pitches on your strip, then build
with those values:

```bash
make BALL_D=40.2 LED_PITCH=33.2
```

The LED count per column stays 1, 5, 7 × 17, 3; a test covers that. The
build prints the largest LED offset and the jumper wire lengths for your
values.

## Build

Requires Python 3.10+ (stdlib only) and OpenSCAD 2024 or newer with the
Manifold backend. The firmware needs PlatformIO.

```bash
make            # data + STL + all checks
make previews   # build/preview_front.png, preview_back.png, preview_back_open.png
make docs       # redraw docs/*.svg from the layout
make card       # recipient card, docs/card.pdf (needs Google Chrome)
make test       # unit tests (they also check that docs/ and layout.h are current)
make lint       # ruff
```

| File in `build/` | What |
| --- | --- |
| `tile_1.stl` … `tile_4.stl` | the tray in four tiles, left to right; tile 1 holds the electronics box |
| `box_lid.stl` | box lid, two M3 × 8 screws |
| `box_lid_solid.stl` | the same lid without the jack notch, for an adapter cable fed straight through the rim hole |
| `frame_1.stl` … `frame_4.stl` | front frame: left corner, top, bottom, right corner |
| `tray.scad` | generated data for the CAD files |

`make check` verifies that every mesh is closed and fits a 290 × 290 mm bed,
that neighbouring tiles do not intersect (their OpenSCAD intersection must be
empty), that the strip covers every ball once, that each LED window stays
inside its groove and its socket, that seams keep clear of the grooves, that every insert has at least 1.6 mm of
wall, that grooves and channels stay inside the plate, and that posts and
bosses do not cover the strip.

GitHub Actions run the lint, the unit tests, the effect simulator and the
firmware build; the CAD build needs OpenSCAD with Manifold and runs locally.

## Tray

### Design

- **Printed face down**, no supports. Sockets are 45° cones (a sphere would
  need supports face down); everything on the back grows upwards.
- **Sockets**: the ball sits 0.3 mm above a flat floor; under it an LED window
  7 × 7 mm opens into a 10.6 × 3 mm groove on the back. Between the groove roof
  and the socket floor there is 1.2 mm of plastic.
- **Jumper channels**, 7 mm wide (three 20AWG wires side by side) and as deep
  as the grooves, join the strip columns; at the hexagon tips they run
  diagonally.
- **Rim** 16 mm deep along the edge, so the strip, wires, screw heads and box
  stay off the wall; the plate edge is 5 mm wider than the balls.
- **Seams** follow the hexagonal cell edges between sockets and never cross a
  groove. Neighbouring tiles overlap along the seam (the right tile holds the
  front 6.5 mm, the left one the back part), with two printed dowels and two
  M3 × 8 screws into heat-set inserts per seam. Screws and dowels sit at the
  corners between three sockets, where the plastic is thickest. Gap 0.2 mm.
- **Electronics box** is part of tile 1 at the lower left (the strip input),
  11 mm deep under the lid:
  - only the power jack goes through the bottom rim: firmware updates go over
    Wi-Fi, and USB is reachable with the lid off. The jack is a panel DC
    5.5 × 2.5 with an M11 thread, centred in the rim; its nut and body pass
    through a notch in the lid;
  - wire notches at the foot of the walls sit right above the grooves and
    channels that already pass under them, so each crossing makes one opening;
  - the lid sits on two M3 × 8 screws into inserts, 1 mm below the rim so the
    heads clear the wall. Its outer face carries the name in the clock's
    3 × 5 dots, a maker's badge (`LID_BADGE` in `ballclock/tray.py`, the
    author's GitHub identicon; put yours there), the jack polarity, voltage
    and plug size above the jack, the backup network and how to reset Wi-Fi. The inner face lists the board pins and the fuse.
- **Strip direction arrows** are engraved into the groove roof, under the
  tape, following the serpentine from the box, like the arrows on the original
  template.
- **Insert marks**: a small triangle next to every heat-set insert hole points
  at it.
- **Light sensor** hole ⌀5 mm in the top rim, pointing up.
- **Touch button** in the top rim next to it: a pocket on the inside for a
  TTP223 module (pad towards the wall) leaves 1.2 mm of plastic; a ring on the
  outside shows where to touch.
- **Front frame** around the balls, 12 mm tall (up to their equator), like the
  rails of the original. Tiles print face down, so the frame is four separate
  parts: two corner pieces and a top and a bottom straight. Its joints sit
  away from the tile seams and stiffen them. It stands on the 5 mm border of
  the plate on pins cut from 1.75 mm filament (holes ⌀1.9 × 4 mm in both
  parts) and glue.
- **Hanging**: two keyhole posts; the build prints their spacing.

Measure the heat-set inserts you bought and set `INSERT_D` in
`ballclock/tray.py` before printing. The `JACK_*` sizes there are measured on
the jack in use (M11 thread, 12.4 mm flange, 26.7 mm overall); change them if
yours differs. Mount the jack from the outside, flange on the rim, and turn
the ground lug along the wall, not towards the lid.

The polarity symbol on the lid follows your adapter: most are centre
positive; for a centre-negative one build with
`make stl JACK_CENTRE_POSITIVE=false`. The lid labels are set in
[Jost](https://github.com/indestructible-type/Jost), a free geometric sans
kept in `cad/fonts/` under the SIL Open Font License, so the lid comes out
the same on any system.

### Threaded inserts

Every hole that takes an insert has a triangle next to it. Press the inserts
before joining the tiles.

| Part | Inserts | Where |
| --- | --- | --- |
| `tile_1` | 2 | lid bosses inside the electronics box |
| `tile_2` | 2 | tongue on the left seam, top and bottom |
| `tile_3` | 2 | tongue on the left seam, top and bottom |
| `tile_4` | 2 | tongue on the left seam, top and bottom |
| **Total** | **8** | |

## Electronics

| SuperMini pin | To |
| --- | --- |
| GPIO4 | 74AHCT125 1A; 1Y → 330 Ω → strip DIN; 1OE to GND (the enable is active low) |
| GPIO8 | TTP223 output (module on 3.3 V and GND); pad A may stay open or be bridged: the level at power-on counts as "not pressed", so do not touch the pad while plugging in |
| GPIO9 (ADC1) | photoresistor to 3.3 V, and 10 kΩ to GND |
| 5V, GND | +5 V and GND after the fuse |

The spare buffers of the 74AHCT125 only need fixed levels: tie the whole top
row (pins 9, 10, 12, 13 with VCC 14) to 5 V and the bottom row (pins 1, 4, 5
with GND 7) to GND; leave the outputs 6, 8, 11 open. The strip gets 5 V and
GND straight from the supply through two buses on the back; the board shares
GND.

![Wiring diagram](docs/wiring.svg)

The SuperMini and the 74AHCT125 are drawn from the top with their real pin
order (chip notch on the left). Check the pin labels on your SuperMini before
soldering: clones differ.

![Box layout and wire runs](docs/box_layout.svg)

Where the parts sit in the box and how the wires run on the back, seen from
the back with the clock face down (so left and right are mirrored). The plate,
grooves, box walls, jack, lid bosses, notches and bus heights come from the
model; part sizes are typical, so check yours against the box before
soldering.

![Strip serpentine](docs/strip.svg)

The 20 strip pieces in their grooves, seen from the back, with the LED order
and the jumper wire lengths pad to pad.

All three drawings are generated by `docs/*.py` for the current ball size and
LED pitch: `make docs`.

## Assembly

1. Press the inserts: 2 per seam into the right tile's tongue, 2 into the lid
   bosses.
2. Join the tiles on a flat table, front down: dowels in, M3 × 8 screws from
   the back.
3. Cut the strip into 20 pieces along the cut marks (1, 5, 7 × 17, 3 LEDs)
   and lay them in the grooves, LEDs into the windows, arrows following the
   serpentine from the box (see the [strip drawing](#electronics)).
4. Solder the jumpers (+5 V, data, GND) in the channels; the lengths are on
   the strip drawing and printed by `make data`.
5. Feed power to every piece from two buses across the back, so each column
   gets +5 V and GND at both ends (jumpers) and in the middle, about every
   third LED. Every piece has cut pads on the same two lines, about 112 mm
   and 145 mm from the bottom edge in the model (between LEDs 3–4 and 4–5 of
   a 7-LED column; the ends of the 1-LED piece; the box drawing gives the
   exact values), and the strip lies with its back up, so the pads are
   reachable.
   - Run one wire across on the lower line and solder it to the +5 V pad of
     every piece, and one on the upper line to the GND pads.
   - With insulated wire, strip a 2–3 mm window right over the pad (or chain
     short pieces pad to pad), so the wire never touches the middle data pad.
   - The pieces alternate direction, so the +5 V pad changes sides from column
     to column: check the print on every pad.
   - Feed the buses from the box with a 0.5 mm² pair through the side wall
     notch, between two grooves.
   - Lay the buses along the real pads rather than the nominal heights: the
     strip pitch drifts about 1 mm over 7 LEDs.
6. Flash the SuperMini over USB, then wire the box (see the
   [box layout](#electronics)), test, and glue the balls with a drop of hot
   glue each.
7. Glue the front frame on with filament pins in the holes along the plate
   border.

## Clock firmware

`firmware/clock` is a small stand-alone firmware for the ESP32-S3 SuperMini:

- **Power-on**: a rainbow ring opens from the middle and lights every ball once
  (a dead LED shows at a glance), then the clock shows its state. It never
  waits for Wi-Fi with a dark strip: the connection comes up in the
  background.
- **Phone**: an [Android app](#android-app) finds the clock over Bluetooth
  LE. A new phone is let in by a touch of the button while the clock blinks
  "BT"; up to four phones are remembered. The app shows the settings page and
  updates the firmware.
- **Time** from NTP when the clock has Wi-Fi, else from the phone, time zone
  `MSK-3` by default, POSIX format. The clock has no battery: after a power cut
  without Wi-Fi it shows blue dashes until a phone with the app comes near.
  White dashes mean it is on Wi-Fi and waiting for the time.
- **Wi-Fi is optional** and set up on the settings page (2.4 GHz only): a list
  of networks, and why a join failed. Only the weather and NTP need it.
- **Backup network**: with no phone let in and no Wi-Fi the clock opens its own
  `BallClock-XXXX` access point with a random 8-digit password, which scrolls
  across the balls; the settings page is there, at `192.168.4.1`.
  It closes once a phone is let in or the clock is on Wi-Fi. It can also be
  opened from the app or with the button, and then closes after 15 minutes
  without requests.
- **The page on the home network** is off at first: it has no password, so
  anyone on the network could change settings or upload firmware. It is a
  switch under Wi-Fi on the page; with it off, the clock listens only on the
  backup network.
- **Settings page**, the same in the app, on the backup network and, when
  switched on, at `http://ballclock.local/` (or the clock's IP),
  self-contained (no files from the internet), gzipped when the firmware is
  built (scripts/gzip_page.py, about a third of the size) and sent in pieces
  with frames drawn between them, so the clock keeps moving while a phone on
  a weak signal loads it, laid out for the screen it is
  on: one column on a phone; on a tablet or in landscape the look (preview,
  scenes, background, digits, brightness) on the left and the rest on the
  right; on a computer three columns, with the preview and scenes kept in
  view while the rest scrolls:
  - on the first visit a short tour steps over the page, one highlighted
    section at a time; Close or Esc leaves it. "?" in the header opens a
    help page that describes everything: what the clock shows, the button,
    scenes, every background, brightness, night, weather, time and place,
    what to do when something is wrong; the tour can be taken again from
    there;
  - the current look drawn at the top as balls, and the scenes as tiles drawn
    the same way: the page gets the ball layout, the digit grid and the fonts
    from the clock (`/api/meta`) and draws a still frame of each look with
    the clock's palettes and its background formulas; the one on the clock
    is outlined; tap + to keep the current look and give it a name of its
    own (Morning, Party…; without one it is called after what it shows),
    Edit to rename, replace or delete; the name shows under the tile and
    under the preview at the top;
    switching scenes by itself is a switch, with how often shown under it
    (presets from every minute to once a day, or your own hours and minutes);
  - backgrounds, palettes as colour strips and digit colours as swatches;
    only the controls the chosen background uses are shown; the background
    level dims the background next to the digits;
  - "Play the minute change now" replays the chosen minute change on the
    clock (`/api/trans`), as "Play the hourly animation now" does for the
    chime;
  - brightness of the whole clock (the page says where auto brightness is
    now), night mode, extras;
  - weather: on or off, the current reading, and what uses it (the outside
    temperature, the weather background);
  - time and place: search a town (open-meteo geocoding, from the phone) to
    set the location and the time zone at once, or pick the zone from a list
    or "this device's time zone"; the POSIX rule stays editable; where the
    time came from, and a button that sets it from the phone or computer;
  - Wi-Fi (join, forget), the backup network and, in the app, the phones the
    clock remembers;
  - device: signal, address, uptime, firmware version; under Update
    and reset, the firmware upload (a progress bar on the page, a green ring
    with the percent on the clock, a wrong file is refused and the old
    firmware stays) and two resets: settings only (Wi-Fi and phones stay) or
    full (forgets them too).

  Changes go out one request at a time and merge while one is on the way, so
  a weak link is not flooded; when the clock stops answering the page says
  so and sends what is pending once it is back.
- **Look** = background + palette + digit font and style + minute change, each
  picked on its own, as in AlexGyver's firmware:
  - backgrounds: none, gradient at any angle and Perlin noise (both from
    AlexGyver), fire, plasma, ripples, stars, rain, lava lamp, sky (colour and
    sun position from the real sun at your location), Game of Life on the
    hexagonal grid, hourglass (sand fills the clock over the hour), weather
    (sky, clouds, rain, snow or a storm from the forecast), and sixteen made
    to be watched on their own: a beating heart sending out rings, fireflies,
    a turning swirl, a snake that hunts for food on the ball grid, bouncing
    balls with trails, an equalizer, a mood light (the whole clock in one
    slowly changing colour), code rain, meteors, a kaleidoscope, a radar
    sweep, a pendulum wave, rising bubbles, an aurora, a warp jump and a
    turning DNA helix;
  - 31 palettes from AlexGyver's firmware, background brightness, speed,
    scale;
  - fonts: plain 3×5, slanted 3×5, wide 4×5; styles: solid colour, palette,
    rainbow, inverse (digits cut out of the background), glow (a halo around
    the digits); the colon fades in and out;
  - **one look gallery**: every background and animation in one place,
    grouped by feel (Calm, Lively, Sky and weather, Your own), each a
    moving tile; on a phone each group is a row that swipes sideways.
    **Show the time** puts the digits over the chosen look or leaves the
    look alone (the night mode still shows the time); Dark without the
    time leaves every ball off. Under the gallery, only the settings the
    chosen look has. Scene tiles without the time say so;
  - **your own animations**, made in a studio: a screen of its own with
    the animation pinned at the top while it is changed. Up to four
    layered ones start from ready-made mixes (Sea, Storm, Fireplace…):
    up to three layers, each a kind of motion (colour wash, gradient,
    waves, clouds, sparkles, comets, rings, orbits, rain, scanner, pulse,
    spiral, bouncing dots) with its own palette, brightness, speed, size,
    amount and direction, shown on its own in a small preview, mixed onto
    the layers behind by adding, keeping the brighter, covering or masking,
    and hidden for a while if wanted. The page runs the clock's formulas
    for its previews, and the clock follows every change at once. They
    live in small files on the spare flash partition (LittleFS), not in
    the settings, so adding them left the settings as they were; a deleted
    one turns the scenes that showed it into the plain time;
  - **Solid colour**: the whole clock in one colour as a backlight, from
    swatches or any colour; its hue and saturation live in the look's
    direction and size, so it fits in a scene like any background;
  - **own palettes**: up to four, each of two to six colours picked on the
    page, smooth (wrapping back to the first) or in stripes, with a name;
    they work wherever a palette does, own animations included, and live
    in small files next to the own animations;
  - **service mode** (Device → Service mode…): a screen that shows a test
    on the clock instead of the time while it is open: every ball in one
    colour, one ball tapped on a picture of the clock, a ball running along
    the strip in wiring order, or red, green, blue and white in turn; below,
    the firmware, uptime, why it last started (a brownout points to the
    power supply), signal, current, light sensor, memory and flash. The
    test ends when the screen closes, or two minutes after the page last
    asked;
  - **painted animations**: up to four more, drawn ball by ball on a big
    picture of the clock in 16 colours of the owner's choice. Up to 32
    frames each, with copy, move, shift, mirror, undo, a faint view of the
    frame before, the time each frame shows and an optional fade between
    frames; about 2 KB a painting in the same files;
  - minute change: none, fade, roll, fall (balls drop out and new ones fall
    in), dissolve, random.
- **Digits stand out**: the balls touch and light bleeds between them, so a
  background ball close to a digit in colour and nearly as bright merges
  with it. The background gives way where that happens: such a ball is
  dimmed until it looks clearly darker than the digit (about a third as
  bright to the eye, a tenth of the light), a ball of another colour a
  little less. Balls next to a digit get the full effect, the rest half;
  the colours away from the digits stay as they were. One setting for all
  scenes, on by default; cut-out digits and the plain dark background are
  left alone.
- **Scenes**: the clock comes with ten: six with the time (warm plain
  digits, fire, aurora, the real sky, a rainbow with the digits cut out, a
  sunset lava lamp) and four animations without it (heart, fireflies,
  swirl, snake), and has room for two more; save, replace or delete them on
  the page, step through them with the button, or let the clock change them
  every N minutes (switching by itself leaves out the scenes without the
  time, so it is never gone for long). Their names live in a small file
  next to the own animations, so naming them left the settings as they
  were. A settings reset brings the ten back, unnamed.
- **Smooth changes**: a new scene, background or style, the night mode, the
  hourly animation and the scrolling address blend in over 0.6 s; brightness
  glides. The previews on the settings page move as the clock does: the
  newer animations keep no state, so the page runs the clock's own formulas,
  and the older ones that do (fire, the snake, Life) are imitated. Fire, stars, rain, the snake, the bouncing balls and the equalizer
  appear already going.
- **Extras**: a leading zero (07:30) and a steady colon if wanted, a seconds
  dot running around the edge once a minute, an hourly
  animation (rainbow wave or fireworks), the outside temperature every N
  minutes (colour from blue to red).
- **Weather** from [open-meteo.com](https://open-meteo.com) (no key, plain HTTP,
  every 15 minutes) for the location set on the page; off by default, and only
  with Wi-Fi.
- **Night mode** by schedule (23:00–07:00 by default) or by the light sensor:
  digits only, in the night colour and brightness.
- **Button**: short press — next saved scene (next background if none is
  saved); double press — next background. Dots along the bottom row show for
  a moment which scene (or background) of how many is on; the 29 backgrounds
  do not fit the row's 17 balls, so they show as a bar up to the current
  one. Held for 2 s, the clock goes dark
  and a ring of edge balls fills clockwise from the top middle, with a label
  in the middle saying what letting go does:
  - "AP" in blue (2–3.5 s) — let go and the backup network opens, and its
    password scrolls across the balls twice (a press stops it);
  - "RST" in red (from 3.5 s) — keep holding until the ring closes at 4.5 s
    (letting go before that cancels). "RST" then blinks and the ring runs
    back over 5 s: hold again within that time and the clock fills red from
    the bottom over 3 s, then forgets Wi-Fi and the phones and restarts. Letting
    go during the fill, a tap or no second hold cancels, so a reset takes two
    full holds.

  Nothing needs a longer hold: the TTP223 recalibrates after several seconds
  of touch and then reads as released.

  Holding the pad while
  plugging in does nothing useful: the TTP223 calibrates at power-on.
- **Auto brightness** from the light sensor, between the two limits set on the
  page; it follows the square of the reading, so a dim room gets a dim clock.
  A software current limit keeps the strip under 2.5 A whatever is shown.
- **Weather** requests run in their own task, so a slow server never stalls
  the animations.
- **Strip** on GPIO4 through the ESP32-S3 LCD peripheral with DMA: the frame
  is encoded in RAM and sent without the CPU, so Wi-Fi and flash writes do not
  disturb the LEDs. (The RMT output used before needs an interrupt every 48
  bits; when it ran late, the balls after that point flashed in random
  colours for a frame.)

```bash
make firmware                                  # regenerate LED tables, build
cd firmware/clock && pio run -t upload         # flash over USB
make sim                                       # preview the effects, see below
make mock                                      # the settings page without the clock
```

The SuperMini has no USB-serial chip: the USB-C port goes straight to the
ESP32-S3. If the first upload does not find the port, hold BOOT while plugging
the board in. After that, updates come with the app: it offers to update a
clock whose firmware is older than the one inside it. Without the app, upload
`firmware/clock/.pio/build/supermini_s3/firmware.bin` on the settings page
(Device → Update and reset; `/update` leads there too), on the backup network
or with the page switched on for the home network. Raise `kVersion` in
`main.cpp` with each release; the page shows it.

A clock coming from version 1.x should keep its Wi-Fi network through the
update; the setup network `BallClock-Setup` is gone.

**Strip test.** `pio run -d firmware/clock -e striptest` builds a small
firmware that checks the data line on its own: every free GPIO sends a frame
in which the first n LEDs light green (every fifth red), n being the GPIO
number, so a working line on GPIO4 shows 4 lit LEDs and the rest dark. Upload
`firmware/clock/.pio/build/striptest/firmware.bin` on the settings page (over
Wi-Fi or the backup network), then
the clock firmware back at the strip test's own plain `/update` page. If the whole strip stays white instead and
ignores the settings, the LEDs read every bit as 1: the data high level is too
low. With the clock powered, 74AHCT125 pin 3 and the strip DIN should both
swing to about 5 V; a high near 2.7 V at DIN means the 10 kΩ sensor resistor
sits in the data line in place of the 330 Ω one.

**Settings page without the clock.** `make mock` serves the page from
`src/page.h` at `http://localhost:8765/` with a stand-in for the clock's API
(`firmware/clock/mock/clock_mock.py`), which takes the field names and limits
from the firmware headers. `tests/test_page.py` checks that every setting the
page sends exists in the firmware and that its label lists match the
firmware's lists.

The renderer (`engine.h` and the files next to it) has no Arduino
dependencies. `make sim` builds it with the desktop compiler, runs a set of
scenarios (every background, style, font and transition, the seconds dot, the
temperature, the hourly animations, the night mode and its fade, the
power-on intro, a scene change with its dots, the factory scenes, the
scrolling address, the button hold ring, the update progress) and writes contact sheets to `build/sim/*.png`: several
frames of one scenario under each other. `contrast.png` shows hard looks as
the eye sees them in a room (gamma 1/2.2 and some light bleeding into the
touching balls, where the other sheets lift dim colours for a monitor):
on the left with the background not giving way, on the right with the
default.

## Android app

`android/` is the app the clock's owner uses (Android 8 or newer, in English):

- finds the clock with its own search, which also lists a clock the phone is
  already paired with, and pairs with it by a touch of the clock's button;
- asks to switch Bluetooth on when it is off;
- shows the clock's settings page, carried inside the APK, over Bluetooth;
- sets the clock's time on every connection, and on Android 12 or newer also
  when the phone comes near with the app closed, so the time returns after a
  power cut (some phones need the app allowed to run in the background);
- updates the clock's firmware over Bluetooth from the copy inside the APK.

Build it with a JDK 17 and an Android SDK (platform 36); Python 3 is needed to
take the page out of `page.h`:

```bash
make firmware                                  # the firmware the APK carries
cd android && ./gradlew assembleDebug          # app/build/outputs/apk/debug/
```

A debug build works without the firmware and then offers no update; a release
build refuses to.

**Without a clock** (an emulator has no usable Bluetooth): run `make mock`, tap
the app's version number seven times and enter `http://10.0.2.2:8765` (the
emulator's name for the computer; a phone on the same network needs the
computer's address and a mock that listens there; a clock on Wi-Fi with its
page switched on for the home network works as `http://<clock-ip>`). Only debug builds have this.

**Releases.** A tag `v<kVersion>` builds the firmware and a signed
`ballclock.apk` and publishes both as a GitHub release. It needs a signing key,
made once and kept outside the repository. Keep a copy: an app signed with
another key cannot replace the installed one.

```bash
keytool -genkeypair -keystore ~/ballclock.jks -alias ballclock -keyalg RSA -keysize 4096 -validity 10000
```

```bash
base64 < ~/ballclock.jks | gh secret set BALLCLOCK_KEYSTORE_BASE64
```

```bash
gh secret set BALLCLOCK_KEYSTORE_PASSWORD
```

```bash
gh secret set BALLCLOCK_KEY_ALIAS --body ballclock
```

```bash
gh secret set BALLCLOCK_KEY_PASSWORD
```

```bash
git tag v2.1 && git push origin v2.1
```

For a signed build on your own computer, copy `.env.example` to `.env` and fill
it in; `BALLCLOCK_KEYSTORE` is the path to the key file.

## Recipient card

`docs/card.pdf` is a card to put in the box with the clock: how to plug it in,
install the app (a QR code to the latest release), pair and use the button.
Print it on one side of an A4 sheet, fold the top half back, then fold in half
again like a book, with the two instruction pages inside: an A6 card with a
cover and a back. `make card` redraws it from `docs/card.py` (printing to PDF
needs Google Chrome). The code works once a release exists.

**Before giving the clock away**, reset it fully (hold the button twice, or
Device → Update and reset on the page), so it forgets your Wi-Fi and phones.
Then power it up and check: blue dashes, the `BallClock-XXXX` network is open,
and a new phone pairs with a touch.

## Credits

Ball layout, display shape, the three digit fonts, the 31 palettes, the
gradient and noise backgrounds and the soft colon come from
[AlexGyver/BallClock](https://github.com/AlexGyver/BallClock) by AlexGyver,
MIT License. The gradient palettes there come from FastLED and cpt-city.
