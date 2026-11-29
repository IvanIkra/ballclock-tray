import importlib
import unittest
from pathlib import Path

from ballclock.geometry import Layout

DOCS = Path(__file__).resolve().parent.parent / "docs"


class DocsTest(unittest.TestCase):
    def test_drawings_are_up_to_date(self):
        # run `make docs` after changing the layout or a drawing script
        layout = Layout()
        for name in ("wiring", "strip", "box_layout"):
            with self.subTest(name):
                render = importlib.import_module(f"docs.{name}").render
                self.assertEqual((DOCS / f"{name}.svg").read_text(), render(layout))


if __name__ == "__main__":
    unittest.main()
