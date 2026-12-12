"""The settings page out of src/page.h as a file, for the Android app to carry:
python3 export_page.py <out/index.html>"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "mock"))

from clock_mock import page_html

out = Path(sys.argv[1])
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(page_html(), encoding="utf-8")
