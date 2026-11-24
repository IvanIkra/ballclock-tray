"""WLED configuration for the mock-up (stage 1).

Only the keys we care about are written; WLED keeps its defaults for the
rest. Upload ``cfg.json`` and ``presets.json`` via http://<device>/edit or
Settings -> Security & Updates -> Restore.
"""

from __future__ import annotations

import json
from pathlib import Path

DATA_PIN = 3  # GPIO3 (RX): ESP8266 DMA output, not disturbed by Wi-Fi
TYPE_WS2812_RGB = 22
ORDER_GRB = 0
ABL_MA = 2500
LED_MA = 55
AP_SSID = "BallClock-Setup"


def cfg(total: int, name: str, mdns: str) -> dict:
    return {
        "id": {"mdns": mdns, "name": name},
        "ap": {"ssid": AP_SSID, "behav": 0},
        "hw": {
            "led": {
                "total": total,
                "maxpwr": ABL_MA,
                "ins": [
                    {
                        "start": 0,
                        "len": total,
                        "pin": [DATA_PIN],
                        "order": ORDER_GRB,
                        "rev": False,
                        "skip": 0,
                        "type": TYPE_WS2812_RGB,
                        "ledma": LED_MA,
                        "maxpwr": ABL_MA,
                    }
                ],
            }
        },
        "def": {"ps": 1, "on": True, "bri": 128},
    }


def _seg(i: int, start: int, stop: int, rgb) -> dict:
    return {"id": i, "start": start, "stop": stop, "fx": 0, "col": [list(rgb), [0, 0, 0], [0, 0, 0]]}


def _solid(name: str, ql: str, rgb, bri: int, start: int, stop: int, total: int) -> dict:
    """``rgb`` on LEDs start..stop-1, black elsewhere. Every LED belongs to a
    segment, so unlit LEDs are black whatever the WLED version does with
    LEDs outside segments."""
    black = (0, 0, 0)
    segs = []
    for a, b, c in ((0, start, black), (start, stop, rgb), (stop, total, black)):
        if b > a:
            segs.append(_seg(len(segs), a, b, c))
    segs += [{"id": i, "stop": 0} for i in range(len(segs), 3)]
    return {"n": name, "ql": ql, "on": True, "bri": bri, "transition": 0, "seg": segs}


def test_presets(total: int = 3) -> dict:
    white, red, green, blue = (255, 255, 255), (255, 0, 0), (0, 255, 0), (0, 0, 255)
    mid = total // 2
    p = {
        "1": _solid("White 50%", "W", white, 128, 0, total, total),
        "2": _solid("White 100%", "W+", white, 255, 0, total, total),
        "3": _solid("White min", "W-", white, 1, 0, total, total),
        "4": _solid("Red", "R", red, 128, 0, total, total),
        "5": _solid("Green", "G", green, 128, 0, total, total),
        "6": _solid("Blue", "B", blue, 128, 0, total, total),
        "7": _solid("Warm 2700K", "Wm", (255, 167, 87), 128, 0, total, total),
        "8": _solid("Only B, white", "1W", white, 255, mid, mid + 1, total),
        "9": _solid("Only B, red", "1R", red, 255, mid, mid + 1, total),
        "10": _solid("Only B, white min", "1-", white, 1, mid, mid + 1, total),
    }
    p["11"] = {
        "n": "Rainbow",
        "ql": "Rb",
        "on": True,
        "bri": 128,
        "seg": [{"id": 0, "start": 0, "stop": total, "fx": 9, "sx": 128, "ix": 128}, {"id": 1, "stop": 0}, {"id": 2, "stop": 0}],
    }
    return {"0": {}, **p}


def write_test(out: Path) -> None:
    out.mkdir(parents=True, exist_ok=True)
    (out / "cfg.json").write_text(json.dumps(cfg(3, "BallClock test", "ballclock-test"), indent=1) + "\n")
    (out / "presets.json").write_text(json.dumps(test_presets(3), indent=1) + "\n")
