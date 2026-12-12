"""Stage 2 tray features: tiles, seams, channels, screws, box.

Model coordinates follow the mock-up: front-view X/Y (see geometry.py),
Z = 0 at the back face of the plate, sockets open towards +Z, the rim and
the box stand out to -Z (towards the wall). Tiles are printed face down,
so everything on the back grows upwards and needs no supports.
"""

from __future__ import annotations

import itertools
import math
from dataclasses import dataclass

from .geometry import SQRT3, Layout, offset_convex

# --- dimensions, mm ----------------------------------------------------------

T = 12.2  # plate thickness (back face z=0 .. front face z=T)
GROOVE_W = 10.6
GROOVE_D = 3.0  # groove z = 0 .. GROOVE_D
FLOOR = 1.2  # plastic between groove roof and socket floor
Z_FLOOR = GROOVE_D + FLOOR  # socket floor
SOCK_GAP = 0.3  # ball-to-socket clearance
WIN = 7.0  # LED window

BORDER = 5.0  # plate edge outside the ball-tangent hexagon
RIM_W = 2.4
RIM_H = 16.0  # rim stands out this far behind the back face

CHANNEL_W = 7.0  # jumper channel: three 20AWG wires side by side; groove depth
PAD_EXTRA = 1.0  # groove length beyond the strip cut pads
CHANNEL_OUT = 1.5  # channel centre beyond the outermost pad

LAP_H = 6.5  # front part of a seam overlap (owned by the right tile)
LAP_W = 2.1  # half width of the overlap strip (keeps 1.2 mm to sockets at the face)
LAP_ZGAP = 0.2  # A's ledge sits this far behind B's tongue
SEAM_GAP = 0.1  # per side, so neighbouring tiles are 0.2 apart

# heat-set inserts M3, 4 mm outside, 5 mm long (measure yours)
INSERT_D = 3.8  # hole
INSERT_OD = 4.2  # over the knurl
INSERT_L = 5.0
INSERT_HOLE = INSERT_L + 0.3
SCREW_D = 3.4
# M3 x 8 socket head (DIN 912: head 5.5 x 3). At the seams the head sticks
# out 1 mm behind the back face, hidden inside the rim.
HEAD_D = 6.4
HEAD_H = 2.0
SEAM_BOSS_R = 5.2  # overlap widened around seam screws
DOWEL_D = 4.0
DOWEL_L = 2.5
DOWEL_R = 4.0

POST_R = 9.0  # keyhole posts
KEY_HEAD_D = 9.0
KEY_SHANK_W = 4.6
KEY_SLOT = 10.0
KEY_LIP = 3.0
KEY_POCKET = 3.0

BOX_WALL = 2.0
LID_T = 4.0
LID_RECESS = 1.0  # lid face below the rim plane, so screw heads clear the wall
LID_HEAD_H = 2.5  # counterbore for the lid screws (head 3, sticks out 0.5)
LID_BOSS_R = 4.0
LID_INSERT_DEPTH = 7.0  # M3 x 8 from the counterbore reaches 6.5 into the boss
SENSOR_D = 5.0
# panel DC jack 5.5 x 2.5, M11 thread (10.74 measured); it sits in the middle
# of the bottom rim and its nut and body pass through a notch in the lid,
# since the box is only 11 mm deep under the lid
JACK_D = 11.2  # hole for the thread
JACK_FLANGE_D = 12.4  # knurled front flange, outside on the rim (12.41 measured)
JACK_NUT_D = 14.0  # hex nut and ground lug inside, across the corners
# 26.7 mm overall, minus 2.6 of flange and 4.4 of rim and box wall
JACK_BODY_L = 20.0  # nut, body and pin tab behind the wall
JACK_GAP = 1.0  # clearance around the nut and body in the lid notch
# name on the lid in the 3x5 style of the clock digits (firmware font.h),
# each pixel a round dot like the balls
LID_TEXT = "BALLCLOCK"
LID_DOT_PITCH = 1.4
LID_DOT_D = 1.1
LID_DOT_DEPTH = 0.6
# letters for the name, same format as font.h: one byte per column, bit 0 is
# the top row
LID_GLYPHS = {
    "A": (0x1F, 0x05, 0x1F),
    "B": (0x1F, 0x15, 0x0A),
    "C": (0x1F, 0x11, 0x11),
    "K": (0x1F, 0x04, 0x1B),
    "L": (0x1F, 0x10, 0x10),
    "O": (0x1F, 0x11, 0x1F),
}
# maker's mark in the top corner of the lid, read from the back: the GitHub
# identicon of the author, top row first. Put your own here, or () for none.
LID_BADGE = (
    "..#..",
    "..#..",
    ".#.#.",
    ".###.",
    "##.##",
)
LID_BADGE_CELL = 1.4  # square cells; neighbours merge as on GitHub
LID_BADGE_DEPTH = 0.6
# touch button (TTP223 module, about 15 x 11 mm) behind a thinned spot of
# the top rim; it senses a finger through the plastic
TOUCH_W = 17.0  # pocket along the rim
TOUCH_H = 13.0  # pocket across the rim depth
TOUCH_WALL = 1.2  # plastic left between the pad and the finger
TOUCH_MARK_D = 8.0  # ring on the outside that shows where to touch
NOTCH_W, NOTCH_H = 8.0, 5.0

