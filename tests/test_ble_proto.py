"""The BLE contract is written twice, for the firmware (ble_proto.h) and for
the Android app (Proto.kt): the two must say the same. And the shared test
vectors must be what both sides expect."""

import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = (ROOT / "firmware/clock/src/ble_proto.h").read_text()
KOTLIN = (ROOT / "android/app/src/main/java/app/ballclock/ble/Proto.kt").read_text()
VECTORS = json.loads((ROOT / "tests/data/rpc_vectors.json").read_text())

# name in ble_proto.h -> name in Proto.kt
UUIDS = {"kBleService": "SERVICE", "kBleRpcReq": "RPC_REQ", "kBleRpcRsp": "RPC_RSP", "kBleEvent": "EVENT",
         "kBleOtaData": "OTA_DATA"}
NUMBERS = {
    "kProto": "PROTO", "kMaxValue": "MAX_VALUE", "kFrameFirst": "FRAME_FIRST", "kFrameLast": "FRAME_LAST", "kMaxRequest": "MAX_REQUEST",
    "kRequestTimeoutMs": "REQUEST_TIMEOUT_MS", "kCompanyId": "COMPANY_ID", "kAdvTimeValid": "ADV_TIME_VALID",
    "kAdvPaired": "ADV_PAIRED", "kAdvWifiOnline": "ADV_WIFI_ONLINE", "kOtaChunk": "OTA_CHUNK", "kOtaWindow": "OTA_WINDOW",
}
CHARS = {"kEventState": "EVENT_STATE", "kEventUpdate": "EVENT_UPDATE", "kEventOta": "EVENT_OTA"}


def c_value(name: str) -> str:
    return re.search(name + r"(?:\[\])? = ([^;]+);", HEADER).group(1).strip()


def kt_value(name: str) -> str:
    return re.search(r"val " + name + r"(?:: \w+)? = (.+)", KOTLIN).group(1).strip()


class BleProtoTest(unittest.TestCase):
    def test_uuids_match(self):
        for c, kt in UUIDS.items():
            with self.subTest(c):
                self.assertEqual(c_value(c), re.search(r'UUID\.fromString\(("[^"]+")\)', kt_value(kt)).group(1))
        self.assertEqual(c_value("kBleName"), kt_value("NAME"))

    def test_numbers_and_event_codes_match(self):
        for c, kt in NUMBERS.items():
            with self.subTest(c):
                self.assertEqual(int(c_value(c), 0), int(kt_value(kt).rstrip("L"), 0))
        for c, kt in CHARS.items():
            with self.subTest(c):
                self.assertEqual(c_value(c), kt_value(kt))

    def test_hello_has_the_keys_the_app_reads(self):
        app = (ROOT / "android/app/src/main/java/app/ballclock/Hello.kt").read_text()
        firmware = (ROOT / "firmware/clock/src/main.cpp").read_text()
        firmware = firmware[firmware.index("handleHello(const"):firmware.index("handlePair(const")]
        mock = (ROOT / "firmware/clock/mock/clock_mock.py").read_text()
        mock = mock[mock.index("def hello("):mock.index("def look(")]
        keys = re.findall(r'j\.get\w+\("(\w+)"\)', app)
        self.assertIn("proto", keys)
        for key in keys:
            with self.subTest(key):
                self.assertIn(f'\\"{key}\\":', firmware)
                self.assertIn(f'"{key}":', mock)

    def test_vectors_are_consistent(self):
        def payload(frames):
            raw = [bytes.fromhex(f) for f in frames]
            self.assertTrue(raw[0][1] & 1 and raw[-1][1] & 2)
            self.assertEqual(len({f[0] for f in raw}), 1)
            return b"".join(f[2:] for f in raw)

        for v in VECTORS["requests"]:
            with self.subTest(v["name"]):
                self.assertEqual(payload(v["frames"]), f"{v['method']} {v['path']}\n{v['body']}".encode())
                self.assertTrue(all(len(f) // 2 <= min(v["mtu"] - 3, 512) for f in v["frames"]))
        for v in VECTORS["replies"]:
            for mtu, frames in v["frames"].items():
                with self.subTest(v["name"], mtu=mtu):
                    self.assertEqual(payload(frames), f"{v['status']} {v['type'] or '-'}\n{v['body']}".encode())
                    self.assertTrue(all(len(f) // 2 <= min(int(mtu) - 3, 512) for f in frames))


if __name__ == "__main__":
    unittest.main()
