"""Single source of truth for the BallClock layout.

Everything the CAD model and the firmware need comes from here: ball centres,
the hexagonal outline, LED positions, strip order, groove lines and the WLED
ledmap.

The strip layout is a port of ``N()`` from ``BallClockGen.html`` in
AlexGyver/BallClock (MIT). The generator draws the back of the clock with
the canvas y axis pointing to the clock's top, which means its x axis already
runs left-to-right as seen from the front. Here coordinates are front-view,
in millimetres, origin at the bottom-left corner of the generator canvas,
Y up.

Grid coordinates (gx, gy) follow the firmware: gx is the half-pitch column
(0 .. 2*balls_w-2), gy is the ball row (0 = bottom .. 2*balls_h).
"""

from __future__ import annotations

import math
from dataclasses import dataclass, field
from functools import cached_property

SQRT3 = math.sqrt(3.0)
MARGIN = 5.0  # the generator keeps a 5 mm margin around the outline


@dataclass(frozen=True)
class Params:
    ball_d: float = 39.9  # measured ball diameter, mm
    led_pitch: float = 33.15  # measured LED pitch (over 10 LEDs / 10), mm
    balls_w: int = 20  # balls in the middle row
    balls_h: int = 3  # rows above (and below) the middle row
    socket: str = "A"  # ball variant: A (whole), B (hole), C (cut)
    data_in: str = "left"  # strip input side, seen from the front

    def __post_init__(self) -> None:
        if self.socket not in ("A", "B", "C"):
            raise ValueError("socket must be A, B or C")
        if self.data_in not in ("left", "right"):
            raise ValueError("data_in must be 'left' or 'right'")


@dataclass(frozen=True)
class Ball:
    index: int  # position in the strip (0-based)
    gx: int
    gy: int
    x: float  # ball centre
    y: float
    led_x: float  # LED centre
    led_y: float
    column: int  # strip column (0 = first column of the strip)

    @property
    def offset(self) -> tuple[float, float]:
        return (self.led_x - self.x, self.led_y - self.y)

    @property
    def offset_len(self) -> float:
        return math.hypot(*self.offset)


@dataclass(frozen=True)
class Column:
    index: int  # order along the strip
    x: float
    leds: tuple[int, ...] = field(default=())  # ball indices, strip order
    upward: bool = True  # strip direction in this column (front view)


