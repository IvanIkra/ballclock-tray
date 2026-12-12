"""Recipient card: how to start the clock and use it. One A4 sheet printed on
one side, folded in half and in half again into an A6 card: a cover, two pages
inside and a back. The code on it leads to the app in the latest release of
this repository (from `git remote`).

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


def qr_svg(data: str, label: str, size: int = 31) -> str:
    n = len(matrix(data)) + 8
    return (f'<figure><svg viewBox="0 0 {n} {n}" width="{size}mm" height="{size}mm">'
            f'{svg_path(data, n)}</svg><figcaption>{label}</figcaption></figure>')


def own_network(env: Path = Path(__file__).parent.parent / ".env") -> tuple[str, str]:
    """One clock's backup network and password, as kept in .env."""
    values = dict(line.split("=", 1) for line in env.read_text().splitlines()
                  if "=" in line and not line.startswith("#"))
    return values["BALLCLOCK_AP_NAME"].strip(), values["BALLCLOCK_AP_PASSWORD"].strip()


# the balls of the display, row by row from the top
ROWS = (17, 18, 19, 20, 19, 18, 17)
# the cover: the clock at 12:34 before a dusk sky, as the simulator draws it
COVER = (
    "282f4a282f4a282f4a2b34542b34542b3454282f4a282f4a2b34542b34542b34542b3454282f4a282f4a282f4a282f4a282f4a",
    "333043ffc587ffc58733304339354d333043333043ffc58733304339354d39354d333043333043ffc587333043ffc587ffc587ffc587",
    "3c30393c30393c3039ffc5873c30393c3039ffc587ffc5873c30394838454838453c3039ffc587ffc5873c3039ffc5873c30393c30393c3039",
    "34282affc587ffc587ffc58734282a563a3e34282affc58734282a563a3e563a3e563a3e34282affc58734282a34282affc58734282a563a3e563a3e",
    "ffc587372826372826372826653c37372826ffc587372826653c37653c37653c37372826ffc587372826372826372826ffc5873428257f5240",
    "ffc587ffc5873b2824743e303b2824ffc5873b2824743e30743e30743e303b2824ffc5873b2824ffc587ffc587ffc587372924805239",
    "3d28213d28218341298341293d28213d28218341298341298341298341293d28213d28213d28213d28213d28213d2821865132",
)
# what the clock shows at the steps: blue dashes, "BT" and the button hold "AP"
DASHES = (".................", "..................", "...................", ".###.###...###.###..",
          "...................", "..................", ".................")
BT = (".................", "......##..###.....", "......#.#..#.......", "......##...#........",
      ".....#.#..#........", "....##...#........", ".................")
AP = ("........#########", ".......#..###....#", "......#.#.#.#.....#", "......###.###......#",
      ".....#.#.#........#", "....#.#.#........#", "..........#######")


def clock_svg(rows: tuple, width: float, lit: str = "#4096ff") -> str:
    """The display `width` mm wide. `rows` holds either a hex colour per ball
    or a `#` for each ball lit in `lit` and a `.` for each dark one."""
    balls = []
    for r, (count, row) in enumerate(zip(ROWS, rows)):
        for k in range(count):
            shape = len(row) == count
            fill = (lit if row[k] == "#" else "#2b2622") if shape else "#" + row[6 * k:6 * k + 6]
            x = (20 - count) / 2 + k + 0.5
            balls.append(f'<circle cx="{x}" cy="{0.5 + 0.866 * r:.3f}" r="0.47" fill="{fill}"/>')
    height = 1 + 0.866 * 6
    return (f'<svg class="clock" viewBox="-0.9 -0.9 21.8 {height + 1.8:.3f}" width="{width}mm">'
            f'<rect x="-0.9" y="-0.9" width="21.8" height="{height + 1.8:.3f}" rx="2.4" fill="#17130f"/>'
            f'{"".join(balls)}</svg>')


def page(network: tuple[str, str] | None = None) -> str:
    wifi = ('<p>Its name is <b>BallClock-</b> and four characters; the password scrolls across the balls. '
            'Join it and open <b>192.168.4.1</b>.</p>')
    if network:
        name, password = network
        wifi = (f'<table class="wifi"><tr><td>network</td><td><code>{name}</code></td></tr>'
                f'<tr><td>password</td><td><code>{password}</code></td></tr>'
                '<tr><td>page</td><td><code>192.168.4.1</code></td></tr></table>')
    url = apk_url()
    project = url.split("/releases/")[0].removeprefix("https://")
    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>BallClock</title>
