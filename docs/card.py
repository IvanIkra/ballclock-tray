"""Recipient card, A6: how to start the clock and use it. The code on it leads
to the app in the latest release of this repository (from `git remote`).

``python3 -m docs.card build/card.html`` writes the page; ``make card`` also
prints it to docs/card.pdf with headless Google Chrome.

With ``--mine`` the card also names one clock's backup network and its
password, read from .env. Print that one elsewhere: it is not for the repository.
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

from docs.qr import matrix, svg_path


def apk_url(remote: str | None = None) -> str:
    """Where the latest release keeps the app, for the GitHub remote given or this repository's."""
    if remote is None:
        remote = subprocess.run(["git", "remote", "get-url", "origin"], cwd=Path(__file__).parent,
                                capture_output=True, text=True, check=True).stdout
    found = re.search(r"github\.com[:/]([\w.-]+)/([\w.-]+?)(?:\.git)?/?$", remote.strip())
    if not found:
        raise ValueError(f"not a GitHub remote: {remote.strip()}")
    return f"https://github.com/{found[1]}/{found[2]}/releases/latest/download/ballclock.apk"


def qr_svg(data: str, label: str) -> str:
    n = len(matrix(data)) + 8
    return (f'<figure><svg viewBox="0 0 {n} {n}" width="27mm" height="27mm">'
            f'{svg_path(data, n)}</svg><figcaption>{label}</figcaption></figure>')


def own_network(env: Path = Path(__file__).parent.parent / ".env") -> tuple[str, str]:
    """One clock's backup network and password, as kept in .env."""
    values = dict(line.split("=", 1) for line in env.read_text().splitlines()
                  if "=" in line and not line.startswith("#"))
    return values["BALLCLOCK_AP_NAME"].strip(), values["BALLCLOCK_AP_PASSWORD"].strip()


def page(network: tuple[str, str] | None = None) -> str:
    hold = 'let go on "AP": own network, open 192.168.4.1'
    if network:
        name, password = network
        hold = (f'let go on "AP": join <code>{name}</code>, password <code>{password}</code>, '
                'open 192.168.4.1')
    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>BallClock</title>
<style>
@page {{ size: 105mm 148mm; margin: 0; }}
* {{ box-sizing: border-box; }}
html, body {{ margin: 0; }}
body {{ width: 105mm; height: 148mm; padding: 8mm 8mm 6mm; font: 8.2pt/1.3 Helvetica, Arial, sans-serif;
  color: #111; display: flex; flex-direction: column; }}
h1 {{ font-size: 17pt; margin: 0 0 0.5mm; letter-spacing: 0.5pt; }}
.sub {{ color: #666; margin: 0 0 3.5mm; }}
ol {{ margin: 0; padding-left: 4.5mm; }}
li {{ margin-bottom: 1.4mm; }}
b {{ font-weight: 700; }}
code {{ font: 8.4pt Menlo, monospace; }}
.qr {{ display: flex; justify-content: space-around; margin: 0 0 1.5mm; }}
figure {{ margin: 0; text-align: center; }}
figcaption {{ font-size: 7.4pt; color: #444; margin-top: 0.5mm; }}
h2 {{ font-size: 9.5pt; margin: 0 0 1.2mm; border-top: 0.3mm solid #111; padding-top: 2mm; }}
table {{ border-collapse: collapse; width: 100%; }}
td {{ padding: 0.6mm 0; vertical-align: top; }}
td:first-child {{ width: 24mm; font-weight: 700; }}
.foot {{ margin-top: auto; color: #666; font-size: 7.2pt; }}
</style></head><body>
<h1>BallClock</h1>
<p class="sub">128 balls, one clock. An Android phone sets it up.</p>
<ol>
<li><b>Plug it in</b> with the 5 V adapter, into the socket on the bottom edge.
Blue dashes mean: open the app.</li>
<li><b>Install the app</b>: scan the code with the phone and open the file it downloads
(the phone asks to allow installing it).</li>
<li><b>Find the clock</b> in the app, then <b>touch the button</b> on the clock while it blinks BT.
It takes the time from the phone.</li>
<li><b>Settings</b> are in the app: looks, scenes, night mode, time zone. Wi-Fi is optional;
with it the clock keeps the time by itself and shows the weather.</li>
</ol>
<div class="qr">{qr_svg(apk_url(), "the app for Android 8 or newer")}</div>
<h2>Button: the ring on the top edge</h2>
<table>
<tr><td>Tap</td><td>next saved scene</td></tr>
<tr><td>Double tap</td><td>next background</td></tr>
<tr><td>Hold 2 s</td><td>{hold}</td></tr>
<tr><td>Hold twice</td><td>till the ring closes, then till all is red: forget Wi-Fi and phones</td></tr>
</table>
<p class="foot">Use only the 5 V adapter that came with it. From 23:00 to 7:00 only dim
digits stay on (change it in the settings).</p>
</body></html>
"""


if __name__ == "__main__":
    out = Path(sys.argv[1])
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page(own_network() if "--mine" in sys.argv else None))
