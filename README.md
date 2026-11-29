# BallClock tray

A wall clock made of 128 table tennis balls lit by a WS2812B strip, built on a
3D-printed tray instead of glued balls on HDF. The shape and the strip layout
follow [AlexGyver/BallClock](https://github.com/AlexGyver/BallClock); the tray,
electronics and firmware (WLED + a clock usermod) are new.

Status: **stage 2** — tray tiles, electronics box and clock firmware for
whole balls (variant A, chosen on the mock-up).

## Layout

`ballclock/geometry.py` is the single source of truth for the model and the
firmware: ball centres, the hexagonal outline, LED positions, strip order and
the WLED ledmap. The strip layout is a port of `N()` from
`BallClockGen.html`; the unit tests check it against `xyToLed` in the original
firmware.

- 7 rows of 17-18-19-20-19-18-17 balls, ~814 × 257 mm
- 30 LED/m strip in 20 vertical columns, serpentine: 1, 5, 7 × 17, 3 LEDs
- an LED is up to 10.8 mm off its ball centre (±10 mm horizontally, ±4.2 mm
  vertically), because the strip pitch (33.15 mm) differs from the ball pitch

**Measure before printing anything.** 39.9 mm is the old celluloid ball size;
most modern plastic "40+" balls are larger, and the socket is only 0.6 mm
wider than the ball. Measure several balls with a caliper and the length of
10 LED pitches on your strip, then build with those values:

```bash
make BALL_D=40.2 LED_PITCH=33.2
```

The LED count per column stays 1, 5, 7 × 17, 3; a test covers that. The
build prints the largest LED offset for your values.

## Build

Requires Python 3.10+ (stdlib only) and OpenSCAD 2024 or newer with the
Manifold backend.

```bash
make          # data + STL + checks
make test     # unit tests
```

Outputs in `build/`:

| File | What |
| --- | --- |
| `test.stl` | mock-up: 3 sockets of one middle column, variants A, B, C |
| `jig_hole.stl` | variant B: cup with a guide for a drill or soldering iron |
| `jig_cut.stl` | variant C: seat that leaves a 5 mm cap under a flat face |
| `layout.scad` | generated layout data for the CAD files |
| `ledmap.json` | WLED ledmap, 39 × 7 virtual grid |
| `wled-test/` | WLED `cfg.json` and `presets.json` for the mock-up |

`make check` verifies that every mesh is closed and fits a 290 × 290 mm bed,
that the strip covers every ball once, that each LED window stays inside its
groove and its socket, and (for variant C) that the LED is under the cut opening.

## Stage 1: mock-up

Print `test.stl` sockets up, no supports, black PETG. It is cut from the end
of a middle strip column, so it includes the worst LED offset (10.8 mm). The
letters on the back mark the variants:

| Variant | Ball | Socket |
| --- | --- | --- |
| A | whole, LED under the shell | spherical, 8 mm deep, 7 × 7 mm window |
| B | ⌀ 9 mm hole, turned over the LED | same as A |
| C | 5 mm cap cut off (⌀ ~26.6 mm opening) | flat seat at the cut plane |

1. Cut 3 LEDs off the strip. Lay them in the back groove, LEDs facing the
   windows, data input at the **A** end.
2. Wire a Wemos D1 mini. 74AHCT125: VCC to 5 V, GND to GND, **1OE to GND**
   (the enable is active low), 1A from GPIO3 (RX), 1Y through 330 Ω to the
   strip DIN. The spare buffers only need fixed levels: tie the whole top row
   (pins 9, 10, 12, 13 with VCC 14) to 5 V and the bottom row (pins 1, 4, 5
   with GND 7) to GND; leave the outputs 6, 8, 11 open. The strip gets 5 V and
   GND straight from the supply; the board shares GND. See the
   [wiring diagram](#wiring).
3. Flash stock WLED for ESP8266 (`WLED_x.y.z_ESP8266.bin`) via
   [install.wled.me](https://install.wled.me) or esptool:

   ```bash
   esptool.py --port <port> write_flash 0x0 WLED_ESP8266.bin
   ```

4. Stock WLED starts its own `WLED-AP` access point (password `wled1234`).
   Join it, open `http://4.3.2.1/edit`, upload `build/wled-test/cfg.json` and
   `presets.json`, then reboot (`http://4.3.2.1/reset`). From now on the
   access point is `BallClock-Setup` with the same password.
5. Prepare one ball per variant (jigs for B and C), glue them with a drop of hot
   glue and go through the presets: white at 50 %, 100 % and minimum, pure
   red/green/blue, warm white, ball B alone (its neighbours are explicitly black), rainbow.

What to look at, in the dark and in daylight:

- does the ball glow evenly, or is the off-centre LED visible as a spot
- is a whole ball bright enough in daylight
- how much light leaks into unlit neighbours
- does the black plastic glow around the window
- fit: gap, wobble, hot glue hold, ball deformation from the glue
- the strip sits in the groove, LEDs line up with the windows
- for B and C: time per ball and neatness (× 128)

## Stage 2: tray

```bash
make            # STL for both stages + all checks
make previews   # build/preview_front.png, preview_back.png, preview_back_open.png
```

| File | What |
| --- | --- |
| `tile_1.stl` … `tile_4.stl` | the tray in four tiles, left to right; tile 1 holds the electronics box |
| `box_lid.stl` | box lid, two M3 × 8 screws |
| `frame_1.stl` … `frame_4.stl` | front frame: left corner, top, bottom, right corner |

### Design

- **Printed face down**, no supports. Sockets are 45° cones (a sphere would
  need supports face down); everything on the back grows upwards.
- **Sockets**: the ball sits 0.3 mm above a flat floor; under it an LED window
  7 × 7 mm opens into a 10.6 × 3 mm groove on the back. Between the groove roof
  and the socket floor there is 1.2 mm of plastic, as on the mock-up.
- **Jumper channels**, 7 mm wide (three 20AWG wires side by side) and as deep
  as the grooves, join the strip columns; at the hexagon tips they run
  diagonally.
- **Rim** 16 mm deep along the edge, so the strip, wires, screw heads and box
  stay off the wall; the plate edge is 5 mm wider than the balls.
- **Seams** follow the hexagonal cell edges between sockets and never cross a
  groove. Neighbouring tiles overlap along the seam (the right tile holds the
  front 6.5 mm, the left one the back part), with two dowels and two M3 × 8
  screws (socket head, DIN 912) into heat-set inserts M3, ⌀4 × 5 mm, per seam. Screws and
  dowels sit at the corners between three sockets, where the plastic is
  thickest. Gap 0.2 mm.
- **Electronics box** is part of tile 1 at the lower left (the strip input):
  only the power jack in the bottom rim (firmware updates go over Wi-Fi, USB
  is reachable with the lid off). The jack is a panel DC 5.5 × 2.5 with an M11
  thread, centred in the rim; the box is only 11 mm deep under the lid, so the
  jack nut and body pass through a notch in the lid, wire notches in the walls right above the grooves and channels that already pass under them (one opening per crossing), lid on two M3 × 8 screws into inserts, recessed 1 mm below the rim so
  the heads clear the wall.
- **Strip direction arrows** are engraved into the groove roof, under the
  tape, following the serpentine from the box, like the arrows on the original
  template.
- **Insert marks**: a small triangle next to every heat-set insert hole points
  at it, so it is clear where the inserts go.
- **Light sensor** hole ⌀5 mm in the top rim, pointing up.
- **Touch button** in the top rim next to it: a pocket on the inside for a
  TTP223 module (about 15 × 11 mm, pad towards the wall) leaves 1.2 mm of
  plastic; a ring on the outside shows where to touch.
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

### Threaded insert guide

Every hole that takes a heat-set insert (M3, ⌀4 × 5 mm) has a small triangle
next to it, pointing at the hole. Press the inserts before joining the tiles.

| Part | Inserts | Where |
| --- | --- | --- |
| `tile_1` | 2 | lid bosses inside the electronics box |
| `tile_2` | 2 | tongue on the left seam, top and bottom |
| `tile_3` | 2 | tongue on the left seam, top and bottom |
| `tile_4` | 2 | tongue on the left seam, top and bottom |
| **Total** | **8** | |

### Checks

`make check` also verifies that the tiles fit the bed and do not intersect
each other (OpenSCAD intersection of neighbours must be empty), that seams
keep clear of the grooves, that every insert has at least 1.6 mm of wall,
that grooves and channels stay inside the plate, and that posts and bosses do
not cover the strip.

### Assembly order

1. Press the inserts: 2 per seam into the right tile's tongue, 2 into the lid
   bosses.
2. Join the tiles on a flat table, front down: dowels in, M3 × 8 screws from
   the back.
3. Cut the strip into 20 pieces along the cut marks (1, 5, 7 × 17, 3 LEDs)
   and lay them in the grooves, LEDs into the windows, arrows following the
   serpentine from the box.
4. Solder the jumpers (+5 V, data, GND) in the channels; lengths are printed by
   `make data`.
5. Feed power to every piece from two buses across the back, so each column
   gets +5 V and GND at both ends (jumpers) and in the middle, about every
   third LED. Every piece has cut pads on the same two lines, y = 112 mm
   and 145 mm in the model (between LEDs 3–4 and 4–5 of a 7-LED column;
   the ends of the 1-LED piece), and the strip lies with its
   back up, so the pads are reachable. Run one wire across at 112 mm and
   solder it to the +5 V pad of every piece, and one at 145 mm to the GND
   pads. With insulated wire, strip a 2–3 mm window right over the pad (or
   chain short pieces pad to pad), so the wire never touches the middle data
   pad. The pieces alternate direction, so the +5 V pad changes sides from
   column to column: check the print on every pad. Feed the buses from the
   box with a 0.5 mm² pair through the side wall notch, between two grooves.
   Lay the buses along the real pads rather than the nominal heights: the
   strip pitch drifts about 1 mm over 7 LEDs.
6. Wire the box (see the [box layout](#wiring)), test, then glue the balls
   with a drop of hot glue each.
7. Glue the front frame on with filament pins in the holes along the plate
   border.

## Clock firmware

`firmware/clock` is a small stand-alone firmware for the D1 mini (no WLED):

- **Wi-Fi setup**: on first start the clock opens the `BallClock-Setup` access
  point; a phone that joins it gets a captive portal to pick the home network.
  Blue pulsing dashes on the clock mean "set up Wi-Fi", white dashes mean
  "waiting for the time".
- **Time** from NTP, time zone `MSK-3` (Moscow) by default, POSIX format.
- **Settings page** at `http://ballclock.local/` (or the clock's IP): every
  option below, scenes, location, time zone. Firmware updates at `/update`
  (upload a `.bin`).
- **Look** = background + palette + digit font and style + minute change, each
  picked on its own, as in AlexGyver's firmware:
  - backgrounds: none, gradient at any angle and Perlin noise (both from
    AlexGyver), fire, plasma, ripples, stars, rain, lava lamp, sky (colour and
    sun position from the real sun at your location), Game of Life on the
    hexagonal grid, hourglass (sand fills the clock over the hour), weather
    (sky, clouds, rain, snow or a storm from the forecast);
  - 31 palettes from AlexGyver's firmware, background brightness, speed,
    scale;
  - fonts: plain 3×5, slanted 3×5, wide 4×5; styles: solid colour, palette,
    rainbow, inverse (digits cut out of the background), glow (a halo around
    the digits); the colon fades in and out;
  - minute change: none, fade, roll, fall (balls drop out and new ones fall
    in), dissolve, random.
- **Scenes**: save up to 8 looks and step through them with the button, or let
  the clock change them every N minutes.
- **Extras**: a seconds dot running around the edge once a minute, an hourly
  animation (rainbow wave or fireworks), the outside temperature every N
  minutes (colour from blue to red).
- **Weather** from [open-meteo.com](https://open-meteo.com) (no key, plain HTTP,
  every 15 minutes) for the location set on the page; off by default.
- **Night mode** by schedule (23:00–07:00 by default) or by the light sensor:
  digits only, in the night colour and brightness.
- **Button**: short press — next saved scene (next background if none is
  saved); double press — next background; hold 5 s — forget Wi-Fi and restart
  into setup.
- **Auto brightness** from the light sensor; a software current limit keeps the
  strip under 2.5 A whatever is shown.
- **Strip** on GPIO3 (RX) through the ESP8266 DMA driver, so Wi-Fi does not
  disturb the LED timing.

```bash
make firmware                                  # regenerate LED tables, build
cd firmware/clock && pio run -t upload         # flash over USB
make sim                                       # preview the effects, see below
```

The renderer (`engine.h` and the files next to it) has no Arduino
dependencies. `make sim` builds it with the desktop compiler, runs a set of
scenarios (every background, style, font and transition, the seconds dot, the
temperature, the hourly animations, the night mode) and writes contact sheets
to `build/sim/*.png`: several frames of one scenario under each other. The
settings layout changed in this version, so the clock starts with defaults
after the update.

### Wiring

![Wiring diagram](docs/wiring.svg)

The D1 mini and the 74AHCT125 are drawn from the top with their real pin
order (chip notch on the left). Regenerate the picture with
`python3 docs/wiring.py docs/wiring.svg`.

![Box layout and wire runs](docs/box_layout.svg)

Where the parts sit in the box and how the wires run on the back, seen from
the back with the clock face down (so left and right are mirrored). The box
walls, jack, lid bosses, grooves and notches come from `ballclock/tray.py`;
part sizes are typical, so check yours against the box before soldering.
Regenerate with `python3 docs/box_layout.py docs/box_layout.svg`.

| Pin | To |
| --- | --- |
| RX (GPIO3) | 74AHCT125 1A; 1Y → 330 Ω → strip DIN |
| D2 (GPIO4) | touch module TTP223 output (VCC 3.3 V, GND); bridge its pad A so the output goes low on touch, like a button to GND |
| A0 | photoresistor → 3.3 V, and 10 kΩ → GND |
| 5V, G | +5 V and GND after the fuse |

## Credits

Ball layout, display shape, the three digit fonts, the 31 palettes, the
gradient and noise backgrounds and the soft colon come from
[AlexGyver/BallClock](https://github.com/AlexGyver/BallClock) by AlexGyver,
MIT License. The gradient palettes there come from FastLED and cpt-city.
