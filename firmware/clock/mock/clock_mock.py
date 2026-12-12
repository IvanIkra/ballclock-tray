"""A stand-in for the clock's web server, to work on the settings page without
the clock: `make mock`, then open http://localhost:8765/.

It serves the page straight from src/page.h and reads the field names,
limits and list names from the firmware headers, so it follows the firmware.
The handlers copy main.cpp: form-encoded POSTs, every change answered with the
full state, values clamped to the field limits.
"""

import contextlib
import json
import re
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

SRC = Path(__file__).resolve().parent.parent / "src"


def page_html() -> str:
    text = (SRC / "page.h").read_text()
    return text.split('R"HTML(', 1)[1].rsplit(')HTML"', 1)[0]


def _enum_counts(text: str) -> dict[str, int]:
    """Values of the k...Count enum members in settings.h."""
    counts = {}
    for body in re.findall(r"enum \w+ : uint8_t \{(.*?)\};", text, re.S):
        names = [re.sub(r"//.*", "", n).strip() for n in re.sub(r"//[^\n]*", "", body).split(",")]
        names = [n for n in names if n]
        for i, n in enumerate(names):
            counts[n] = i
    # and the plain constants, some made of others (kPalTotal = kPalBuiltIn + kUserPals)
    for name, expr in re.findall(r"static constexpr (?:int|uint8_t) (\w+) = ([\w +-]+);", text):
        terms = re.findall(r"[+-]?\s*\w+", expr)
        with contextlib.suppress(KeyError, ValueError):
            counts[name] = sum((-1 if t.strip().startswith("-") else 1) * (counts[w] if (w := t.strip(" +-")) in counts else int(w, 0)) for t in terms)
    return counts


def _value(expr: str, consts: dict[str, int]) -> int:
    expr = expr.strip()
    m = re.fullmatch(r"(\w+)\s*-\s*(\d+)", expr)
    if m:
        return consts[m.group(1)] - int(m.group(2))
    return consts[expr] if expr in consts else int(expr)


def fields() -> dict[str, tuple[int, int]]:
    """name -> (lo, hi) from kFields in settings.h."""
    text = (SRC / "settings.h").read_text()
    consts = _enum_counts(text)
    out = {}
    for name, lo, hi in re.findall(r'SF\("(\w+)",\s*[\w.]+,\s*([^,]+),\s*([^)]+)\)', text):
        out[name] = (_value(lo, consts), _value(hi, consts))
    return out


def name_list(header: str, array: str) -> list[str]:
    text = (SRC / header).read_text()
    body = re.search(array + r"\[[^\]]*\] = \{(.*?)\};", text, re.S).group(1)
    return re.findall(r'"([^"]*)"', body)


def palettes() -> list[str]:
    text = (SRC / "palettes.h").read_text()
    body = re.search(r"kPalettes\[PALETTE_COUNT\]\[16\] = \{(.*?)\n\};", text, re.S).group(1)
    rows = re.findall(r"\{([^}]*)\}", body)
    return ["".join(v[2:] for v in re.findall(r"0x[0-9a-fA-F]{6}", row)).lower() for row in rows]


def _table(header: str, name: str) -> list[list[int]]:
    text = (SRC / header).read_text()
    body = re.search(name + r"\[[^=]*= \{(.*?)\n\};", text, re.S).group(1)
    return [[int(v) for v in re.findall(r"\d+", row)] for row in re.findall(r"\{([^{}]*)\}", body)]


def layout() -> dict:
    """Ball places, the digit grid and the fonts, as main.cpp sends them."""
    xy = _table("layout.h", "kXY")
    balls = [0] * (2 * 128)
    for row, cells in enumerate(xy):
        for gx, led in enumerate(cells):
            if led:
                balls[2 * (led - 1)] = gx
                balls[2 * (led - 1) + 1] = row
    diag = [v for row in _table("layout.h", "kDiag") for v in row]
    text = (SRC / "font.h").read_text()
    body = re.search(r"kFonts\[kFontCount\] = \{(.*?)\n\};", text, re.S).group(1)
    fonts = []
    for w, colon, glyphs in re.findall(r"\{(\d+), (\d+), \{(.*?\})\}", body, re.S):
        g = []
        for cols in re.findall(r"\{([^{}]*)\}", glyphs):
            vals = [int(v, 16) for v in re.findall(r"0x[0-9a-f]+", cols)]
            g += vals + [0] * (4 - len(vals))
        fonts.append({"w": int(w), "colon": int(colon), "g": g})
    return {"balls": balls, "diag": diag, "glyphs": fonts}