class Layout:
    def __init__(self, p: Params | None = None) -> None:
        self.p = p or Params()

    # --- basic dimensions -------------------------------------------------

    @property
    def row_pitch(self) -> float:
        return self.p.ball_d * SQRT3 / 2

    @property
    def edge_r(self) -> float:
        """Generator's ``a``: half-width of the hexagon end over a ball."""
        return self.p.ball_d / 2 / (SQRT3 / 2)

    @property
    def width(self) -> float:
        d = self.p.ball_d
        return d * self.p.balls_w + 2 * (self.edge_r - d / 2) + 2 * MARGIN

    @property
    def height(self) -> float:
        return self.p.ball_d * (2 * self.p.balls_h * SQRT3 / 2 + 1) + 2 * MARGIN

    @property
    def grid_w(self) -> int:
        return 2 * self.p.balls_w - 1

    @property
    def grid_h(self) -> int:
        return 2 * self.p.balls_h + 1

    def grid_to_xy(self, gx: int, gy: int) -> tuple[float, float]:
        d = self.p.ball_d
        return (MARGIN + self.edge_r + gx * d / 2, MARGIN + d / 2 + gy * self.row_pitch)

    def outline(self, inset: float = 0.0) -> list[tuple[float, float]]:
        """Hexagon around the balls (the generator's border), CCW.

        ``inset`` > 0 shrinks it, < 0 grows it, measured perpendicular to the
        edges.
        """
        d, h = self.p.ball_d, self.p.balls_h
        w, hh = self.width, self.height
        k = (d / 2 + d * h * SQRT3 / 2) * SQRT3 / 3
        pts = [
            (MARGIN, hh / 2),
            (MARGIN + k, MARGIN),
            (w - MARGIN - k, MARGIN),
            (w - MARGIN, hh / 2),
            (w - MARGIN - k, hh - MARGIN),
            (MARGIN + k, hh - MARGIN),
        ]
        return offset_convex(pts, -inset) if inset else pts

    # --- balls ------------------------------------------------------------

    @cached_property
    def ball_grid(self) -> list[tuple[int, int]]:
        """All (gx, gy) cells with a ball, bottom row first, left to right."""
        cells = []
        h, w = self.p.balls_h, self.p.balls_w
        for gy in range(self.grid_h):
            t = abs(gy - h)
            for s in range(w - t):
                cells.append((2 * s + t, gy))
        return cells

    @cached_property
    def balls(self) -> list[Ball]:
        """Balls in strip order (port of the generator's ``y()`` loop)."""
        p = self.p
        d, n_rows = p.ball_d, p.balls_h
        rp = self.row_pitch
        a = self.edge_r
        # Generator works with y measured from the canvas top, but the canvas
        # y axis points to the clock's top, so its value is our y.
        half = self.height / 2
        u = MARGIN + a - d / 4
        n = 0
        even_h = n_rows % 2 == 0
        sign = 1
        out: list[Ball] = []
        columns: list[Column] = []
        ceil_half = math.ceil((n_rows + 1) / 2)
        for t in range(p.balls_w):
            start = half - n * p.led_pitch * sign
            idx_col = []
            for o in range(2 * n + 1):
                ly = start + o * p.led_pitch * sign
                bx = (
                    MARGIN
                    + a
                    + math.floor((u - MARGIN) / d) * d
                    - abs((o - n) % 2) * d / 2
                )
                by = MARGIN + d / 2 + math.floor((ly - MARGIN) / rp) * rp
                gx = round((bx - MARGIN - a) / (d / 2))
                gy = round((by - MARGIN - d / 2) / (rp / 2))
                # generator stores gy in half-rows; rows are always even
                assert gy % 2 == 0, gy
                idx_col.append(len(out))
                out.append(Ball(len(out), gx, gy // 2, bx, by, u, ly, t))
            columns.append(Column(t, u, tuple(idx_col), upward=sign > 0))
            sign = -sign
            if t < ceil_half:
                n = min(n + 2, n_rows)
            if t >= p.balls_w - ceil_half:
                if even_h:
                    even_h = False
                    n -= 1
                else:
                    n -= 2
            u += d
        if p.data_in == "right":
            out, columns = self._mirror(out, columns)
        self._columns = columns
        return out

    def _mirror(self, balls: list[Ball], columns: list[Column]):
        w = self.width
        mb = [
            Ball(
                b.index,
                self.grid_w - 1 - b.gx,
                b.gy,
                w - b.x,
                b.y,
                w - b.led_x,
                b.led_y,
                b.column,
            )
            for b in balls
        ]
        mc = [Column(c.index, w - c.x, c.leds, c.upward) for c in columns]
        return mb, mc

    @property
    def columns(self) -> list[Column]:
        _ = self.balls
        return self._columns

    # --- firmware tables --------------------------------------------------

    def xy_table(self) -> list[list[int]]:
        """Firmware ``xyToLed``: rows top-down, 1-based LED number, 0 = none."""
        lookup = {(b.gx, b.gy): b.index + 1 for b in self.balls}
        return [
            [lookup.get((gx, gy), 0) for gx in range(self.grid_w)]
            for gy in reversed(range(self.grid_h))
        ]

    def diag_table(self) -> list[list[int]]:
        """Firmware ``diagToLed``: a grid_h x balls_w grid skewed along the
        hexagon's diagonal, rows top-down, 1-based LED number, 0 = none.
        The 3x5 diagonal font is drawn in this grid."""
        lookup = {(b.gx, b.gy): b.index + 1 for b in self.balls}
        h, s = self.p.balls_h, self.grid_h
        return [
            [lookup.get((2 * e + (s - 1 - y) - h, s - 1 - y), 0) for e in range(self.p.balls_w)]
            for y in range(s)
        ]

    def ledmap(self) -> dict:
        """WLED ledmap: virtual grid_w x grid_h, row-major from the top."""
        flat = [v - 1 for row in self.xy_table() for v in row]
        return {"n": "BallClock", "width": self.grid_w, "height": self.grid_h, "map": flat}


def offset_convex(pts: list[tuple[float, float]], dist: float) -> list[tuple[float, float]]:
    """Offset a CCW convex polygon outwards by ``dist`` (negative = inwards)."""
    lines = []
    n = len(pts)
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        ex, ey = x1 - x0, y1 - y0
        ln = math.hypot(ex, ey)
        nx, ny = ey / ln, -ex / ln  # outward normal for CCW
        lines.append(((x0 + nx * dist, y0 + ny * dist), (ex, ey)))
    out = []
    for i in range(n):
        (p, r), (q, s) = lines[i - 1], lines[i]
        cross = r[0] * s[1] - r[1] * s[0]
        t = ((q[0] - p[0]) * s[1] - (q[1] - p[1]) * s[0]) / cross
        out.append((p[0] + t * r[0], p[1] + t * r[1]))
    return out


def jumper_lengths(layout: Layout) -> list[float]:
    """Strip length between the last LED of a column and the first of the
    next one, along the groove path (vertical run + horizontal run)."""
    out = []
    balls = layout.balls
    cols = layout.columns
    for a, b in zip(cols, cols[1:]):
        la, lb = balls[a.leds[-1]], balls[b.leds[0]]
        out.append(abs(lb.led_x - la.led_x) + abs(lb.led_y - la.led_y))
    return out