ARROW_W = 6.0  # strip direction arrows engraved on the back
ARROW_L = 10.0
ARROW_DEPTH = 0.4  # into the groove roof, 0.8 mm left under the socket floor

FRAME_H = 12.0  # front frame around the balls, up to their equator
FRAME_GAP = 0.5  # from the balls
FRAME_CUT_GAP = 0.2
FRAME_C_LEN = 200.0  # corner pieces reach this far along the long edges
PIN_D = 1.9  # holes for 1.75 mm filament pins
PIN_DEPTH = 4.0
PIN_STEP = 60.0

MARK_SIDE = 2.4  # triangle pointing at each heat-set insert hole
MARK_DEPTH = 0.5

MIN_WALL = 1.2  # plastic left between features
MIN_INSERT_WALL = 1.6


def cone_r(z: float, r_face: float) -> float:
    """Socket radius at height z (45 deg cone, floor at Z_FLOOR)."""
    return r_face - (T - z)


@dataclass(frozen=True)
class Groove:
    column: int
    x: float
    y0: float
    y1: float


@dataclass(frozen=True)
class Channel:
    a: tuple[float, float]
    b: tuple[float, float]


@dataclass(frozen=True)
class Seam:
    index: int  # between tile index and index + 1
    line: list[tuple[float, float]]
    screws: list[tuple[float, float]]
    dowels: list[tuple[float, float]]


