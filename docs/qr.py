"""A small QR code encoder: byte mode, error correction level M, versions 1-5
(up to 84 bytes). Enough for the recipient card; stdlib only.

``matrix(data)`` returns rows of booleans (True = dark), without the quiet zone.
"""

from __future__ import annotations

# version: (blocks, data codewords and EC codewords of a block, alignment centre or None)
VERSIONS = {1: (1, 16, 10, None), 2: (1, 28, 16, 18), 3: (1, 44, 26, 22), 4: (2, 32, 18, 26), 5: (2, 43, 24, 30)}

# GF(256) with x^8 + x^4 + x^3 + x^2 + 1
EXP = [0] * 512
LOG = [0] * 256
_x = 1
for _i in range(255):
    EXP[_i] = _x
    LOG[_x] = _i
    _x <<= 1
    if _x & 0x100:
        _x ^= 0x11D
for _i in range(255, 512):
    EXP[_i] = EXP[_i - 255]


def gf_mul(a: int, b: int) -> int:
    return 0 if a == 0 or b == 0 else EXP[LOG[a] + LOG[b]]


def rs_generator(n: int) -> list[int]:
    g = [1]
    for i in range(n):
        g = [a ^ gf_mul(b, EXP[i]) for a, b in zip([*g, 0], [0, *g])]
    return g  # highest degree first


def rs_remainder(data: list[int], n: int) -> list[int]:
    g = rs_generator(n)
    rem = [*data, *([0] * n)]
    for i in range(len(data)):
        c = rem[i]
        if c:
            for j in range(1, len(g)):
                rem[i + j] ^= gf_mul(g[j], c)
    return rem[len(data):]


def _codewords(data: bytes) -> tuple[int, list[int]]:
    fits = [v for v, (blocks, n, _, _) in VERSIONS.items() if 4 + 8 + 8 * len(data) <= 8 * blocks * n]
    if not fits:
        raise ValueError("too long for versions 1-5")
    version = fits[0]
    blocks, per_block, n_ec, _ = VERSIONS[version]
    n_data = blocks * per_block
    bits = [0, 1, 0, 0]  # byte mode
    bits += [(len(data) >> i) & 1 for i in range(7, -1, -1)]
    for b in data:
        bits += [(b >> i) & 1 for i in range(7, -1, -1)]
    bits += [0] * min(4, 8 * n_data - len(bits))
    bits += [0] * (-len(bits) % 8)
    words = [int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8)]
    pad = 0
    while len(words) < n_data:
        words.append((0xEC, 0x11)[pad % 2])
        pad += 1
    # the blocks go into the code interleaved: all data, then all corrections
    data_blocks = [words[i * per_block:(i + 1) * per_block] for i in range(blocks)]
    ec_blocks = [rs_remainder(b, n_ec) for b in data_blocks]
    return version, [w for group in (data_blocks, ec_blocks) for column in zip(*group) for w in column]


def _format_bits(mask: int) -> list[int]:
    v = (0b00 << 3) | mask  # level M = 00
    r = v << 10
    for i in range(14, 9, -1):
        if r & (1 << i):
            r ^= 0x537 << (i - 10)
    f = ((v << 10) | r) ^ 0x5412
    return [(f >> i) & 1 for i in range(14, -1, -1)]  # bit 14 first