def meta() -> dict:
    return {
        **layout(),
        "palettes": palettes(),
        "backs": name_list("settings.h", "kBackNames"),
        "pals": name_list("palettes.h", "kPaletteNames"),
        "fonts": name_list("font.h", "kFontNames"),
        "styles": name_list("settings.h", "kStyleNames"),
        "trans": name_list("settings.h", "kTransNames"),
        "chimes": name_list("settings.h", "kChimeNames"),
        "nights": name_list("settings.h", "kNightNames"),
        "mixKinds": name_list("settings.h", "kMixKindNames"),
        "blends": name_list("settings.h", "kBlendNames"),
    }


def _const(name: str) -> int:
    return int(re.search(name + r" = (\d+);", (SRC / "settings.h").read_text()).group(1))


PROTO = int(re.search(r"kProto = (\d+);", (SRC / "ble_proto.h").read_text()).group(1))
BACK_MIX, MIX_SLOTS, BACK_PAINT, PAINT_SLOTS = (_const(n) for n in ("kBackMix", "kMixSlots", "kBackPaint", "kPaintSlots"))
MIX_BYTES = 56  # sizeof(Mix)
PAINT_BYTES = 2132  # sizeof(Paint)
PAL_BUILT_IN, USER_PALS = _const("kPalBuiltIn"), _const("kUserPals")
PAL_BYTES = 84  # sizeof(UserPal)


def back_ok(b: int) -> bool:
    """sanitizeLook(): a built-in background or an own animation's slot."""
    builtin = len(name_list("settings.h", "kBackNames"))
    return b < builtin or BACK_MIX <= b < BACK_MIX + MIX_SLOTS or BACK_PAINT <= b < BACK_PAINT + PAINT_SLOTS


def scene_name(name: str) -> str:
    """setSceneName() in main.cpp: no quotes, backslashes or control
    characters, at most 23 bytes, cut at a whole character."""
    name = "".join(c for c in name if c >= " " and c not in '"\\')
    while len(name.encode()) > 23:
        name = name[:-1]
    return name


def factory_scenes() -> list[dict | None]:
    """The saved scenes after a reset: factoryScene() in settings.h, the
    rest of the slots empty."""
    text = (SRC / "settings.h").read_text()
    consts = _enum_counts(text)
    count = int(re.search(r"kFactoryScenes = (\d+);", text).group(1))
    looks = {}
    for i, args in re.findall(r"case (\d+): return makeLook\(([^)]*)\);", text):
        a = [x.strip() for x in args.split(",")]
        v = [_value(x, consts) for x in a[:8]]
        ink = int(a[8], 16)
        looks[int(i)] = dict(zip(LOOK, [*v[:5], 0, *v[5:8], ink >> 16, ink >> 8 & 255, ink & 255]))
    default = {k: DEFAULTS[k] for k in LOOK}
    slots = int(re.search(r"kSceneCount = (\d+);", text).group(1))
    return [looks.get(i, default) if i < count else None for i in range(slots)]


LOOK = ("back", "pal", "backBright", "speed", "scale", "angle", "font", "style", "trans", "r", "g", "b")

# defaultSettings() in settings.h
DEFAULTS = {
    "back": 0, "pal": 0, "backBright": 160, "speed": 50, "scale": 50, "angle": 0, "font": 1, "style": 0,
    "trans": 1, "r": 255, "g": 190, "b": 120, "playlist": 0, "ring": 0, "chime": 1, "tempEvery": 0,
    "weatherOn": 0, "bright": 120, "autoBright": 1, "brightMin": 8, "brightMax": 200, "nightSrc": 1,
    "nightFrom": 23, "nightTo": 7, "nightBright": 6, "nightLight": 12, "nr": 255, "ng": 20, "nb": 0,
    "contrast": 220, "leadZero": 0, "colonBlink": 1,
}


