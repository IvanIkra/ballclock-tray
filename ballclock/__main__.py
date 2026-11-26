"""Generate layout data: ``python3 -m ballclock [--ball-d MM] [--led-pitch MM] [out_dir]``."""

import argparse
import json
from dataclasses import asdict
from pathlib import Path

from .export import write_all
from .geometry import Params, jumper_lengths
from .tray import Tray
from .wled import write_test

d = Params()
ap = argparse.ArgumentParser(prog="ballclock")
ap.add_argument("out", nargs="?", default="build", type=Path)
ap.add_argument("--ball-d", type=float, default=d.ball_d, help="measured ball diameter, mm")
ap.add_argument("--led-pitch", type=float, default=d.led_pitch, help="LED pitch (10 LEDs / 10), mm")
ap.add_argument("--socket", choices="ABC", default=d.socket)
ap.add_argument("--data-in", choices=("left", "right"), default=d.data_in)
ap.add_argument("--firmware-header", type=Path, help="also write the C++ LED tables here")
a = ap.parse_args()

params = Params(ball_d=a.ball_d, led_pitch=a.led_pitch, socket=a.socket, data_in=a.data_in)
layout = write_all(a.out, params)
(a.out / "params.json").write_text(json.dumps(asdict(params), indent=1) + "\n")
write_test(a.out / "wled-test")
if a.firmware_header:
    from .export import firmware_header

    a.firmware_header.write_text(firmware_header(layout))
print(f"ball_d={params.ball_d} led_pitch={params.led_pitch} socket={params.socket}")
print(f"{len(layout.balls)} balls, {layout.width:.1f} x {layout.height:.1f} mm")
print(f"max LED offset {max(b.offset_len for b in layout.balls):.2f} mm")
print("LEDs per column:", [len(c.leds) for c in layout.columns])
print("jumpers, mm:", [round(j) for j in jumper_lengths(layout)])
posts = Tray(layout).posts()
print(f"keyholes: {posts[1][0] - posts[0][0]:.0f} mm apart, {layout.height - posts[0][1]:.0f} mm below the top edge")
