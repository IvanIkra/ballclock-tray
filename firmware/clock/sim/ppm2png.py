"""Converts the simulator's PPM images to PNG (stdlib only)."""
import struct
import sys
import zlib
from pathlib import Path


def ppm_to_png(src: Path) -> None:
    data = src.read_bytes()
    parts = data.split(maxsplit=4)
    assert parts[0] == b"P6", src
    w, h = int(parts[1]), int(parts[2])
    px = parts[4]
    raw = b"".join(b"\0" + px[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(kind: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    src.with_suffix(".png").write_bytes(png)
    src.unlink()


if __name__ == "__main__":
    for p in sorted(Path(sys.argv[1]).glob("*.ppm")):
        ppm_to_png(p)
