"""Shared command line for the drawing scripts in docs/."""

from __future__ import annotations

import argparse
from pathlib import Path

from ballclock.geometry import Layout, Params


def main(render) -> None:
    d = Params()
    ap = argparse.ArgumentParser()
    ap.add_argument("out", type=Path)
    ap.add_argument("--ball-d", type=float, default=d.ball_d)
    ap.add_argument("--led-pitch", type=float, default=d.led_pitch)
    a = ap.parse_args()
    a.out.write_text(render(Layout(Params(ball_d=a.ball_d, led_pitch=a.led_pitch))))
