"""Draw the BallClock wiring diagram (docs/wiring.svg).

Usage: python3 -m docs.wiring docs/wiring.svg
"""
W, H = 1340, 790
RED, BLK, ORG, GRN, BLU = "#d62828", "#222222", "#e67700", "#2b9348", "#1971c2"
TOP, BOT = 70, 720  # +5V rail, GND rail
out = []


def add(s):
    out.append(s)


def text(x, y, s, size=15, anchor="start", fill="#222", weight="normal"):
    add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
        f'fill="{fill}" font-weight="{weight}" dominant-baseline="central">{s}</text>')


def wire(points, color, width=3.5):
    d = "M" + " L".join(f"{x} {y}" for x, y in points)
    add(f'<path d="{d}" fill="none" stroke="#fff" stroke-width="{width + 6}" '
        f'stroke-linejoin="round"/>')
    add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" '
        f'stroke-linejoin="round" stroke-linecap="round"/>')


def dot(x, y, color):
    add(f'<circle cx="{x}" cy="{y}" r="6" fill="{color}"/>')


def pad(x, y):
    add(f'<circle cx="{x}" cy="{y}" r="7" fill="#e9c46a" stroke="#8a6d1d" stroke-width="1.5"/>')


def render(_layout=None) -> str:
    """The diagram does not depend on the layout; the argument keeps the
    same signature as the other drawings."""
    out.clear()
    add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" '
        f'viewBox="0 0 {W} {H}" font-family="Helvetica, Arial, sans-serif">')
    add(f'<rect width="{W}" height="{H}" fill="#fff"/>')

    # ---- rails ----
    add(f'<line x1="230" y1="{TOP}" x2="1290" y2="{TOP}" stroke="{RED}" stroke-width="7"/>')
    add(f'<line x1="60" y1="{BOT}" x2="1290" y2="{BOT}" stroke="{BLK}" stroke-width="7"/>')
    text(1300, TOP, "+5V", 16, fill=RED, weight="bold")
    text(1300, BOT, "GND", 16, fill=BLK, weight="bold")

    # ---- DC jack + fuse ----
    add('<rect x="30" y="110" width="120" height="70" rx="8" fill="#444"/>')
    text(90, 133, "DC jack", 15, "middle", "#fff", "bold")
    text(90, 157, "5 V 4 A", 14, "middle", "#fff")
    wire([(110, 110), (110, TOP), (150, TOP)], RED)
    text(122, 92, "+", 18, fill=RED, weight="bold")
    add(f'<rect x="150" y="{TOP-14}" width="80" height="28" rx="6" fill="#f4d35e" stroke="#9c7c00"/>')
    text(190, TOP, "MF-R300", 13, "middle", "#222", "bold")
    text(190, TOP - 30, "PTC fuse", 13, "middle", "#555")
    wire([(60, 180), (60, BOT)], BLK)
    text(72, 200, "\u2212", 20, fill=BLK, weight="bold")
    dot(60, BOT, BLK)

    # ---- Wemos D1 mini, top view, rotated: antenna left, USB right ----
    bx0, by0, bx1, by1 = 300, 290, 640, 430
    add(f'<rect x="{bx0}" y="{by0}" width="{bx1-bx0}" height="{by1-by0}" rx="10" fill="#1d4f7a"/>')
    add(f'<rect x="{bx1-6}" y="335" width="26" height="50" rx="4" fill="#aaa"/>')
    text(bx1 + 7, 322, "USB", 13, "middle", "#555")
    add(f'<rect x="{bx0+30}" y="330" width="120" height="60" rx="4" fill="#cfd8dc" stroke="#90a4ae"/>')
    text(bx0 + 90, 350, "ESP-12", 13, "middle", "#37474f")
    text(bx0 + 90, 370, "antenna", 12, "middle", "#37474f")
    text(530, 352, "Wemos D1 mini", 16, "middle", "#fff", "bold")
    text(530, 372, "top view", 12, "middle", "#cfe")
    top_pins = ["RST", "A0", "D0", "D5", "D6", "D7", "D8", "3V3"]
    bot_pins = ["TX", "RX", "D1", "D2", "D3", "D4", "G", "5V"]
    px = {}
    for i, (t, b) in enumerate(zip(top_pins, bot_pins)):
        x = 330 + 40 * i
        pad(x, by0 + 12)
        pad(x, by1 - 12)
        text(x, by0 + 30, t, 11, "middle", "#fff", "bold")
        text(x, by1 - 30, b, 11, "middle", "#fff", "bold")
        px["t" + t] = (x, by0 + 12)
        px["b" + b] = (x, by1 - 12)

    # ---- 74AHCT125, top view, notch left ----
    cx0, cy0, cx1, cy1 = 775, 350, 1065, 420
    add(f'<rect x="{cx0}" y="{cy0}" width="{cx1-cx0}" height="{cy1-cy0}" rx="4" fill="#2d2d2d"/>')
    add(f'<path d="M{cx0} 372 A13 13 0 0 1 {cx0} 398" fill="#fff"/>')
    add(f'<circle cx="{cx0+8}" cy="{cy1-8}" r="3" fill="#777"/>')
    text(920, 385, "74AHCT125", 15, "middle", "#fff", "bold")
    top_names = ["VCC", "4OE", "4A", "4Y", "3OE", "3A", "3Y"]
    bot_names = ["1OE", "1A", "1Y", "2OE", "2A", "2Y", "GND"]
    chip = {}
    for i in range(7):
        x = 800 + 40 * i
        add(f'<rect x="{x-5}" y="{cy0-16}" width="10" height="16" fill="#bbb"/>')
        add(f'<rect x="{x-5}" y="{cy1}" width="10" height="16" fill="#bbb"/>')
        text(x, cy0 + 10, top_names[i], 10, "middle", "#ddd")
        text(x, cy1 - 10, bot_names[i], 10, "middle", "#ddd")
        chip[14 - i] = (x, cy0 - 16)
        chip[1 + i] = (x, cy1 + 16)
        text(x + 9, cy0 - 26, str(14 - i), 11, "start", "#666")
        text(x + 9, cy1 + 26, str(1 + i), 11, "start", "#666")

    # ---- LED strip ----
    sx0, sy0, sx1, sy1 = 1150, 250, 1250, 430
    add(f'<rect x="{sx0}" y="{sy0}" width="{sx1-sx0}" height="{sy1-sy0}" rx="8" fill="#fff3e6" stroke="#e8590c" stroke-width="2"/>')
    for y in (300, 340):
        add(f'<rect x="1185" y="{y}" width="30" height="24" rx="3" fill="#fff" stroke="#999"/>')
    text(1200, 280, "LED strip", 15, "middle", "#c2410c", "bold")
    text(1200, 400, "WS2812", 12, "middle", "#c2410c")
    text(1140, 268, "+5 V and GND reach the strip", 12, "end", "#555")
    text(1140, 285, "through two buses on the back", 12, "end", "#555")
    text(1158, 380, "DIN", 12, "start", GRN, "bold")
    text(1206, 262, "+5V", 11, "start", RED)
    text(1206, 418, "GND", 11, "start", BLK)

    # ---- TTP223 ----
    tx0, ty0, tx1, ty1 = 420, 520, 540, 600
    add(f'<rect x="{tx0}" y="{ty0}" width="{tx1-tx0}" height="{ty1-ty0}" rx="8" fill="#c92a2a"/>')
    add('<circle cx="510" cy="548" r="14" fill="none" stroke="#fff" stroke-width="2"/>')
    text(452, 555, "TTP223", 13, "middle", "#fff", "bold")
    text(410, 612, "touch sensor:", 13, "end", "#555")
    text(410, 630, "bridge", 13, "end", "#555")
    text(410, 648, "pad A", 13, "end", "#555")
    text(450, 532, "OUT", 10, "middle", "#fff")
    text(428, 582, "VCC", 10, "start", "#fff")
    text(500, 590, "GND", 10, "middle", "#fff")

    # ---- wires ----
    # +5V; spare 74AHCT125 inputs and enables on the top row go to +5V
    x5, y5 = px["b5V"]
    wire([(x5, y5), (x5, 450), (670, 450), (670, TOP)], RED); dot(670, TOP, RED)
    wire([chip[14], (800, 300), (1000, 300)], RED)
    for n in (13, 12, 10, 9):
        x, y = chip[n]
        wire([(x, y), (x, 300)], RED); dot(x, 300, RED)
    wire([(800, 300), (800, TOP)], RED); dot(800, TOP, RED)
    wire([(1200, sy0), (1200, TOP)], RED); dot(1200, TOP, RED)

    # GND; 1OE, 2OE, 2A and GND on the bottom row go to GND
    xg, yg = px["bG"]
    wire([(xg, yg), (xg, BOT)], BLK); dot(xg, BOT, BLK)
    wire([chip[1], (800, BOT)], BLK); dot(800, BOT, BLK)
    wire([chip[4], (920, 470), (1040, 470)], BLK)
    x5_, y5_ = chip[5]
    wire([(x5_, y5_), (x5_, 470)], BLK); dot(960, 470, BLK)
    wire([chip[7], (1040, BOT)], BLK); dot(1040, BOT, BLK); dot(1040, 470, BLK)
    wire([(1200, sy1), (1200, BOT)], BLK); dot(1200, BOT, BLK)
    wire([(500, ty1), (500, BOT)], BLK); dot(500, BOT, BLK)

    # 3V3
    x3, y3 = px["t3V3"]
    wire([(x3, y3), (x3, 150), (260, 150), (260, 582), (tx0, 582)], ORG)

    # A0 + LDR + 10k
    xa, ya = px["tA0"]
    wire([(xa, ya), (xa, 220)], BLU)
    wire([(xa, 220), (xa, 150)], ORG); dot(xa, 150, ORG)
    wire([(xa, 220), (225, 220), (225, 560)], BLU)
    wire([(225, 616), (225, BOT)], BLK); dot(225, BOT, BLK)
    dot(xa, 220, BLU)
    add(f'<rect x="{xa-10}" y="160" width="20" height="44" rx="6" fill="#f8f0d8" stroke="#8a6d1d" stroke-width="1.5"/>')
    add(f'<path d="M{xa-6} 168 L{xa+6} 174 L{xa-6} 180 L{xa+6} 186 L{xa-6} 192 L{xa+6} 198" fill="none" stroke="#c0392b" stroke-width="1.5"/>')
    text(xa + 18, 182, "photoresistor", 13, fill="#555")
    add('<rect x="215" y="560" width="20" height="56" rx="4" fill="#f1e3c6" stroke="#8a6d1d" stroke-width="1.5"/>')
    for yy in (572, 584, 596):
        add(f'<line x1="215" y1="{yy}" x2="235" y2="{yy}" stroke="#8b4513" stroke-width="3"/>')
    text(207, 588, "10 kΩ", 13, "end", "#555")

    # D2 -> TTP OUT
    xd, yd = px["bD2"]
    wire([(xd, yd), (xd, ty0)], BLU)

    # RX -> 1A
    xr, yr = px["bRX"]
    wire([(xr, yr), (xr, 500), (840, 500), chip[2]], GRN)

    # 1Y -> 330R -> DIN
    wire([chip[3], (880, 540), (1120, 540), (1120, 380), (sx0, 380)], GRN)
    dot(1120, 380, GRN)
    add('<rect x="1108" y="430" width="24" height="60" rx="4" fill="#f1e3c6" stroke="#8a6d1d" stroke-width="1.5"/>')
    for yy in (444, 458, 472):
        add(f'<line x1="1108" y1="{yy}" x2="1132" y2="{yy}" stroke="#8b4513" stroke-width="3"/>')
    text(1100, 460, "330 Ω", 13, "end", "#555")

    # capacitor
    add(f'<line x1="1280" y1="{TOP}" x2="1280" y2="370" stroke="{RED}" stroke-width="3.5"/>')
    add('<rect x="1262" y="370" width="36" height="70" rx="8" fill="#264653"/>')
    add('<rect x="1288" y="370" width="10" height="70" fill="#8ab"/>')
    text(1270, 360, "+", 16, "middle", RED, "bold")
    add(f'<line x1="1280" y1="440" x2="1280" y2="{BOT}" stroke="{BLK}" stroke-width="3.5"/>')
    dot(1280, TOP, RED); dot(1280, BOT, BLK)
    text(1212, 470, "1000 µF", 13, "start", "#555")
    text(1212, 488, "10 V", 13, "start", "#555")

    # ---- legend ----
    ly = 760
    items = [(RED, "+5 V (after the fuse)"), (BLK, "GND"), (ORG, "3.3 V from the D1 mini"),
             (GRN, "strip data"), (BLU, "sensors")]
    x = 40
    for c, s in items:
        add(f'<line x1="{x}" y1="{ly}" x2="{x+30}" y2="{ly}" stroke="{c}" stroke-width="4"/>')
        text(x + 38, ly, s, 13, fill="#333")
        x += 60 + len(s) * 7.5
    text(W - 30, ly, "dot = joined; crossing without a dot = not joined", 13, "end", "#666")

    add("</svg>")
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    from docs._cli import main

    main(render)
