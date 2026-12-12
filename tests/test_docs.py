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


    def test_card_leads_to_the_latest_release(self):
        card = importlib.import_module("docs.card")
        want = "https://github.com/someone/some-repo/releases/latest/download/ballclock.apk"
        for remote in ("https://github.com/someone/some-repo.git\n", "git@github.com:someone/some-repo"):
            with self.subTest(remote):
                self.assertEqual(card.apk_url(remote), want)
        # version 5, two interleaved blocks: the size the app's address needs
        self.assertEqual(len(card.matrix(want)), 37)


if __name__ == "__main__":
    unittest.main()
