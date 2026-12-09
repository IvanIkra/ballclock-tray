"""Automatic checks for the layout and the exported meshes."""

from __future__ import annotations

import json
import math
import struct
import sys
from collections import Counter
from pathlib import Path

from .geometry import Layout, Params
from .tray import GROOVE_W, WIN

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
        if len(set(keys)) < 3:
            continue  # sliver collapsed by rounding, its edges cancel out
        for a, b in ((0, 1), (1, 2), (2, 0)):
            edges[(keys[a], keys[b])] += 1
        for v in t:
            for k in range(3):
                lo[k] = min(lo[k], v[k])
                hi[k] = max(hi[k], v[k])
    closed = all(c == 1 and edges.get((b, a)) == 1 for (a, b), c in edges.items())
    return closed, tuple(a - b for a, b in zip(hi, lo))


def layout_problems(layout: Layout) -> list[str]:
    out = []
    if len(layout.balls) != len(layout.ball_grid):
        out.append(f"{len(layout.balls)} LEDs for {len(layout.ball_grid)} balls")
    if sorted((b.gx, b.gy) for b in layout.balls) != sorted(layout.ball_grid):
        out.append("strip does not cover every ball exactly once")
    for b in layout.balls:
        col = layout.columns[b.column]
        if abs(b.led_x - col.x) + WIN / 2 > GROOVE_W / 2:
            out.append(f"ball {b.index}: window outside its groove")
    return out


def main(build: Path) -> int:
    failed = False
    params = build / "params.json"
    layout = Layout(Params(**json.loads(params.read_text())) if params.exists() else None)
    for msg in layout_problems(layout):
        print("layout:", msg)
        failed = True
    for msg in tray_problems(layout):
        print("tray:", msg)
        failed = True
    for stl in sorted(build.glob("*.stl")):
        closed, size = mesh_report(stl)
        ok = closed and size[0] <= BED and size[1] <= BED
        state = "ok" if ok else "FAIL"
        print(f"{stl.name:16} {state:4} closed={closed} size={size[0]:.1f} x {size[1]:.1f} x {size[2]:.1f}")
        failed |= not ok
    return 1 if failed else 0


