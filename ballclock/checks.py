"""Automatic checks for the layout and the exported meshes."""

from __future__ import annotations

import json
import struct
import sys
from collections import Counter
from pathlib import Path

from .export import TRAY
from .geometry import Layout, Params

BED = 290.0  # usable print area, mm


def read_stl(path: Path) -> list[tuple[tuple[float, float, float], ...]]:
    data = path.read_bytes()
    if data[:5] == b"solid" and b"facet" in data[:400]:
        tris, cur = [], []
        for line in data.decode().splitlines():
            parts = line.split()
            if parts and parts[0] == "vertex":
                cur.append(tuple(float(v) for v in parts[1:4]))
                if len(cur) == 3:
                    tris.append(tuple(cur))
                    cur = []
        return tris
    (n,) = struct.unpack_from("<I", data, 80)
    tris = []
    for i in range(n):
        v = struct.unpack_from("<12f", data, 84 + i * 50)
        tris.append((v[3:6], v[6:9], v[9:12]))
    return tris


def mesh_report(path: Path) -> tuple[bool, tuple[float, float, float]]:
    """(watertight, bounding box size). Watertight = every edge is used by
    exactly two triangles, once in each direction."""
    tris = read_stl(path)
    edges: Counter = Counter()
    lo = [float("inf")] * 3
    hi = [float("-inf")] * 3
    for t in tris:
        keys = [tuple(round(c, 4) for c in v) for v in t]
        for a, b in ((0, 1), (1, 2), (2, 0)):
            edges[(keys[a], keys[b])] += 1
        for v in t:
            for k in range(3):
                lo[k] = min(lo[k], v[k])
                hi[k] = max(hi[k], v[k])
    closed = all(c == 1 and edges.get((b, a)) == 1 for (a, b), c in edges.items())
    return closed, tuple(h - l for h, l in zip(hi, lo))


def layout_problems(layout: Layout) -> list[str]:
    out = []
    p = layout.p
    if len(layout.balls) != len(layout.ball_grid):
        out.append(f"{len(layout.balls)} LEDs for {len(layout.ball_grid)} balls")
    if sorted((b.gx, b.gy) for b in layout.balls) != sorted(layout.ball_grid):
        out.append("strip does not cover every ball exactly once")
    sock_r = (p.ball_d + TRAY["sock_clear"]) / 2
    depth = TRAY["sock_depth"] if p.socket != "C" else TRAY["sock_depth"] - TRAY["cut_h"]
    # radius of the socket at the height of the window top edge: the window
    # must open fully inside the socket wall
    rim = sock_r - TRAY["sock_depth"]
    open_r = (sock_r**2 - rim**2) ** 0.5
    half = TRAY["win"] / 2
    ball_r = p.ball_d / 2
    cut_r = (ball_r**2 - (ball_r - TRAY["cut_h"]) ** 2) ** 0.5
    for b in layout.balls:
        ox, oy = b.offset
        far = ((abs(ox) + half) ** 2 + (abs(oy) + half) ** 2) ** 0.5
        if far >= open_r:
            out.append(f"ball {b.index}: window cuts the socket rim")
        if p.socket == "C" and b.offset_len + 1.0 > cut_r:
            out.append(f"ball {b.index}: LED outside the cut opening of the ball")
        col = layout.columns[b.column]
        if abs(b.led_x - col.x) + half > TRAY["groove_w"] / 2:
            out.append(f"ball {b.index}: window outside its groove")
    if depth <= 0:
        out.append("socket depth <= 0")
    return out


def main(build: Path) -> int:
    failed = False
    params = build / "params.json"
    layout = Layout(Params(**json.loads(params.read_text())) if params.exists() else None)
    for msg in layout_problems(layout):
        print("layout:", msg)
        failed = True
    for stl in sorted(build.glob("*.stl")):
        closed, size = mesh_report(stl)
        ok = closed and size[0] <= BED and size[1] <= BED
        state = "ok" if ok else "FAIL"
        print(f"{stl.name:16} {state:4} closed={closed} size={size[0]:.1f} x {size[1]:.1f} x {size[2]:.1f}")
        failed |= not ok
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1] if len(sys.argv) > 1 else "build")))
