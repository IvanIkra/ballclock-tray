import unittest
from pathlib import Path

from ballclock.export import firmware_header
from ballclock.geometry import Layout, Params

HEADER = Path(__file__).resolve().parent.parent / "firmware" / "clock" / "src" / "layout.h"


class FirmwareHeaderTest(unittest.TestCase):
    def test_header_is_up_to_date(self):
        # the Makefile builds with BALL_D=40.0; run `make firmware-data` after
        # changing the layout
        expected = firmware_header(Layout(Params(ball_d=40.0)))
        self.assertEqual(HEADER.read_text(), expected)


if __name__ == "__main__":
    unittest.main()