def tray_problems(layout: Layout) -> list[str]:
    """Stage 2 checks on the tray features (see ballclock/tray.py)."""
    from . import tray as tr

    t = tr.Tray(layout)
    out = []
    plate = t.outline()
    rim_in = t.rim_inner()
    grooves = t.grooves()
    chans = t.channels()
    rects = [(g.x - tr.GROOVE_W / 2, g.y0, g.x + tr.GROOVE_W / 2, g.y1) for g in grooves]
    r_face = t.sock_r_face

    for g, r in zip(grooves, rects):
        for p in ((r[0], r[1]), (r[2], r[1]), (r[0], r[3]), (r[2], r[3])):
            if tr.inside_dist(plate, p) < tr.MIN_WALL:
                out.append(f"groove {g.column}: corner {p[0]:.1f},{p[1]:.1f} too close to the plate edge")
    for i, c in enumerate(chans):
        for p in (c.a, c.b):
            if tr.inside_dist(plate, p) < tr.CHANNEL_W / 2 + tr.MIN_WALL:
                out.append(f"jumper {i}: channel too close to the plate edge")

    # windows inside their socket at the front face
    half = tr.WIN / 2
    for b in layout.balls:
        ox, oy = b.offset
        if math.hypot(abs(ox) + half, abs(oy) + half) >= r_face:
            out.append(f"ball {b.index}: window cuts the socket rim")

    seams = t.seams()
    for s in seams:
        # the overlap strip must stay clear of every groove
        pts = []
        for a, b in zip(s.line, s.line[1:]):
            n = max(2, int(math.dist(a, b) / 0.5))
            pts += [(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n) for k in range(n + 1)]
        clear = min(tr.rect_point_dist(r, p) for r in rects for p in pts)
        need = tr.LAP_W + tr.SEAM_GAP + tr.MIN_WALL
        if clear < need:
            out.append(f"seam {s.index}: {clear:.2f} mm from a groove, need {need:.2f}")
        # at the front face the overlap belongs to the right tile: the left
        # tile's sockets need a wall to the strip and to the boss circles
        centres = [(b.x, b.y) for b in layout.balls]
        strip_wall = min(
            min(tr.point_seg_dist(c, a, b) for a, b in zip(s.line, s.line[1:])) for c in centres
        ) - r_face - tr.LAP_W - tr.SEAM_GAP
        if strip_wall < tr.MIN_WALL:
            out.append(f"seam {s.index}: {strip_wall:.2f} mm wall between a socket and the overlap")
        for p, rad in [(q, tr.SEAM_BOSS_R) for q in s.screws] + [(q, tr.DOWEL_R) for q in s.dowels]:
            wall = min(math.dist(p, c) for c in centres) - r_face - rad - tr.SEAM_GAP
            if wall < tr.MIN_WALL:
                out.append(f"seam {s.index}: {wall:.2f} mm wall between a socket and the boss at {p[0]:.1f},{p[1]:.1f}")
        # screw heads are counterbored into the back face, next to grooves
        for p in s.screws:
            if min(tr.rect_point_dist(r, p) for r in rects) < tr.HEAD_D / 2 + tr.MIN_WALL:
                out.append(f"seam {s.index}: screw head at {p[0]:.1f},{p[1]:.1f} too close to a groove")
        # heat-set inserts in the right tile's tongue, z = zf .. zf + INSERT_HOLE
        z_end = tr.T - tr.LAP_H + tr.INSERT_HOLE
        r_sock = tr.cone_r(z_end, r_face)
        for p in s.screws:
            wall = min(math.dist(p, (b.x, b.y)) for b in layout.balls) - r_sock - tr.INSERT_OD / 2
            if wall < tr.MIN_INSERT_WALL:
                out.append(f"seam {s.index}: insert wall to a socket {wall:.2f} mm")
            if tr.inside_dist(plate, p) < tr.INSERT_OD / 2 + tr.MIN_INSERT_WALL:
                out.append(f"seam {s.index}: insert too close to the plate edge")
        if tr.SEAM_BOSS_R - tr.INSERT_OD / 2 < tr.MIN_INSERT_WALL:
            out.append("seam inserts: overlap boss too small")
        if tr.T - z_end < 0.8:
            out.append("seam inserts: too close to the front face")

    def clear_of_strip(p, r):
        d_g = min(tr.rect_point_dist(q, p) for q in rects)
        d_c = min(tr.point_seg_dist(p, c.a, c.b) - tr.CHANNEL_W / 2 for c in chans)
        return min(d_g, d_c) - r

    # keyhole posts are stretched along the slot: check both ends, and the
    # plastic left around the head pocket and above the slot
    for x, y in t.posts():
        if tr.POST_R - tr.KEY_HEAD_D / 2 < 3.0:
            out.append("keyhole post: wall around the head pocket under 3 mm")
        if clear_of_strip((x, y + tr.KEY_SLOT), tr.POST_R) < 0.5:
            out.append(f"post at {x:.1f},{y:.1f}: its upper end covers the strip")
        if tr.inside_dist(rim_in, (x, y + tr.KEY_SLOT)) < tr.POST_R:
            out.append(f"post at {x:.1f},{y:.1f}: its upper end cuts the rim")
    for p in t.posts():
        if clear_of_strip(p, tr.POST_R) < 0.5:
            out.append(f"post at {p[0]:.1f},{p[1]:.1f} covers the strip")
        if tr.inside_dist(rim_in, p) < tr.POST_R:
            out.append(f"post at {p[0]:.1f},{p[1]:.1f} cuts the rim")
    # wire notches: every wall the wires leave through has one, each over an
    # existing tunnel, clear of the lid bosses and the box corners
    bx0, by0, bx1, by1 = t.box
    notches = t.wire_notches()
    for name, sel in (("left", lambda n: n[2] == 90.0 and n[0] < (bx0 + bx1) / 2),
                      ("right", lambda n: n[2] == 90.0 and n[0] > (bx0 + bx1) / 2),
                      ("top", lambda n: n[2] == 0.0)):
        if not any(sel(n) for n in notches):
            out.append(f"box: no groove or channel under the {name} wall for a wire notch")
    for x, y, ang, w in notches:
        if clear_of_strip((x, y), 0.0) > 1e-6:
            out.append(f"wire notch at {x:.1f},{y:.1f} is not over a groove or channel")
        along = (x, bx0, bx1) if ang == 0.0 else (y, by0, by1)
        if min(along[0] - along[1], along[2] - along[0]) - w / 2 < tr.BOX_WALL + 1.0:
            out.append(f"wire notch at {x:.1f},{y:.1f} runs into a box corner")
        for p in t.lid_bosses():
            if math.dist(p, (x, y)) < tr.LID_BOSS_R + w / 2:
                out.append(f"wire notch at {x:.1f},{y:.1f} cuts a lid boss")
    for p in t.lid_bosses():
        if clear_of_strip(p, tr.LID_BOSS_R) < 0.5:
            out.append(f"lid boss at {p[0]:.1f},{p[1]:.1f} covers the strip")
    # power jack: plastic around the hole in the rim, the nut between the
    # plate and the wall, the lid notch clear of the side wall and bosses
    if tr.RIM_H / 2 - tr.JACK_D / 2 < tr.MIN_WALL:
        out.append("jack: rim wall around the hole too thin")
    if tr.JACK_FLANGE_D / 2 > tr.RIM_H / 2 - 0.5:
        out.append("jack: flange sticks out past the rim")
    if tr.JACK_NUT_D / 2 > tr.RIM_H / 2 - 0.5:
        out.append("jack: nut does not fit between the plate and the wall")
    nx0, ny0, nx1, ny1 = t.jack_notch()
    if nx0 < bx0 + tr.BOX_WALL + 0.5 or nx1 > bx1 - tr.BOX_WALL - 0.5:
        out.append("jack: lid notch runs into a side wall")
    if ny1 > by1 - tr.BOX_WALL - 5.0:
        out.append("jack: lid notch cuts the lid in two")
    for p in t.lid_bosses():
        if tr.rect_point_dist((nx0, ny0, nx1, ny1), p) < tr.LID_BOSS_R + 1.0:
            out.append(f"jack: lid notch cuts the lid boss at {p[0]:.1f},{p[1]:.1f}")
    # lid name: every dot on the lid, clear of the notch and the screw heads
    r = tr.LID_DOT_D / 2
    for x, y in t.lid_text_dots():
        if not (bx0 + 1.0 + r < x < bx1 - 1.0 - r and by0 + 1.0 + r < y < by1 - 1.0 - r):
            out.append(f"lid name: dot at {x:.1f},{y:.1f} off the lid")
        if tr.rect_point_dist((nx0, ny0, nx1, ny1), (x, y)) < r + 1.0:
            out.append(f"lid name: dot at {x:.1f},{y:.1f} in the jack notch")
        for p in t.lid_bosses():
            if math.dist(p, (x, y)) < tr.HEAD_D / 2 + r + 1.0:
                out.append(f"lid name: dot at {x:.1f},{y:.1f} on a screw head")
    # lid badge: every cell on the lid, clear of the notch, the screw heads
    # and the name
    h = tr.LID_BADGE_CELL / 2
    for x, y in t.lid_badge_cells():
        if not (bx0 + 1.0 + h < x < bx1 - 1.0 - h and by0 + 1.0 + h < y < by1 - 1.0 - h):
            out.append(f"lid badge: cell at {x:.1f},{y:.1f} off the lid")
        if tr.rect_point_dist((nx0, ny0, nx1, ny1), (x, y)) < h * math.sqrt(2) + 1.0:
            out.append(f"lid badge: cell at {x:.1f},{y:.1f} in the jack notch")
        for p in t.lid_bosses():
            if math.dist(p, (x, y)) < tr.HEAD_D / 2 + h * math.sqrt(2) + 1.0:
                out.append(f"lid badge: cell at {x:.1f},{y:.1f} on a screw head")
        for p in t.lid_text_dots():
            if max(abs(p[0] - x), abs(p[1] - y)) < h + r + 0.8:
                out.append(f"lid badge: cell at {x:.1f},{y:.1f} runs into the name")
                break
    if tr.LID_BOSS_R - tr.INSERT_OD / 2 < tr.MIN_INSERT_WALL:
        out.append("lid bosses: insert wall too thin")
    tri_r = tr.MARK_SIDE / math.sqrt(3)
    for x, y, z, _ in t.insert_marks():
        if z > 0:  # seam marks must stay on the open tongue face
            for s in seams:
                for p in s.screws:
                    d = math.dist(p, (x, y))
                    if d < tr.SEAM_BOSS_R and d + tri_r > tr.SEAM_BOSS_R - tr.SEAM_GAP:
                        out.append(f"seam {s.index}: insert mark leaves the tongue face")
                    if d < tr.SEAM_BOSS_R and d - tri_r < tr.INSERT_D / 2 + 0.2:
                        out.append(f"seam {s.index}: insert mark touches the insert hole")
    # front frame: every piece needs pins, pins sit in the frame strip
    xl, xr = t.frame_cuts()
    ymid = layout.height / 2
    pieces = [0, 0, 0, 0]
    inner, outer = t.frame_rings()
    for x, y in t.frame_pins():
        i = 0 if x < xl else 3 if x > xr else 1 if y > ymid else 2
        pieces[i] += 1
        wall = min(-tr.inside_dist(inner, (x, y)), tr.inside_dist(outer, (x, y))) - tr.PIN_D / 2
        if wall < 1.0:
            out.append(f"frame pin at {x:.1f},{y:.1f}: {wall:.2f} mm wall")
    for i, n in enumerate(pieces):
        if n < 2:
            out.append(f"frame piece {i + 1}: {n} pins, need 2")
    arrows = t.arrows()
    per_col = [0] * len(grooves)
    for x, y, _ in arrows:
        per_col[min(range(len(grooves)), key=lambda i: abs(grooves[i].x - x))] += 1
        g = min(grooves, key=lambda q: abs(q.x - x))
        if not (g.y0 + 1 <= y - tr.ARROW_L / 2 and y + tr.ARROW_L / 2 <= g.y1 - 1):
            out.append(f"arrow at {x:.1f},{y:.1f}: outside its groove")
        for b in layout.balls:
            if abs(b.led_x - x) < 1 and abs(b.led_y - y) < tr.WIN / 2 + tr.ARROW_L / 2 + 0.5:
                out.append(f"arrow at {x:.1f},{y:.1f}: on an LED window")
    for i, n in enumerate(per_col):
        if not n:
            out.append(f"column {i}: no direction arrow")
    x0, y0, x1, y1 = t.box
    for p in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
        if tr.inside_dist(rim_in, p) < -1e-6:
            out.append("box outside the rim")
    return out
if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1] if len(sys.argv) > 1 else "build")))
