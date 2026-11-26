import unittest

from ballclock.checks import tray_problems
from ballclock.geometry import Layout, Params
from ballclock.tray import Tray


class TrayTest(unittest.TestCase):
    def test_no_problems_for_measured_sizes(self):
        for d in (39.6, 40.0, 40.4):
            self.assertEqual(tray_problems(Layout(Params(ball_d=d))), [], d)

    def test_three_seams_four_tiles(self):
        tray = Tray(Layout(Params(ball_d=40.0)))
        self.assertEqual(len(tray.seams()), 3)
        for s in tray.seams():
            self.assertEqual((len(s.screws), len(s.dowels)), (2, 2))

    def test_every_groove_covers_its_strip(self):
        tray = Tray(Layout(Params(ball_d=40.0)))
        half = tray.p.led_pitch / 2
        for g, col in zip(tray.grooves(), tray.layout.columns):
            ys = [tray.layout.balls[i].led_y for i in col.leds]
            self.assertLessEqual(g.y0, min(ys) - half)
            self.assertGreaterEqual(g.y1, max(ys) + half)

    def test_ball_rests_above_the_floor(self):
        tray = Tray(Layout(Params(ball_d=40.0)))
        self.assertAlmostEqual(tray.ball_z - tray.R, 4.5)


if __name__ == "__main__":
    unittest.main()
