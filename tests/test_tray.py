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

    def test_jack_nut_too_big_is_reported(self):
        from unittest import mock

        from ballclock import tray as tr
        with mock.patch.object(tr, "JACK_NUT_D", 17.0):
            problems = tray_problems(Layout(Params(ball_d=40.0)))
        self.assertIn("jack: nut does not fit between the plate and the wall", problems)

    def test_lid_notch_clears_the_jack_nut(self):
        from ballclock import tray as tr
        tray = Tray(Layout(Params(ball_d=40.0)))
        jx = tray.box_holes()["jack"][0]
        x0, y0, x1, y1 = tray.jack_notch()
        self.assertLessEqual(x0, jx - tr.JACK_NUT_D / 2)
        self.assertGreaterEqual(x1, jx + tr.JACK_NUT_D / 2)
        self.assertGreaterEqual(y1 - y0, tr.BOX_WALL + tr.JACK_BODY_L)

    def test_lid_name_too_long_is_reported(self):
        from unittest import mock

        from ballclock import tray as tr
        with mock.patch.object(tr, "LID_TEXT", "BALLCLOCKBALL"):
            problems = tray_problems(Layout(Params(ball_d=40.0)))
        self.assertTrue(any(p.startswith("lid name:") for p in problems), problems)

    def test_lid_badge_is_mirrored_for_the_back(self):
        from unittest import mock

        from ballclock import tray as tr
        with mock.patch.object(tr, "LID_BADGE", ("#....",)):
            tray = Tray(Layout(Params(ball_d=40.0)))
            (x, _), = tray.lid_badge_cells()
        # the first column, left as seen from the back, is the right one in
        # model coordinates
        self.assertGreater(x, (tray.box[0] + tray.box[2]) / 2)

    def test_lid_badge_too_big_is_reported(self):
        from unittest import mock

        from ballclock import tray as tr
        with mock.patch.object(tr, "LID_BADGE_CELL", 3.0):
            problems = tray_problems(Layout(Params(ball_d=40.0)))
        self.assertTrue(any(p.startswith("lid badge:") for p in problems), problems)


if __name__ == "__main__":
    unittest.main()
