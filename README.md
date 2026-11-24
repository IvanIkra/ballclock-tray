# BallClock tray

A wall clock made of 128 table tennis balls lit by a WS2812B strip, built on a
3D-printed tray instead of glued balls on HDF. The shape and the strip layout
follow [AlexGyver/BallClock](https://github.com/AlexGyver/BallClock); the tray,
electronics and firmware (WLED + a clock usermod) are new.

Status: **stage 1** — mock-up and jigs to choose the ball variant.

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
   strip DIN. Tie the unused inputs 2A–4A to GND and their OE pins to 5 V.
   The strip gets 5 V and GND straight from the supply; the board shares GND.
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

## Credits

Ball layout, display shape and the 3×5 diagonal font come from
[AlexGyver/BallClock](https://github.com/AlexGyver/BallClock) by AlexGyver,
MIT License.