class Clock:
    def __init__(self):
        self.limits = fields()
        self.reset()
        self.started = time.time()

    def reset(self):
        self.cfg = dict(DEFAULTS)
        self.scenes = factory_scenes()
        self.names = [""] * len(self.scenes)
        self.lat, self.lon, self.tz, self.place = 55.75, 37.62, "MSK-3", "Moscow"
        self.weather = None
        self.mixes = [None] * MIX_SLOTS  # hex, as the clock sends them
        self.paints = [None] * PAINT_SLOTS
        self.pals = [None] * USER_PALS
        self.svc = {"mode": "off", "c": "ffffff", "i": 0, "level": 80, "step": 300}
        self.anim_rev = 1
        self.wifi = {"saved": False, "ssid": "", "status": "off", "reason": "", "since": 0.0}
        self.phones = [{"id": "0123456789ab", "name": "Example phone", "seen": int(time.time()), "current": True}]
        self.ap = False
        self.web_home = False
        self.time_source, self.time_set = "none", 0.0
        self.scan_started = 0.0

    def wifi_state(self) -> dict:
        w = self.wifi
        # a moment of "connecting", then in or a wrong password
        if w["status"] == "connecting" and time.time() - w["since"] > 2:
            w["status"] = "failed" if w["reason"] else "online"
        online = w["status"] == "online"
        return {"saved": w["saved"], "ssid": w["ssid"], "status": w["status"],
                "reason": w["reason"] if w["status"] == "failed" else "",
                "rssi": -61 if online else 0, "ip": "192.0.2.10" if online else ""}

    def join(self, args: dict[str, str]) -> bool:
        """handleWifi(): ssid and pass, or forget=1. The password "wrongpass"
        fails, to see how the page says so."""
        if args.get("forget") == "1":
            self.wifi.update(saved=False, ssid="", status="off", reason="")
            return True
        ssid, pw = args.get("ssid", ""), args.get("pass", "")
        if not ssid or len(ssid.encode()) > 32 or (pw and not 8 <= len(pw) <= 63):
            return False
        self.wifi.update(saved=True, ssid=ssid, status="connecting", since=time.time(),
                         reason="password" if pw == "wrongpass" else "")
        return True

    def scan(self):
        if time.time() - self.scan_started > 10:
            self.scan_started = time.time()
        if time.time() - self.scan_started < 1.5:
            return {"scanning": True}
        return [{"ssid": "Example home", "rssi": -52, "secure": True},
                {"ssid": "Example café", "rssi": -68, "secure": False},
                {"ssid": "Far away", "rssi": -81, "secure": True}]

    def set_time(self, args: dict[str, str]) -> dict | None:
        try:
            t = int(args.get("t", ""))
        except ValueError:
            return None
        if not 1700000000 <= t <= 4000000000:
            return None
        if "tz" in args:
            self.set({"tz": args["tz"]})
        ignored = self.time_source == "ntp"
        if not ignored:
            self.time_source, self.time_set = "phone", time.time()
        return {"ignored": ignored}

    def forget_phone(self, args: dict[str, str]) -> None:
        if args.get("op") == "forgetAll":
            self.phones = []
        elif args.get("op") == "forget":
            self.phones = [p for p in self.phones if p["id"] != args.get("id")]

    def hello(self) -> dict:
        return {"name": "BallClock", "version": "mock", "proto": PROTO, "paired": True,
                "timeValid": True, "timeSource": self.time_source}

    def look(self):
        return {k: self.cfg[k] for k in LOOK}

    def state(self) -> dict:
        s = dict(self.cfg)
        look = self.look()
        s["scenes"] = sum(1 << i for i, sc in enumerate(self.scenes) if sc)
        s["scene"] = next((i for i, sc in enumerate(self.scenes) if sc == look), -1)
        s["looks"] = [[sc[k] for k in LOOK] if sc else None for sc in self.scenes]
        s["names"] = list(self.names)
        s.update(rssi=-68, uptime=int(time.time() - self.started), wifiRetries=0, light=540)
        s.update(lat=round(self.lat, 3), lon=round(self.lon, 3), tz=self.tz, place=self.place, ip="192.0.2.10")
        s["animRev"] = self.anim_rev
        s["version"] = "mock"
        s["time"] = time.strftime("%H:%M")
        wifi = self.wifi_state()
        online = wifi["status"] == "online"
        if online and self.time_source == "none":
            self.time_source, self.time_set = "ntp", time.time()
        s["weather"] = self.weather if online else None
        s.update(wifi=wifi, weatherNeedsWifi=not online, timeSource=self.time_source,
                 timeSetAgo=int(time.time() - self.time_set) if self.time_set else 0)
        s["ap"] = {"on": self.ap, "ssid": "BallClock-0000", "password": "12345678" if self.ap else "",
                   "clients": 0}
        s["webHome"] = self.web_home
        s["ble"] = {"phones": len(self.phones)}
        return s

    def set(self, args: dict[str, str]):
        for name, (lo, hi) in self.limits.items():
            if name in args:
                try:
                    v = int(float(args[name]))
                except ValueError:
                    v = 0  # String.toInt() in the firmware
                self.cfg[name] = max(lo, min(hi, v))
        if not back_ok(self.cfg["back"]):
            self.cfg["back"] = 0
        if self.cfg["brightMin"] > self.cfg["brightMax"]:
            self.cfg["brightMin"], self.cfg["brightMax"] = self.cfg["brightMax"], self.cfg["brightMin"]
        if "lat" in args:
            self.lat = max(-90.0, min(90.0, float(args["lat"] or 0)))
        if "lon" in args:
            self.lon = max(-180.0, min(180.0, float(args["lon"] or 0)))
        if self.cfg["weatherOn"] and not self.weather:
            self.weather = {"temp": -3.5, "code": 71, "age": 2}
        if not self.cfg["weatherOn"]:
            self.weather = None
        if "tz" in args:
            tz = args["tz"].strip()
            if 0 < len(tz) < 40 and '"' not in tz and "\\" not in tz:
                self.tz = tz
        if "place" in args:
            p = args["place"].strip()
            if len(p.encode()) < 48 and not any(c in p for c in '"\\') and all(ord(c) >= 0x20 for c in p):
                self.place = p

    def scene(self, args: dict[str, str]) -> bool:
        try:
            slot = int(args.get("slot", ""))
        except ValueError:
            slot = 0
        if not 0 <= slot < len(self.scenes):
            return False
        op = args.get("op")
        if op == "save":
            if "name" in args:
                self.names[slot] = scene_name(args["name"])
            elif not self.scenes[slot]:
                self.names[slot] = ""  # a new scene starts unnamed
            self.scenes[slot] = self.look()
        elif op == "name":
            self.names[slot] = scene_name(args.get("name", ""))
        elif op == "load" and self.scenes[slot]:
            self.cfg.update(self.scenes[slot])
        elif op == "clear":
            self.scenes[slot] = None
            self.names[slot] = ""
        return True

    def anims(self) -> dict:
        return {"rev": self.anim_rev, "mix": self.mixes, "paint": self.paints, "pal": self.pals}

    def service(self, args: dict[str, str] | None = None) -> dict:
        """handleService(): the test the clock shows instead of the time, and
        what the service page shows about the clock."""
        for k, v in (args or {}).items():
            if k == "mode" and v in ("off", "fill", "ball", "chase", "cycle"):
                self.svc["mode"] = v
            elif k in ("i", "level", "step") and v.isdigit():
                lo, hi = {"i": (0, 127), "level": (1, 255), "step": (40, 2000)}[k]
                self.svc[k] = min(max(int(v), lo), hi)
            elif k == "c" and re.fullmatch(r"[0-9a-fA-F]{6}", v):
                self.svc["c"] = v
        chase = int(time.time() * 1000 / self.svc["step"]) % 128
        return {
            "mode": self.svc["mode"], "ball": chase if self.svc["mode"] == "chase" else self.svc["i"],
            "leds": 128, "ma": 900, "maxMa": 2500, "light": 540, "heap": 180000, "minHeap": 150000, "fps": 50, "cpu": 160,
            "reset": 1, "sketch": 1061189, "sketchFree": 1966080, "fsUsed": 16384, "fsTotal": 131072,
            "rssi": -68, "channel": 6, "uptime": int(time.time() - self.started), "version": "mock",
        }

    def pal(self, args: dict[str, str]) -> bool:
        """handlePal(): slot and data as hex, or op=clear; whatever used a
        deleted palette takes the first one."""
        try:
            slot = int(args.get("slot", ""))
        except ValueError:
            return False
        if not 0 <= slot < USER_PALS:
            return False
        if args.get("op") == "clear":
            self.pals[slot] = None
            pal = PAL_BUILT_IN + slot
            for look in [self.cfg, *[sc for sc in self.scenes if sc]]:
                if look["pal"] == pal:
                    look["pal"] = 0
            for k, m in enumerate(self.mixes):
                if m:
                    b = bytearray.fromhex(m)
                    for j in range(3):
                        if b[32 + j * 8 + 1] == pal:
                            b[32 + j * 8 + 1] = 0
                    self.mixes[k] = b.hex()
        else:
            data = args.get("data", "")
            if len(data) != 2 * PAL_BYTES or not re.fullmatch(r"[0-9a-fA-F]*", data):
                return False
            self.pals[slot] = data.lower()
        self.anim_rev += 1
        return True

    def own(self, args: dict[str, str], items: list, size: int, base: int) -> bool:
        """handleMix() and handlePaint(): slot and data as hex, or op=clear;
        a cleared one's looks fall back to the plain time."""
        try:
            slot = int(args.get("slot", ""))
        except ValueError:
            return False
        if not 0 <= slot < len(items):
            return False
        if args.get("op") == "clear":
            items[slot] = None
            for look in [self.cfg, *[sc for sc in self.scenes if sc]]:
                if look["back"] == base + slot:
                    look["back"] = 0
                    if look["style"] == 5:
                        look["style"] = 0
        else:
            data = args.get("data", "")
            if len(data) != 2 * size or not re.fullmatch(r"[0-9a-fA-F]*", data):
                return False
            items[slot] = data.lower()
        self.anim_rev += 1
        return True