MASKS = [
    lambda r, c: (r + c) % 2 == 0,
    lambda r, c: r % 2 == 0,
    lambda r, c: c % 3 == 0,
    lambda r, c: (r + c) % 3 == 0,
    lambda r, c: (r // 2 + c // 3) % 2 == 0,
    lambda r, c: (r * c) % 2 + (r * c) % 3 == 0,
    lambda r, c: ((r * c) % 2 + (r * c) % 3) % 2 == 0,
    lambda r, c: ((r + c) % 2 + (r * c) % 3) % 2 == 0,
]


def _base(version: int):
    n = 17 + 4 * version
    m = [[False] * n for _ in range(n)]
    fixed = [[False] * n for _ in range(n)]

    def put(r, c, v):
        m[r][c] = v
        fixed[r][c] = True

    for r0, c0 in ((0, 0), (0, n - 7), (n - 7, 0)):
        for r in range(-1, 8):
            for c in range(-1, 8):
                rr, cc = r0 + r, c0 + c
                if 0 <= rr < n and 0 <= cc < n:
                    ring = max(abs(r - 3), abs(c - 3))
                    put(rr, cc, ring in (0, 1, 3))
    for i in range(8, n - 8):
        put(6, i, i % 2 == 0)
        put(i, 6, i % 2 == 0)
    a = VERSIONS[version][3]
    if a:
        for r in range(-2, 3):
            for c in range(-2, 3):
                put(a + r, a + c, max(abs(r), abs(c)) != 1)
    put(n - 8, 8, True)  # dark module
    for i in range(9):  # reserve the format areas
        for r, c in ((8, i), (i, 8)):
            if not fixed[r][c]:
                put(r, c, False)
    for i in range(8):
        put(8, n - 1 - i, False)
    for i in range(7):  # row n - 8 holds the dark module
        put(n - 1 - i, 8, False)
    return m, fixed


def _place_format(m, mask):
    n = len(m)
    f = _format_bits(mask)
    first = [(8, 0), (8, 1), (8, 2), (8, 3), (8, 4), (8, 5), (8, 7), (8, 8),
             (7, 8), (5, 8), (4, 8), (3, 8), (2, 8), (1, 8), (0, 8)]
    second = [(n - 1 - i, 8) for i in range(7)] + [(8, n - 8 + i) for i in range(8)]
    for bits_at in (first, second):
        for bit, (r, c) in zip(f, bits_at):
            m[r][c] = bool(bit)


def _penalty(m) -> int:
    n = len(m)
    score = 0
    for line in [*m, *zip(*m)]:
        run = 1
        for i in range(1, n + 1):
            if i < n and line[i] == line[i - 1]:
                run += 1
            else:
                if run >= 5:
                    score += run - 2
                run = 1
        s = "".join("1" if v else "0" for v in line)
        score += 40 * (s.count("00001011101") + s.count("10111010000"))
    for r in range(n - 1):
        for c in range(n - 1):
            if m[r][c] == m[r + 1][c] == m[r][c + 1] == m[r + 1][c + 1]:
                score += 3
    dark = sum(map(sum, m)) * 100 / (n * n)
    return score + 10 * int(abs(dark - 50) // 5)


def matrix(data: str | bytes) -> list[list[bool]]:
    raw = data.encode() if isinstance(data, str) else data
    version, words = _codewords(raw)
    bits = [(w >> i) & 1 for w in words for i in range(7, -1, -1)]
    best = None
    for mask, fn in enumerate(MASKS):
        m, fixed = _base(version)
        n = len(m)
        k = 0
        col = n - 1
        upward = True
        while col > 0:
            if col == 6:
                col -= 1
            rows = range(n - 1, -1, -1) if upward else range(n)
            for r in rows:
                for c in (col, col - 1):
                    if not fixed[r][c]:
                        v = bool(bits[k]) if k < len(bits) else False
                        k += 1
                        m[r][c] = v ^ fn(r, c)
            upward = not upward
            col -= 2
        _place_format(m, mask)
        p = _penalty(m)
        if best is None or p < best[0]:
            best = (p, m)
    return best[1]


def svg_path(data: str | bytes, size: float, x: float = 0.0, y: float = 0.0) -> str:
    """An SVG <path> of the code, ``size`` wide including a 4-module quiet zone."""
    m = matrix(data)
    n = len(m)
    u = size / (n + 8)
    d = []
    for r, row in enumerate(m):
        for c, v in enumerate(row):
            if v:
                d.append(f"M{x + (c + 4) * u:.3f} {y + (r + 4) * u:.3f}h{u:.3f}v{u:.3f}h{-u:.3f}z")
    return f'<path d="{"".join(d)}" fill="#000"/>'
