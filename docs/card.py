"""Recipient card, A6: how to start the clock and use it.

``python3 -m docs.card build/card.html`` writes the page; ``make card`` also
prints it to docs/card.pdf with headless Google Chrome.
"""

from __future__ import annotations

import sys
from pathlib import Path

from docs.qr import matrix, svg_path

AP_NAME = "BallClock-Setup"  # kApName in firmware/clock/src/main.cpp
SETTINGS_URL = "http://ballclock.local/"  # kHostname + .local
WIFI_QR = f"WIFI:T:nopass;S:{AP_NAME};;"  # the setup network is open


def qr_svg(data: str, label: str) -> str:
    n = len(matrix(data)) + 8
    return (f'<figure><svg viewBox="0 0 {n} {n}" width="27mm" height="27mm">'
            f'{svg_path(data, n)}</svg><figcaption>{label}</figcaption></figure>')


def page() -> str:
    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>BallClock</title>
<style>
@page {{ size: 105mm 148mm; margin: 0; }}
* {{ box-sizing: border-box; }}
html, body {{ margin: 0; }}
body {{ width: 105mm; height: 148mm; padding: 8mm 8mm 6mm; font: 8.6pt/1.35 Helvetica, Arial, sans-serif;
  color: #111; display: flex; flex-direction: column; }}
h1 {{ font-size: 17pt; margin: 0 0 0.5mm; letter-spacing: 0.5pt; }}
.sub {{ color: #666; margin: 0 0 3.5mm; }}
ol {{ margin: 0; padding-left: 4.5mm; }}
li {{ margin-bottom: 2mm; }}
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
<p class="sub">128 balls, one clock. It sets its time over Wi-Fi.</p>
<ol>
<li><b>Plug it in</b> with the 5 V adapter, into the socket on the bottom edge.
Blue dashes mean the clock is waiting for Wi-Fi.</li>
<li><b>Join the setup network</b> <code>{AP_NAME}</code> on your phone (left code,
no password). A page opens: pick your home Wi-Fi and enter its password.</li>
<li><b>Wait a minute.</b> White dashes: the clock is fetching the time. Then it shows it.</li>
<li><b>Settings</b>: on the same Wi-Fi open <code>{SETTINGS_URL}</code> (right code):
looks, scenes, night mode, weather, time zone.</li>
</ol>
<div class="qr">{qr_svg(WIFI_QR, "1. setup network")}{qr_svg(SETTINGS_URL, "2. settings page")}</div>
<h2>Button: the ring on the top edge</h2>
<table>
<tr><td>Tap</td><td>next saved scene</td></tr>
<tr><td>Double tap</td><td>next background</td></tr>
<tr><td>Hold 2 s</td><td>"IP" lights up; let go: the settings address scrolls</td></tr>
<tr><td>Hold twice</td><td>till the ring closes, then till all is red: forget Wi-Fi</td></tr>
</table>
<p class="foot">Use only the 5 V adapter that came with it. From 23:00 to 7:00 only dim
digits stay on (change it in the settings).</p>
</body></html>
"""


if __name__ == "__main__":
    out = Path(sys.argv[1])
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page())
