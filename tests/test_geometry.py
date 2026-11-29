import unittest

from ballclock.checks import layout_problems
from ballclock.export import test_piece
from ballclock.geometry import Layout, Params

# xyToLed from AlexGyver/BallClock firmware/src/matrix.cpp (MIT), the
# reference output of BallClockGen.html for 20 x 3 balls.
REFERENCE = [
    [0, 0, 0, 13, 0, 14, 0, 27, 0, 28, 0, 41, 0, 42, 0, 55, 0, 56, 0, 69, 0, 70, 0, 83, 0, 84, 0, 97, 0, 98, 0, 111, 0, 112, 0, 125, 0, 0, 0],
    [0, 0, 2, 0, 12, 0, 15, 0, 26, 0, 29, 0, 40, 0, 43, 0, 54, 0, 57, 0, 68, 0, 71, 0, 82, 0, 85, 0, 96, 0, 99, 0, 110, 0, 113, 0, 124, 0, 0],
    [0, 3, 0, 11, 0, 16, 0, 25, 0, 30, 0, 39, 0, 44, 0, 53, 0, 58, 0, 67, 0, 72, 0, 81, 0, 86, 0, 95, 0, 100, 0, 109, 0, 114, 0, 123, 0, 126, 0],
    [1, 0, 4, 0, 10, 0, 17, 0, 24, 0, 31, 0, 38, 0, 45, 0, 52, 0, 59, 0, 66, 0, 73, 0, 80, 0, 87, 0, 94, 0, 101, 0, 108, 0, 115, 0, 122, 0, 127],
    [0, 5, 0, 9, 0, 18, 0, 23, 0, 32, 0, 37, 0, 46, 0, 51, 0, 60, 0, 65, 0, 74, 0, 79, 0, 88, 0, 93, 0, 102, 0, 107, 0, 116, 0, 121, 0, 128, 0],
    [0, 0, 6, 0, 8, 0, 19, 0, 22, 0, 33, 0, 36, 0, 47, 0, 50, 0, 61, 0, 64, 0, 75, 0, 78, 0, 89, 0, 92, 0, 103, 0, 106, 0, 117, 0, 120, 0, 0],
    [0, 0, 0, 7, 0, 20, 0, 21, 0, 34, 0, 35, 0, 48, 0, 49, 0, 62, 0, 63, 0, 76, 0, 77, 0, 90, 0, 91, 0, 104, 0, 105, 0, 118, 0, 119, 0, 0, 0],
]

# diagToLed from the same file: the grid the 3x5 diagonal font is drawn in.
REFERENCE_DIAG = [
    [13, 14, 27, 28, 41, 42, 55, 56, 69, 70, 83, 84, 97, 98, 111, 112, 125, 0, 0, 0],
    [2, 12, 15, 26, 29, 40, 43, 54, 57, 68, 71, 82, 85, 96, 99, 110, 113, 124, 0, 0],
    [3, 11, 16, 25, 30, 39, 44, 53, 58, 67, 72, 81, 86, 95, 100, 109, 114, 123, 126, 0],
    [1, 4, 10, 17, 24, 31, 38, 45, 52, 59, 66, 73, 80, 87, 94, 101, 108, 115, 122, 127],
    [0, 5, 9, 18, 23, 32, 37, 46, 51, 60, 65, 74, 79, 88, 93, 102, 107, 116, 121, 128],
    [0, 0, 6, 8, 19, 22, 33, 36, 47, 50, 61, 64, 75, 78, 89, 92, 103, 106, 117, 120],
    [0, 0, 0, 7, 20, 21, 34, 35, 48, 49, 62, 63, 76, 77, 90, 91, 104, 105, 118, 119],
]


class LayoutTest(unittest.TestCase):
    def test_matches_original_firmware(self):
        self.assertEqual(Layout().xy_table(), REFERENCE)

    def test_diag_matches_original_firmware(self):
        self.assertEqual(Layout().diag_table(), REFERENCE_DIAG)

    def test_column_counts(self):
        counts = [len(c.leds) for c in Layout().columns]
        self.assertEqual(counts, [1, 5] + [7] * 17 + [3])

    def test_offsets(self):
        balls = Layout().balls
        self.assertLessEqual(max(b.offset_len for b in balls), 11.0)
        self.assertLessEqual(max(abs(b.offset[1]) for b in balls), 4.5)

    def test_no_problems(self):
        for socket in "ABC":
            self.assertEqual(layout_problems(Layout(Params(socket=socket))), [])

    def test_measured_values_keep_counts(self):
        layout = Layout(Params(ball_d=40.2, led_pitch=33.3))
        self.assertEqual([len(c.leds) for c in layout.columns], [1, 5] + [7] * 17 + [3])

    def test_mirror(self):
        left, right = Layout(), Layout(Params(data_in="right"))
        self.assertEqual(left.xy_table(), [row[::-1] for row in right.xy_table()])

    def test_xy_table_covers_every_led(self):
        t = Layout().xy_table()
        self.assertEqual((len(t[0]), len(t)), (39, 7))
        self.assertEqual(sorted(v for row in t for v in row if v), list(range(1, 129)))

    def test_outline_contains_balls(self):
        layout = Layout()
        pts = layout.outline()
        r = layout.p.ball_d / 2
        for b in layout.balls:
            for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
                ex, ey = x1 - x0, y1 - y0
                # signed distance to the edge, positive inside (CCW polygon)
                dist = (ex * (b.y - y0) - ey * (b.x - x0)) / (ex * ex + ey * ey) ** 0.5
                self.assertGreaterEqual(dist, r - 1e-6)

    def test_piece_is_one_column(self):
        cells = test_piece(Layout())
        self.assertEqual([c["variant"] for c in cells], ["A", "B", "C"])
        self.assertEqual({round(c["led"][0], 6) for c in cells}, {0.0})


if __name__ == "__main__":
    unittest.main()
