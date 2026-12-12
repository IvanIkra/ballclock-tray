"""The settings page (firmware/clock/src/page.h) against the firmware: every
setting it sends must exist, and its label lists must match the firmware's
lists in length, since the page addresses them by index."""

import re
import sys
import unittest
from pathlib import Path

CLOCK = Path(__file__).resolve().parent.parent / "firmware" / "clock"
sys.path.insert(0, str(CLOCK / "mock"))

import clock_mock as mock  # noqa: E402

PAGE = mock.page_html()
FIRMWARE = (CLOCK / "src" / "main.cpp").read_text()
APP = CLOCK.parent.parent / "android" / "app" / "src" / "main" / "java" / "app" / "ballclock"
SCRIPT = PAGE.split("<script>", 1)[1]


def js_len(name: str) -> int:
    body = re.search(r"const " + name + r"=\[(.*?)\];", SCRIPT, re.S).group(1)
    if body.lstrip().startswith("["):  # a list of rows
        return len(re.findall(r"^\s*\[|\],\s*\[", body, re.M))
    return len(re.findall(r"'[^']*'", body))


class PageTest(unittest.TestCase):
    def test_sent_keys_are_firmware_fields(self):
        fields = set(mock.fields())
        sent = set(re.findall(r"set\(\{(\w+):", SCRIPT))
        sent |= set(re.findall(r"\bslider\(\w+,'(\w+)'", SCRIPT))
        sent |= {k for keys in re.findall(r"colors\([^)]*\[('[^)]*')\]\)", SCRIPT) for k in re.findall(r"'(\w+)'", keys)}
        sent |= set(re.findall(r"chips\(\$\('\w+'\),\w+,'(\w+)'", SCRIPT))
        extra = {"lat", "lon", "tz", "place"}  # handled by name in handleSet()
        self.assertGreater(len(sent), 20)
        self.assertEqual(sent - fields - extra, set())

    def test_requests_are_firmware_routes(self):
        routes = set(re.findall(r'\{"(/api/[\w/]+)", ', FIRMWARE))
        asked = set(re.findall(r"['`](/api/[\w/]+)", SCRIPT))
        self.assertIn("/api/wifi/scan", asked)
        self.assertEqual(asked - routes, set())

    def test_bluetooth_and_network_state_keys(self):
        # what the page's Wi-Fi, time and backup network sections read
        state = mock.Clock().state()
        for group in ("wifi", "ap", "ble"):
            read = set(re.findall(r"st\." + group + r"\.(\w+)", SCRIPT))
            with self.subTest(group):
                self.assertTrue(read)
                self.assertEqual(read - set(state[group]) - {"password"}, set())
        for key in ("wifi", "weatherNeedsWifi", "timeSource", "timeSetAgo", "ap", "ble", "ssid", "reason",
                    "password", "clients", "phones", "webHome"):
            with self.subTest(key):
                self.assertIn(f'\\"{key}\\":', FIRMWARE)

    def test_app_bridge_methods_exist(self):
        bridge = (APP / "bridge" / "PageBridge.kt").read_text()
        offered = set(re.findall(r"@JavascriptInterface\s+fun (\w+)", bridge))
        called = set(re.findall(r"BallClockApp\.(\w+)\(", SCRIPT))
        self.assertIn("request", called)
        self.assertEqual(called - offered, set())
        self.assertIn("window.__clockReply=", SCRIPT)
        self.assertIn("window.__clockReply(", bridge)
        self.assertIn("window.onClockEvent=", SCRIPT)

    def test_light_sensor_scale(self):
        bits = int(re.search(r"analogReadResolution\((\d+)\)", FIRMWARE).group(1))
        self.assertIn(f"info.light+' of {2 ** bits - 1}'", SCRIPT)

    def test_label_lists_match_firmware(self):
        m = mock.meta()
        for page, firmware in (
            ("BACKS", "backs"),
            ("BACK_HINT", "backs"),
            ("PALS", "pals"),
            ("STYLES", "styles"),
            ("FONTS", "fonts"),
            ("TRANS", "trans"),
            ("CHIMES", "chimes"),
            ("NIGHTS", "nights"),
            ("MIX_KINDS", "mixKinds"),
            ("BLENDS", "blends"),
            ("BLEND_HINT", "blends"),
        ):
            with self.subTest(page):
                self.assertEqual(js_len(page), len(m[firmware]))

    def test_every_background_has_a_preview(self):
        # the scene tiles draw each background in backAt(); a missing case is black
        body = re.search(r"function backAt\(L,i,T\)\{(.*?)\n\}", SCRIPT, re.S).group(1)
        cases = {int(n) for n in re.findall(r"case (\d+):", body)}
        self.assertEqual(cases, set(range(1, len(mock.meta()["backs"]))))

    def test_own_animations_match_the_firmware(self):
        text = (CLOCK / "src" / "settings.h").read_text()
        consts = re.search(r"const BACK_MIX=(\d+),MIX_SLOTS=(\d+);", SCRIPT).groups()
        self.assertEqual(tuple(map(int, consts)), (mock.BACK_MIX, mock.MIX_SLOTS))
        layer = re.search(r"struct MixLayer \{\s*uint8_t ([\w, ]+);", text).group(1)
        page = re.findall(r"'(\w+)'", re.search(r"const MIX_FIELDS=\[(.*?)\];", SCRIPT).group(1))
        self.assertEqual(page, [n.strip() for n in layer.split(",")])
        name = int(re.search(r"char name\[(\d+)\];  // UTF-8", text).group(1))
        self.assertIn(f"new Uint8Array({name}+8*3)", SCRIPT)
        self.assertEqual(name + 8 * int(re.search(r"kMixLayers = (\d+);", text).group(1)), mock.MIX_BYTES)
        # every layer kind has a preview and its sliders, as the clock draws it
        body = re.search(r"function layerColors\(l,ms\)\{(.*?)\n\}", SCRIPT, re.S).group(1)
        cases = {int(n) for n in re.findall(r"case (\d+):", body)}
        kinds = len(mock.meta()["mixKinds"])
        self.assertEqual(cases, set(range(1, kinds)))
        sliders = re.search(r"const MIX_SLIDERS=\[(.*?)\];", SCRIPT, re.S).group(1)
        self.assertEqual(len(re.findall(r"null|\{[^}]*\}", sliders)), kinds)
        for preset in re.findall(r"\[\[(\d+(?:,\d+){7})\]", SCRIPT):
            self.assertLess(int(preset.split(",")[0]), kinds)

    def test_look_groups_hold_every_background_once(self):
        groups = re.search(r"const GROUPS=\[(.*?)\];", SCRIPT).group(1)
        backs = [int(n) for lst in re.findall(r"\[((?:\d+,?)+)\]", groups) for n in lst.split(",")]
        self.assertEqual(sorted(backs), list(range(len(mock.meta()["backs"]))))
        for b in re.findall(r"(\d+):\d+", re.search(r"const BEST=\{(.*?)\}", SCRIPT).group(1)):
            self.assertIn(int(b), backs)

    def test_own_palettes_match_the_firmware(self):
        text = (CLOCK / "src" / "settings.h").read_text()
        consts = re.search(r"const PAL_USER=(\d+),USER_PALS=(\d+),PAL_STOPS=(\d+);", SCRIPT).groups()
        stops = int(re.search(r"kPalStops = (\d+);", text).group(1))
        self.assertEqual(tuple(map(int, consts)), (len(mock.meta()["pals"]), mock.USER_PALS, stops))
        self.assertEqual(mock.PAL_BUILT_IN, len(mock.meta()["pals"]))
        size = int(re.search(r"sizeof\(UserPal\) == (\d+)", text).group(1))
        self.assertEqual(size, mock.PAL_BYTES)
        self.assertEqual(16 + 2 + stops * 3 + 48, size)
        self.assertIn(f"new Uint8Array({size})", SCRIPT)
        self.assertEqual(mock.fields()["pal"], (0, mock.PAL_BUILT_IN + mock.USER_PALS - 1))

    def test_service_modes_match_the_firmware(self):
        text = (CLOCK / "src" / "main.cpp").read_text()
        names = re.findall(r'"(\w+)"', re.search(r"kSvcNames\[kSvcCount\] = \{(.*?)\};", text).group(1))
        page = re.findall(r"\['(\w+)','", re.search(r"const SVC_MODES=\[(.*?)\];", SCRIPT).group(1))
        self.assertEqual(page, names)
        self.assertEqual(mock.Clock().service({"mode": "chase"})["mode"], "chase")

    def test_scene_names_fit_the_firmware(self):
        text = (CLOCK / "src" / "main.cpp").read_text()
        size = int(re.search(r"kNameBytes = (\d+);", text).group(1))
        self.assertIn(f"fitBytes(n.replace(/[\"\\\\]/g,'').trim(),{size - 1})", SCRIPT)
        self.assertIn(f"maxlength:'{size - 1}'", SCRIPT)
        self.assertEqual(mock.scene_name('a"b\\c' + "я" * 20), "abc" + "я" * 10)

    def test_paintings_match_the_firmware(self):
        text = (CLOCK / "src" / "settings.h").read_text()
        page = re.search(r"const BACK_PAINT=(\d+),PAINT_SLOTS=(\d+),PAINT_FRAMES=(\d+);", SCRIPT).groups()
        frames = int(re.search(r"kPaintFrames = (\d+);", text).group(1))
        self.assertEqual(tuple(map(int, page)), (mock.BACK_PAINT, mock.PAINT_SLOTS, frames))
        size = int(re.search(r"sizeof\(Paint\) == (\d+)", text).group(1))
        self.assertEqual(size, mock.PAINT_BYTES)
        self.assertIn(f"new Uint8Array({size})", SCRIPT)
        # name, frames, fade, frame ms, 16 colours, then the frames at two balls a byte
        balls = len(mock.meta()["balls"]) // 2
        self.assertEqual(32 + 4 + 48 + frames * balls // 2, size)
        self.assertIn(f"84+f*{balls // 2}", SCRIPT)
        self.assertEqual(SCRIPT.count("PAINT_COLOURS=[") and len(re.findall(r"'#[0-9a-f]{6}'", re.search(r"PAINT_COLOURS=\[(.*?)\]", SCRIPT).group(1))), 16)

    def test_look_order_matches_struct(self):
        text = (CLOCK / "src" / "settings.h").read_text()
        struct = re.search(r"struct Look \{(.*?)\};", text, re.S).group(1)
        members = []
        for line in struct.splitlines():
            m = re.match(r"\s*uint8_t ([\w, ]+);", line)
            if m:
                members += [n.strip() for n in m.group(1).split(",")]
        page = re.findall(r"'(\w+)'", re.search(r"const LOOK=\[(.*?)\];", SCRIPT).group(1))
        self.assertEqual(page, members)
        self.assertEqual(list(mock.LOOK), members)

    def test_zones_are_posix_rules(self):
        body = re.search(r"const ZONES=\[(.*?)\n\];", SCRIPT, re.S).group(1)
        rules = re.findall(r"^\['[^']*','([^']*)','([^']*)'\]", body, re.M)
        self.assertGreater(len(rules), 15)
        rule = re.compile(r"^(<[+-]\d{2,4}>|[A-Z]{3,4})-?\d{1,2}(:\d\d)?([A-Z]{3,4}(,M\d{1,2}\.\d\.\d(/-?\d+)?){2})?$")
        iana = []
        for posix, names in rules:
            with self.subTest(posix):
                self.assertRegex(posix, rule)
                self.assertLess(len(posix), 40)  # Settings::tz
            iana += names.split()
        self.assertEqual(len(iana), len(set(iana)), "an IANA name in two rows")

    def test_factory_scenes_fit_the_fields(self):
        scenes = [sc for sc in mock.factory_scenes() if sc]
        self.assertGreaterEqual(len(scenes), 4)
        self.assertIsNone(mock.factory_scenes()[-1], "a free slot for the owner's own scene")
        limits = mock.fields()
        for i, sc in enumerate(scenes):
            for k, v in sc.items():
                with self.subTest(scene=i, field=k):
                    lo, hi = limits[k]
                    self.assertTrue(lo <= v <= hi)
        self.assertEqual(scenes[0], {k: mock.DEFAULTS[k] for k in mock.LOOK}, "scene 1 is the default look")
        self.assertEqual(len({tuple(sc.values()) for sc in scenes}), len(scenes))

    def test_meta_keys_are_unique_and_mocked(self):
        # a key sent twice is silently overwritten by JSON.parse
        text = (CLOCK / "src" / "main.cpp").read_text()
        body = re.search(r"static rpc::Reply handleMeta\(const rpc::Request&\) \{(.*?)\n\}", text, re.S).group(1)
        keys = re.findall(r'appendList\(j, "(\w+)"', body) + re.findall(r'\\"(\w+)\\":', body)
        glyph = set(mock.layout()["glyphs"][0])  # the keys of each font object
        top = [k for k in keys if k not in glyph]
        self.assertEqual(len(top), len(set(top)), top)
        self.assertEqual(set(top), set(mock.meta()))
        self.assertEqual(set(keys) - set(top), glyph)

    def test_layout_matches_the_firmware(self):
        lay = mock.layout()
        self.assertEqual(len(lay["balls"]), 2 * 128)
        self.assertEqual(len(lay["diag"]), 7 * 20)
        self.assertEqual(sorted(v for v in lay["diag"] if v), list(range(1, 129)))
        self.assertEqual([len(f["g"]) for f in lay["glyphs"]], [40] * len(mock.meta()["fonts"]))

    def test_mock_defaults_cover_every_field(self):
        self.assertEqual(set(mock.DEFAULTS), set(mock.fields()))

    def test_page_has_no_external_files(self):
        # the clock may sit on a network without internet; only the town
        # search, which says so when it fails, goes out
        urls = set(re.findall(r"https?://[\w.-]+", PAGE))
        self.assertEqual(urls, {"https://geocoding-api.open-meteo.com", "http://ballclock.local"})
        self.assertNotIn("<link", PAGE)
        self.assertNotIn("src=", PAGE)

    def test_raw_string_is_closed_once(self):
        text = (CLOCK / "src" / "page.h").read_text()
        self.assertEqual(text.count(')HTML"'), 1)


if __name__ == "__main__":
    unittest.main()
