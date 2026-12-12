"""Writes rpc_vectors.json, the BLE framing vectors shared by the firmware
test (make fwtest) and the Android app's tests:
python3 tests/data/make_rpc_vectors.py
"""

import json
from pathlib import Path


def frames(rid, payload, mtu):
    room = min(mtu - 3, 512) - 2
    parts = [payload[i:i+room] for i in range(0, len(payload), room)] or [b""]
    out = []
    for i, p in enumerate(parts):
        flags = (1 if i == 0 else 0) | (2 if i == len(parts) - 1 else 0)
        out.append((bytes([rid, flags]) + p).hex())
    return out
def req(name, rid, method, path, body, mtu, params):
    return {"name": name, "id": rid, "method": method, "path": path, "body": body, "mtu": mtu,
            "params": params, "frames": frames(rid, f"{method} {path}\n{body}".encode(), mtu)}
def rep(name, rid, status, type_, body):
    head = f"{status} {type_ or '-'}\n".encode()
    return {"name": name, "id": rid, "status": status, "type": type_, "body": body,
            "frames": {str(m): frames(rid, head + body.encode(), m) for m in (23, 185, 517)}}
name = "place=%D0%9A%D0%B0%D0%B7%D0%B0%D0%BD%D1%8C&tz=%3C%2B03%3E-3&name=two+words&bad=%zz&flag&empty="
long_body = "slot=1&data=" + "0123456789abcdef" * 80
v = {
  "requests": [
    req("get without a body", 1, "GET", "/api/state", "", 517, {}),
    req("form fields", 2, "POST", "/api/set", "bright=120&night=1", 185, {"bright": "120", "night": "1"}),
    req("escapes", 3, "POST", "/api/set", name, 23,
        {"place": "Казань", "tz": "<+03>-3", "name": "two words", "bad": "%zz", "empty": ""}),
    req("long, several frames", 200, "POST", "/api/paint", long_body, 185, {"slot": "1", "data": "0123456789abcdef" * 80}),
    req("largest MTU", 255, "POST", "/api/paint", long_body, 517, {"slot": "1", "data": "0123456789abcdef" * 80}),
  ],
  "rejected": [
    {"name": "no first frame", "frames": [bytes([5, 2]).hex() + b"GET /api/state\n".hex()]},
    {"name": "another id in the middle", "frames": [(bytes([5, 1]) + b"GET /api/").hex(), (bytes([6, 2]) + b"state\n").hex()]},
    {"name": "too short", "frames": ["05"]},
  ],
  "replies": [
    rep("no content", 1, 204, "", ""),
    rep("short json", 2, 200, "application/json", '{"ok":true}'),
    rep("text error", 3, 400, "text/plain", "bad slot"),
    rep("longer than one frame", 4, 200, "application/json", '{"names":["' + "Ночь " * 60 + '"]}'),
  ],
}
Path(__file__).with_name("rpc_vectors.json").write_text(json.dumps(v, ensure_ascii=False, indent=1) + "\n")