<style>
@page {{ size: A4; margin: 0; }}
* {{ box-sizing: border-box; }}
html, body {{ margin: 0; -webkit-print-color-adjust: exact; print-color-adjust: exact; }}
body {{ width: 210mm; height: 296.8mm; position: relative; overflow: hidden;
  font: 9pt/1.38 Helvetica, Arial, sans-serif; color: #17130f; }}
section {{ position: absolute; width: 105mm; height: 148.4mm; padding: 10mm 9mm 9mm;
  display: flex; flex-direction: column; }}
.front, .back {{ top: 0; transform: rotate(180deg); }}
.left, .right {{ top: 148.4mm; }}
.front, .left {{ left: 0; }}
.back, .right {{ left: 105mm; }}
.tick {{ position: absolute; background: #bbb; }}
.tick.h {{ top: 148.4mm; width: 4mm; height: 0.2mm; }}
.tick.v {{ left: 105mm; height: 4mm; width: 0.2mm; }}
h1 {{ font-size: 34pt; line-height: 1; margin: 0; letter-spacing: -0.5pt; }}
h2 {{ font-size: 15pt; line-height: 1.15; margin: 0 0 4mm; }}
h3 {{ font-size: 9pt; text-transform: uppercase; letter-spacing: 1.2pt; color: #b8701c; margin: 0 0 1.6mm; }}
p {{ margin: 0 0 2.2mm; }}
b {{ font-weight: 700; }}
code {{ font: 700 10.5pt Menlo, monospace; }}
.clock {{ display: block; }}
.dim {{ color: #6d645c; }}
.centre {{ text-align: center; align-items: center; }}
.front {{ justify-content: space-between; padding: 17mm 6mm 14mm; }}
.step {{ display: flex; gap: 3mm; margin-bottom: 4.2mm; }}
.step i {{ flex: none; width: 6.4mm; height: 6.4mm; border-radius: 50%; background: #f2a94a; font: 700 9.5pt/6.4mm
  Helvetica, sans-serif; text-align: center; }}
.step p {{ margin: 0 0 1.6mm; }}
figure {{ margin: 0; }}
figcaption {{ font-size: 7.6pt; color: #6d645c; margin-top: 1mm; }}
.qr {{ display: flex; align-items: center; gap: 4mm; margin-top: auto; }}
.qr figure {{ flex: none; }}
table {{ border-collapse: collapse; width: 100%; }}
td {{ padding: 1mm 0; vertical-align: top; border-bottom: 0.2mm solid #e6ddd3; }}
td:first-child {{ width: 25mm; font-weight: 700; }}
.box {{ margin-top: auto; border: 0.5mm solid #f2a94a; border-radius: 3mm; padding: 3.4mm 4mm; }}
.box p:last-child {{ margin: 0; }}
.wifi td {{ border: 0; padding: 0.4mm 0; }}
.wifi td:first-child {{ width: 20mm; font-weight: 400; color: #6d645c; }}
ul {{ margin: 0 0 4mm; padding-left: 4mm; }}
li {{ margin-bottom: 1.2mm; }}
.sign {{ margin-top: auto; }}
.sign p {{ border-bottom: 0.3mm solid #b9afa5; padding-bottom: 0.6mm; margin-bottom: 7mm; color: #6d645c; }}
.foot {{ font-size: 7pt; color: #8a8078; text-align: center; margin: 0; }}
</style></head><body>
<i class="tick h" style="left:4mm"></i><i class="tick h" style="right:4mm"></i>
<i class="tick v" style="top:4mm"></i><i class="tick v" style="bottom:4mm"></i>

<section class="front centre">
<div><h1>BallClock</h1><p class="dim" style="margin-top:3mm">time, told in light</p></div>
{clock_svg(COVER, 90)}
<p class="dim">128 glowing table tennis balls,<br>put together by hand</p>
</section>

<section class="back">
<h2>Good to know</h2>
<h3>Power</h3>
<p>Use only the 5&nbsp;V adapter that came with the clock.</p>
<h3>At night</h3>
<p>From 23:00 to 7:00 only dim digits stay on. Change the hours, or turn it off, in the app.</p>
<h3>After a power cut</h3>
<p>Blue dashes mean the clock does not know the time. Open the app near it, and the time is back.
With Wi-Fi it comes back by itself.</p>
<h3>A new phone</h3>
<p>Install the app on it, find the clock and touch the button. To start from nothing, hold the button twice.</p>
<div class="sign"><p>for</p><p>from</p></div>
<p class="foot">{project}</p>
</section>

<section class="left">
<h2>Wake it up</h2>
<div class="step"><i>1</i><div><p><b>Plug it in</b> with the adapter, into the socket on the bottom edge.
Blue dashes appear.</p>{clock_svg(DASHES, 42)}</div></div>
<div class="step"><i>2</i><div><p><b>Install the app</b> on an Android phone: scan the code below and open the
file. The phone asks to allow installing it.</p></div></div>
<div class="step"><i>3</i><div><p><b>Find the clock</b> in the app and, while it blinks <b>BT</b>,
<b>touch the button</b> on the top edge.</p>{clock_svg(BT, 42)}</div></div>
<div class="qr">{qr_svg(url, "Android 8 or newer")}
<p>That is all. The clock takes the time from the phone. Wi-Fi is optional.</p></div>
</section>

<section class="right">
<h2>Living with it</h2>
<h3>The button: the ring on top</h3>
<table>
<tr><td>Tap</td><td>next saved scene</td></tr>
<tr><td>Double tap</td><td>next background</td></tr>
<tr><td>Hold 2 s</td><td>let go on <b>AP</b>: the clock opens its own Wi-Fi</td></tr>
<tr><td>Hold twice</td><td>till the ring closes, then till all is red: forget Wi-Fi and phones</td></tr>
</table>
<h3 style="margin-top:5mm">In the app</h3>
<ul>
<li>backgrounds, colours and digit styles</li>
<li>your own scenes, night mode, an animation every hour</li>
<li>the weather outside, when the clock is on Wi-Fi</li>
</ul>
<div class="box">
<h3>Without the app</h3>
<div style="display:flex; justify-content:center; margin-bottom:2.4mm">{clock_svg(AP, 38)}</div>
{wifi}
</div>
</section>
</body></html>
"""


if __name__ == "__main__":
    out = Path(sys.argv[1])
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page(own_network() if "--mine" in sys.argv else None))