class Tray:
    def __init__(self, layout: Layout) -> None:
        self.layout = layout
        self.p = layout.p
        self.R = layout.p.ball_d / 2

    # --- sockets ------------------------------------------------------------

    @property
    def sock_r_face(self) -> float:
        """Socket radius at the front face.

        A 45 deg cone tangent to the ball (offset by SOCK_GAP) with the ball
        bottom SOCK_GAP above the floor. A cone prints face down without
        supports, unlike a sphere."""
        R = self.R
        zc = Z_FLOOR + SOCK_GAP + R  # ball centre
        # tangent circle at 45 deg: r = R/sqrt2, z = zc - R/sqrt2; the cone
        # widens towards +z: r = k + (z - Z_FLOOR)
        k = R / math.sqrt(2) - (zc - R / math.sqrt(2) - Z_FLOOR) + SOCK_GAP * math.sqrt(2)
        return k + (T - Z_FLOOR)

    @property
    def ball_z(self) -> float:
        return Z_FLOOR + SOCK_GAP + self.R

    # --- outline ------------------------------------------------------------

    def outline(self) -> list[tuple[float, float]]:
        return self.layout.outline(inset=-BORDER)

    def rim_inner(self) -> list[tuple[float, float]]:
        return self.layout.outline(inset=-BORDER + RIM_W)

    # --- strip --------------------------------------------------------------

    @property
    def half_seg(self) -> float:
        return self.p.led_pitch / 2

    def _pads(self):
        """(start_pad_y, end_pad_y, direction) per column."""
        out = []
        for c in self.layout.columns:
            ys = [self.layout.balls[i].led_y for i in c.leds]
            s = 1 if c.upward else -1
            out.append((ys[0] - s * self.half_seg, ys[-1] + s * self.half_seg, s))
        return out

    def channels(self) -> list[Channel]:
        cols = self.layout.columns
        pads = self._pads()
        out = []
        for i in range(len(cols) - 1):
            _, end, s = pads[i]
            start, _, _ = pads[i + 1]
            out.append(
                Channel((cols[i].x, end + s * CHANNEL_OUT), (cols[i + 1].x, start + s * CHANNEL_OUT))
            )
        return out

    def jumper_wires(self) -> list[float]:
        """Wire length of each jumper, pad to pad along its channel, mm."""
        pads = self._pads()
        return [
            abs(pads[i][1] - c.a[1]) + math.dist(c.a, c.b) + abs(c.b[1] - pads[i + 1][0])
            for i, c in enumerate(self.channels())
        ]

    def grooves(self) -> list[Groove]:
        cols = self.layout.columns
        pads = self._pads()
        chans = self.channels()
        out = []
        for i, c in enumerate(cols):
            ys = [pads[i][0], pads[i][1]]
            lo, hi = min(ys) - PAD_EXTRA, max(ys) + PAD_EXTRA
            for ch in chans[max(i - 1, 0) : i + 1]:
                for x, y in (ch.a, ch.b):
                    if abs(x - c.x) < 1e-6:  # the channel's round end covers the rest
                        lo, hi = min(lo, y), max(hi, y)
            out.append(Groove(i, c.x, lo, hi))
        return out

    # --- tiles and seams ----------------------------------------------------

    @property
    def tiles(self) -> int:
        return 4

    def _gx_x(self, gx: float) -> float:
        return self.layout.grid_to_xy(0, 0)[0] + gx * self.p.ball_d / 2

    def seams(self) -> list[Seam]:
        """Seams follow the hex cell edges between tiles of 5 strip columns,
        so they run along socket ribs and never cross a groove."""
        L = self.layout
        h = self.p.balls_h
        d = self.p.ball_d
        e = d / (2 * SQRT3)  # half length of a vertical cell edge
        cols_per_tile = self.p.balls_w // self.tiles
        out = []
        for s in range(self.tiles - 1):
            g = 2 * cols_per_tile * (s + 1)  # first gx of the next tile (even rows)
            pts = []
            for gy in range(L.grid_h):
                even = (abs(gy - h) % 2) == 0
                x = self._gx_x(g - 1 if even else g - 2)
                y = L.grid_to_xy(0, gy)[1]
                pts += [(x, y - e), (x, y + e)]
            line = [(pts[0][0], -50.0), *pts, (pts[-1][0], L.height + 50.0)]
            # Screws and dowels sit on cell corners: the point between three
            # sockets with the most plastic around it. Screws next to the
            # top and bottom rows, dowels at the middle row.
            screws = [pts[1], pts[-2]]
            dowels = [pts[2 * h], pts[2 * h + 1]]
            out.append(Seam(s, line, screws, dowels))
        return out

    # --- back features ------------------------------------------------------

    def posts(self) -> list[tuple[float, float]]:
        """Keyhole posts, between grooves, below the top jumper channels."""
        d = self.p.ball_d
        x0 = self.layout.columns[0].x
        top = self.layout.grid_to_xy(0, self.layout.grid_h - 1)[1]
        y = top - 15.0
        return [(x0 + 1.5 * d, y), (x0 + 17.5 * d, y)]

    @property
    def box(self) -> tuple[float, float, float, float]:
        """Electronics compartment (x0, y0, x1, y1), outer faces of its
        walls; the bottom wall leans on the rim."""
        ri = self.rim_inner()
        y0 = min(p[1] for p in ri)
        x0 = self.layout.columns[0].x + 1.65 * self.p.ball_d
        return (x0, y0, x0 + 82.0, 56.0)

    def lid_bosses(self) -> list[tuple[float, float]]:
        _, y0, x1, y1 = self.box
        g = self.grooves()
        # one boss in the gap between grooves 2 and 3, one between 3 and the
        # right wall
        a = ((g[2].x + g[3].x) / 2, y1 - BOX_WALL - LID_BOSS_R - 1.0)
        b = ((g[3].x + GROOVE_W / 2 + x1 - BOX_WALL) / 2, y0 + 20.0)
        return [a, b]

    def wire_notches(self) -> list[tuple[float, float, float, float]]:
        """Wire notches at the foot of the box walls: (x, y, angle, width).
        Each sits right above a groove or channel that already passes under
        the wall, so the wall gets one opening there instead of two; angle 0
        is a wall along x, 90 a wall along y."""
        x0, y0, x1, y1 = self.box
        out = []
        # side walls (along y): the jumper channels that cross them
        for xw in (x0 + BOX_WALL / 2, x1 - BOX_WALL / 2):
            for c in self.channels():
                (ax, ay), (bx, by) = c.a, c.b
                if min(ax, bx) < xw < max(ax, bx):
                    y = ay + (by - ay) * (xw - ax) / (bx - ax)
                    cos = abs(bx - ax) / math.dist(c.a, c.b)
                    if y0 < y < y1:
                        out.append((xw, y, 90.0, max(NOTCH_W, CHANNEL_W / cos)))
        # top wall (along x): the grooves that run under it
        yw = y1 - BOX_WALL / 2
        for g in self.grooves():
            if x0 < g.x < x1 and g.y0 < yw < g.y1:
                out.append((g.x, yw, 0.0, max(NOTCH_W, GROOVE_W)))
        return out

    def box_holes(self) -> dict[str, tuple[float, float]]:
        """Holes through the bottom rim: name -> (x, z centre). Only the
        power jack: firmware updates go over the air and the button is a touch
        pad in the top rim."""
        x0, _, _, _ = self.box
        return {
            "jack": (x0 + 16.0, -RIM_H / 2),
        }

    def jack_notch(self) -> tuple[float, float, float, float]:
        """Notch in the lid for the jack nut and body: (x0, y0, x1, y1)."""
        jx = self.box_holes()["jack"][0]
        y0 = self.box[1]
        r = JACK_NUT_D / 2 + JACK_GAP
        return (jx - r, y0, jx + r, y0 + BOX_WALL + JACK_BODY_L + JACK_GAP)

    def lid_text_dots(self) -> list[tuple[float, float]]:
        """Dots of the lid name (x, y), centred beside the jack notch and
        mirrored, since the lid is read from the back."""
        _, _, x1, y1 = self.box
        nx1, ny1 = self.jack_notch()[2], self.jack_notch()[3]
        cx, cy = (nx1 + x1) / 2, (ny1 + y1) / 2
        cols = 4 * len(LID_TEXT) - 1
        out = []
        for i, ch in enumerate(LID_TEXT):
            for j, bits in enumerate(LID_GLYPHS[ch]):
                col = 4 * i + j
                for row in range(5):
                    if bits >> row & 1:
                        u = (col - (cols - 1) / 2) * LID_DOT_PITCH
                        v = (2 - row) * LID_DOT_PITCH
                        out.append((cx - u, cy + v))
        return out

    def lid_badge_cells(self) -> list[tuple[float, float]]:
        """Centres of the filled badge cells (x, y) on the outer face of the
        lid. Seen from the back the badge sits in the top left corner, which
        is the top right one in model coordinates."""
        _, _, x1, y1 = self.box
        s = LID_BADGE_CELL
        right, top = x1 - 5.4, y1 - 3.0  # outer corner of the badge
        out = []
        for row, line in enumerate(LID_BADGE):
            for col, ch in enumerate(line):
                if ch == "#":
                    out.append((right - (col + 0.5) * s, top - (row + 0.5) * s))
        return out

    def arrows(self) -> list[tuple[float, float, int]]:
        """Strip direction marks on the groove roof, under the tape:
        (x, y, +1 up / -1 down). Two per column between the LED windows,
        one before the LED in a single-LED column."""
        out = []
        for g, col in zip(self.grooves(), self.layout.columns):
            ys = [self.layout.balls[i].led_y for i in col.leds]
            s = 1 if col.upward else -1
            mids = [(a + b) / 2 for a, b in itertools.pairwise(ys)]
            if not mids:
                mids = [ys[0] - s * (WIN / 2 + 1.5 + ARROW_L / 2)]
            picks = sorted({len(mids) // 3, (2 * len(mids)) // 3}) if len(mids) > 2 else [0]
            out += [(g.x, mids[i], s) for i in picks]
        return out

    def frame_rings(self):
        """Inner and outer outline of the front frame."""
        return self.layout.outline(inset=-FRAME_GAP), self.outline()

    def frame_cuts(self) -> tuple[float, float]:
        """x of the two cuts that split the frame into a left C, a top and a
        bottom straight piece and a right C, away from the tile seams."""
        top = sorted(p[0] for p in sorted(self.outline(), key=lambda p: -p[1])[:2])
        return top[0] + FRAME_C_LEN, top[1] - FRAME_C_LEN

    def frame_pins(self) -> list[tuple[float, float]]:
        """Pin holes along the middle of the frame, clear of corners, frame
        cuts and tile seams."""
        inner, outer = self.frame_rings()
        mid = [((a[0] + b[0]) / 2, (a[1] + b[1]) / 2) for a, b in zip(inner, outer)]
        cuts = self.frame_cuts()
        seam_xs = [[p[0] for p in s.line] for s in self.seams()]
        out = []
        for a, b in zip(mid, mid[1:] + mid[:1]):
            length = math.dist(a, b)
            n = max(1, round((length - 24) / PIN_STEP))
            for k in range(n + 1):
                t = (12 + (length - 24) * k / n) / length
                p = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
                if any(abs(p[0] - c) < 10 for c in cuts):
                    continue
                if any(min(xs) - 8 < p[0] < max(xs) + 8 for xs in seam_xs):
                    continue
                out.append(p)
        return out

    def insert_marks(self) -> list[tuple[float, float, float, float]]:
        """Triangles that point at the heat-set insert holes, engraved into
        the face the insert goes in from: (x, y, z of that face, angle in
        degrees from the triangle to the hole)."""
        out = []
        tri_r = MARK_SIDE / math.sqrt(3)  # centre to corner
        zf = T - LAP_H
        # seams: on the right tile's tongue, inside the boss circle (the only
        # part of the tongue face left open there)
        r = INSERT_D / 2 + 0.3 + tri_r
        for s in self.seams():
            for x, y in s.screws:
                out.append((x + r, y, zf, 180.0))
        # lid bosses: on the back face beside the boss, on a clear side
        r = LID_BOSS_R + 0.8 + tri_r
        rects = [(g.x - GROOVE_W / 2, g.y0, g.x + GROOVE_W / 2, g.y1) for g in self.grooves()]
        x0, y0, x1, y1 = self.box
        inner = (x0 + BOX_WALL, y0 + BOX_WALL, x1 - BOX_WALL, y1 - BOX_WALL)
        for bx, by in self.lid_bosses():
            for ang in (270.0, 90.0, 180.0, 0.0):
                mx = bx + r * math.cos(math.radians(ang))
                my = by + r * math.sin(math.radians(ang))
                clear = min(rect_point_dist(q, (mx, my)) for q in rects) - tri_r
                clear = min(clear, min(point_seg_dist((mx, my), c.a, c.b) for c in self.channels())
                            - CHANNEL_W / 2 - tri_r)
                inside = min(mx - inner[0], inner[2] - mx, my - inner[1], inner[3] - my) - tri_r
                if clear >= MIN_WALL and inside >= 0.5:
                    out.append((mx, my, 0.0, (ang + 180.0) % 360.0))
                    break
            else:
                raise ValueError(f"no room for an insert mark at lid boss {bx:.1f},{by:.1f}")
        return out

    def touch(self) -> tuple[float, float]:
        """Touch pad in the top rim: (x, z centre), next to the light sensor."""
        return (self.sensor()[0] + 30.0, -RIM_H / 2)

    def sensor(self) -> tuple[float, float]:
        """Light sensor hole in the top rim: (x, z centre), pointing up."""
        return (self.box[0] + 30.0, -RIM_H / 2)


# --- geometry helpers used by checks --------------------------------------------


def point_seg_dist(p, a, b) -> float:
    ax, ay = a
    bx, by = b
    px, py = p
    dx, dy = bx - ax, by - ay
    ll = dx * dx + dy * dy
    t = 0.0 if ll == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / ll))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def rect_point_dist(rect, p) -> float:
    x0, y0, x1, y1 = rect
    dx = max(x0 - p[0], 0.0, p[0] - x1)
    dy = max(y0 - p[1], 0.0, p[1] - y1)
    return math.hypot(dx, dy)


def inside_dist(poly, p) -> float:
    """Signed distance from p to the edges of a CCW convex polygon,
    positive inside."""
    best = float("inf")
    for (x0, y0), (x1, y1) in zip(poly, poly[1:] + poly[:1]):
        ex, ey = x1 - x0, y1 - y0
        best = min(best, (ex * (p[1] - y0) - ey * (p[0] - x0)) / math.hypot(ex, ey))
    return best


__all__ = ["Tray", "offset_convex"]