CLOCK = Clock()
DELAY = 0.15  # seconds per request, a slow Wi-Fi link; the second argument


class Handler(BaseHTTPRequestHandler):
    def _send(self, code: int, body: bytes = b"", ctype: str = "application/json"):
        self.send_response(code)
        if body:
            self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _json(self, obj):
        self._send(200, json.dumps(obj).encode())

    def _args(self) -> dict[str, str]:
        n = int(self.headers.get("Content-Length") or 0)
        body = self.rfile.read(n).decode() if n else ""
        q = parse_qs(urlparse(self.path).query)
        q.update(parse_qs(body, keep_blank_values=True))
        return {k: v[-1] for k, v in q.items()}

    def do_GET(self):
        time.sleep(DELAY)
        path = urlparse(self.path).path
        if path == "/":
            self._send(200, page_html().encode(), "text/html; charset=utf-8")
        elif path == "/api/meta":
            self._json(meta())
        elif path == "/api/state":
            self._json(CLOCK.state())
        elif path == "/api/anims":
            self._json(CLOCK.anims())
        elif path == "/api/service":
            self._json(CLOCK.service())
        elif path == "/api/hello":
            self._json(CLOCK.hello())
        elif path == "/api/wifi/scan":
            self._json(CLOCK.scan())
        elif path == "/api/phones":
            self._json({"phones": CLOCK.phones})
        elif path == "/update":
            self.send_response(302)
            self.send_header("Location", "/#update")
            self.send_header("Content-Length", "0")
            self.end_headers()
        else:
            self._send(404, b"Not found", "text/plain")

    def do_POST(self):
        time.sleep(DELAY)
        path = urlparse(self.path).path
        if path == "/update":  # multipart upload; the clock checks the image's first byte, 0xE9
            body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
            start = body.find(b"\r\n\r\n") + 4
            if start >= 4 and body[start : start + 1] == b"\xe9":
                self._send(200, b"OK", "text/plain")
            else:
                self._send(500, b"Magic byte is wrong, not 0xE9", "text/plain")
            return
        args = self._args()
        if path == "/api/pair":
            self._send(200)
        elif path == "/api/phones":
            CLOCK.forget_phone(args)
            self._json({"phones": CLOCK.phones})
        elif path == "/api/time":
            done = CLOCK.set_time(args)
            self._json(done) if done else self._send(400, b"bad time", "text/plain")
        elif path == "/api/wifi":
            self._send(204) if CLOCK.join(args) else self._send(400, b"bad network", "text/plain")
        elif path == "/api/web":
            CLOCK.web_home = args.get("on") == "1"
            self._send(204)
        elif path == "/api/ap":
            CLOCK.ap = args.get("on") == "1"
            self._send(204)
        elif path == "/api/set":
            CLOCK.set(args)
            self._json(CLOCK.state())
        elif path == "/api/scene":
            if CLOCK.scene(args):
                self._json(CLOCK.state())
            else:
                self._send(400, b"bad slot", "text/plain")
        elif path in ("/api/mix", "/api/paint"):
            mix = path == "/api/mix"
            ok = CLOCK.own(args, *((CLOCK.mixes, MIX_BYTES, BACK_MIX) if mix else (CLOCK.paints, PAINT_BYTES, BACK_PAINT)))
            self._send(204) if ok else self._send(400, b"bad slot or data", "text/plain")
        elif path == "/api/service":
            self._json(CLOCK.service(args))
        elif path == "/api/pal":
            self._send(204) if CLOCK.pal(args) else self._send(400, b"bad slot or data", "text/plain")
        elif path in ("/api/chime", "/api/trans"):
            self._send(204)
        elif path == "/api/reset":
            wifi = args.get("wifi") == "1"
            CLOCK.reset()
            self._send(204)
            print("reset", "with Wi-Fi" if wifi else "settings only")
        else:
            self._send(404, b"Not found", "text/plain")

    def log_message(self, fmt, *args):
        if self.command == "POST":
            sys.stderr.write(f"{self.command} {self.path}\n")


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
    if len(sys.argv) > 2:
        DELAY = float(sys.argv[2])
    print(f"mock clock on http://localhost:{port}/")
    ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
