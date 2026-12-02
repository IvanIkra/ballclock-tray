"""Draw the electronics box layout and the wire runs on the back
(docs/box_layout.svg), seen from the back with the clock face down.

The plate, grooves, box walls, jack, lid bosses, notches and power bus
heights come from ``ballclock`` for the given ball size; part sizes are
typical (ESP32-S3 SuperMini 23.5 x 18 mm, DIP-14, capacitor 8 x 12 mm) and are placed
by hand inside the box.

Usage: python3 -m docs.box_layout [--ball-d MM] [--led-pitch MM] docs/box_layout.svg
"""

from __future__ import annotations

from ballclock.geometry import Layout
from ballclock.tray import BOX_WALL, GROOVE_W, LID_BOSS_R, Tray

RED, BLK, ORG, GRN, BLU, PUR = "#d62828", "#222222", "#e67700", "#2b9348", "#1971c2", "#7b2cbf"


def bus_heights(layout: Layout) -> tuple[float, float]:
    """Cut lines shared by every strip piece: between LEDs 3-4 and 4-5 of a
    7-LED column. The +5 V bus runs on the lower one, GND on the upper."""
    col = next(c for c in layout.columns if len(c.leds) == 7)
    ys = sorted(layout.balls[i].led_y for i in col.leds)
    return (ys[2] + ys[3]) / 2, (ys[3] + ys[4]) / 2


def render(layout: Layout) -> str:
    t = Tray(layout)
    out: list[str] = []
    add = out.append

    def text(x, y, s, size=15, anchor="start", fill="#222", weight="normal"):
        add(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" '
            f'fill="{fill}" font-weight="{weight}" dominant-baseline="central">{s}</text>')

    # ---------------- overview (whole clock, back view) ----------------
    w_mm, h_mm = layout.width, layout.height
    os_, ox, oy = 1.45, 110, 70  # scale and origin of the overview

    def o(x, y):  # x is already the back-view coordinate
        return ox + x * os_, oy + (h_mm - y) * os_

    def ow(x):  # front x -> back x
        return w_mm - x

    W, H = 1400, 1440
    add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
        'font-family="Helvetica, Arial, sans-serif">')
    add(f'<rect width="{W}" height="{H}" fill="#fff"/>')
    text(40, 30, f"The back of the clock (lying face down), about 1:0.7, ball {layout.p.ball_d:g} mm",
         18, weight="bold")

    pts = " ".join(f"{o(ow(x), y)[0]:.1f},{o(ow(x), y)[1]:.1f}" for x, y in layout.outline())
    add(f'<polygon points="{pts}" fill="#f4f4f2" stroke="#888" stroke-width="2"/>')
    grooves = t.grooves()
    for g in grooves:
        a, b = o(ow(g.x), g.y1), o(ow(g.x), g.y0)
        add(f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" '
            'stroke="#e8c9a6" stroke-width="9" stroke-linecap="round"/>')
    x0, y0, x1, y1 = t.box
    bx0, by0 = o(ow(x1), y1)
    bx1, by1 = o(ow(x0), y0)
    add(f'<rect x="{bx0:.1f}" y="{by0:.1f}" width="{bx1 - bx0:.1f}" height="{by1 - by0:.1f}" '
        'fill="#dbe7f3" stroke="#1d4f7a" stroke-width="2.5"/>')
    text((bx0 + bx1) / 2, by1 + 22, "box (enlarged below)", 14, "middle", "#1d4f7a", "bold")
    sx, sy = o(ow(t.sensor()[0]), h_mm)
    tx, ty = o(ow(t.touch()[0]), h_mm)
    add(f'<circle cx="{sx:.1f}" cy="{sy:.1f}" r="8" fill="#ffe066" stroke="#8a6d1d" stroke-width="2"/>')
    add(f'<rect x="{tx - 12:.1f}" y="{ty - 6:.1f}" width="24" height="12" rx="3" fill="#c92a2a"/>')
    text(sx + 14, sy - 20, "photoresistor", 13, "start", "#555")
    text(tx - 14, ty - 20, "TTP223", 13, "end", "#555")
    g0 = grooves[0]
    s0 = o(ow(g0.x), g0.y0)
    add(f'<circle cx="{s0[0]:.1f}" cy="{s0[1]:.1f}" r="7" fill="{GRN}"/>')
    text(s0[0] - 10, s0[1] - 22, "strip start (DIN)", 13, "end", GRN, "bold")
    y_plus, y_gnd = bus_heights(layout)
    ends = (ow(grooves[-1].x) - 3.5, ow(g0.x) + 3.5)
    for yb, col, name in ((y_plus, RED, "+5 V bus"), (y_gnd, BLK, "GND bus")):
        a, b = o(ends[0], yb), o(ends[1], yb)
        add(f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" '
            f'stroke="{col}" stroke-width="3"/>')
        for g in grooves:
            q = o(ow(g.x), yb)
            add(f'<circle cx="{q[0]:.1f}" cy="{q[1]:.1f}" r="4" fill="{col}"/>')
        text(o(40, yb)[0], o(40, yb)[1] - 14, f"{name}, {yb:.1f} mm", 13, "start", col, "bold")

    def opath(pts, color, dash=""):
        d = "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in pts)
        add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="3" {dash} '
            'stroke-linejoin="round"/>')

    # wire runs on the back (dashed): DIN and the sensors leave through the
    # top wall notches, the power feed through the notch in the inner side
    # wall (the one towards the clock's middle)
    top = sorted((n for n in t.wire_notches() if n[2] == 0.0), key=lambda n: n[0])
    side = min((n for n in t.wire_notches() if n[2] == 90.0), key=lambda n: n[1])
    dash = 'stroke-dasharray="8 5"'
    nb = o(ow(top[0][0]), y1)  # nearer the strip start: DIN
    nt = o(ow(top[1][0]), y1)  # the other one: sensors
    nl = o(ow(side[0]), side[1])
    y_din = g0.y0 - 16.0
    opath([nb, (nb[0], o(0, y_din)[1]), (s0[0], o(0, y_din)[1]), s0], GRN, dash)
    opath([(nt[0] + 5, nt[1]), (nt[0] + 5, sy + 14), (sx, sy + 14), (sx, sy + 8)], BLU, dash)
    opath([(nt[0], nt[1]), (nt[0], ty + 14), (tx, ty + 14), (tx, ty + 6)], PUR, dash)
    xa, xb = o(ow(x1 + 4.0), 0)[0], o(ow(x1 + 6.5), 0)[0]
    opath([nl, (xa, nl[1]), (xa, o(0, y_plus)[1])], RED, dash)
    opath([(nl[0], nl[1] + 3), (xb, nl[1] + 3), (xb, o(0, y_gnd)[1])], BLK, dash)
    text(xa - 8, o(0, 70)[1], "feed 0.5 mm²", 13, "end", RED, "bold")
    text(70, oy + h_mm * os_ + 60,
         "Seen from the back, so mirrored: the box is at the lower right, the strip starts on the right. "
         "Dots: solder points.", 14, "start", "#444")

    # ---------------- box detail ----------------
    # Box frame: x' runs 84..166 from the left wall to the right one in the
    # back view, y is the model's y. The parts are placed in this frame;
    # model features are mapped into it with bk().
    S, DX, DY = 11.0, 300, 640  # px per mm, origin (x' = 84, y = y1)
    L0, L1 = 84.0, 84.0 + (x1 - x0)
    text(40, DY - 75, "Inside the box, lid off, 11:1 (grid 5 mm)", 18, weight="bold")

    def bk(xf):  # front x -> box frame x'
        return L0 + x1 - xf

    def p(x, y):
        return DX + (x - L0) * S, DY + (y1 - y) * S

    def rect(xa, ya, xb, yb, **kw):
        a, b = p(xa, yb), p(xb, ya)
        attrs = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in kw.items())
        add(f'<rect x="{a[0]:.1f}" y="{a[1]:.1f}" width="{b[0] - a[0]:.1f}" '
            f'height="{b[1] - a[1]:.1f}" {attrs}/>')

    def wire(pts, color, width=3.5):
        q = [p(*pt) for pt in pts]
        d = "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in q)
        add(f'<path d="{d}" fill="none" stroke="#fff" stroke-width="{width + 5}" stroke-linejoin="round"/>')
        add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" '
            'stroke-linejoin="round" stroke-linecap="round"/>')

    def dot(x, y, c):
        q = p(x, y)
        add(f'<circle cx="{q[0]:.1f}" cy="{q[1]:.1f}" r="5" fill="{c}"/>')

    iw0, iw1, ih0, ih1 = L0 + BOX_WALL, L1 - BOX_WALL, y0 + BOX_WALL, y1 - BOX_WALL
    rect(L0, y0, L1, y1, fill="#9aa5b1")
    rect(iw0, ih0, iw1, ih1, fill="#fbfbf9")
    for gx in range(90, int(iw1) + 1, 5):
        a, b = p(gx, ih0), p(gx, ih1)
        add(f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" stroke="#eee"/>')
    for gy in range(5, int(ih1) + 1, 5):
        a, b = p(iw0, gy), p(iw1, gy)
        add(f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" stroke="#eee"/>')
    inside = sorted(bk(g.x) for g in grooves if x0 < g.x < x1)
    for gx in inside:
        rect(gx - GROOVE_W / 2, ih0, gx + GROOVE_W / 2, ih1,
             fill="#f6e3cf", stroke="#e0b98f", stroke_dasharray="6 4")
    text(p(inside[0], 6)[0], p(inside[0], 6)[1], "strip", 12, "middle", "#b07a45")
    for x, y, ang, wd in t.wire_notches():
        xb_ = bk(x)
        if ang == 90.0:
            rect(xb_ - BOX_WALL / 2, y - wd / 2, xb_ + BOX_WALL / 2, y + wd / 2, fill="#fbfbf9")
        else:
            rect(xb_ - wd / 2, y - BOX_WALL / 2, xb_ + wd / 2, y + BOX_WALL / 2, fill="#fbfbf9")
    bosses = [(bk(x), y) for x, y in t.lid_bosses()]
    for bx, by in bosses:
        c = p(bx, by)
        add(f'<circle cx="{c[0]:.1f}" cy="{c[1]:.1f}" r="{LID_BOSS_R * S:.1f}" fill="#c8cdd2" '
            'stroke="#8a939c" stroke-width="1.5"/>')
        add(f'<circle cx="{c[0]:.1f}" cy="{c[1]:.1f}" r="{1.9 * S:.1f}" fill="#8a939c"/>')
    c = p(*min(bosses))
    text(c[0], c[1] + 58, "lid boss", 12, "middle", "#666")

    # DC jack: nut on the wall, body behind it, lugs 3 mm either side
    jx = bk(t.box_holes()["jack"][0])
    rect(jx - 7, ih0, jx + 7, ih0 + 3, fill="#888", stroke="#555")
    rect(jx - 5, ih0 + 3, jx + 5, 20, fill="#444", rx="4")
    for lx in (jx - 3, jx + 3):
        rect(lx - 0.8, 20, lx + 0.8, 22.5, fill="#bbb", stroke="#555")
    q = p(jx, 13.5)
    text(q[0], q[1] - 10, "jack", 13, "middle", "#fff", "bold")
    text(q[0], q[1] + 10, "DC 5.5", 12, "middle", "#ddd")
    text(p(jx - 3.1, 23.8)[0] - 6, p(jx - 3.1, 23.8)[1], "\u2212", 16, "end", BLK, "bold")
    jm, jp = jx - 3, jx + 3  # minus and plus lugs
    fx = jx + 9  # fuse centre
    rect(fx - 2.5, 23.5, fx + 2.5, 31, fill="#f4d35e", stroke="#9c7c00", rx="6")
    q = p(fx, 27.2)
    text(q[0] + 36, q[1], "MF-R300", 12, "start", "#7a5c00", "bold")

    # ESP32-S3 SuperMini, USB down, antenna up. The header pitch is 2.54 mm
    # and the rows are 15.2 mm apart; the left row holds the power pins.
    rect(107, 14, 125, 37.5, fill="#1d4f7a", rx="6")
    rect(110.5, 14, 117.5, 16, fill="#aaa")
    rect(112.5, 32.8, 122, 36.8, fill="#cfd8dc", stroke="#90a4ae")
    text(p(117.25, 34.8)[0], p(117.25, 34.8)[1], "antenna up", 11, "middle", "#37474f")
    left = ["5V", "GND", "3V3", "13", "12", "11", "10", "9", "8"]
    right = ["TX", "RX", "1", "2", "3", "4", "5", "6", "7"]
    pin = {}
    for i in range(9):
        y = 16.3 + 2.54 * i
        for x, name, sd in ((108.4, left[i], 1), (123.6, "IO" + right[i], -1)):
            c = p(x, y)
            add(f'<circle cx="{c[0]:.1f}" cy="{c[1]:.1f}" r="6" fill="#e9c46a" stroke="#8a6d1d"/>')
            pin[name] = (x, y)
            if name in ("5V", "GND", "3V3", "9", "8", "IO4"):
                label = name if name[0] in "5G3I" else "IO" + name
                text(c[0] + 10 * sd, c[1], label, 11, "start" if sd > 0 else "end", "#fff", "bold")
    q = p(116, 25)
    text(q[0] - 4, q[1] - 10, "ESP32-S3", 13, "middle", "#fff", "bold")
    text(q[0] - 4, q[1] + 10, "SuperMini", 12, "middle", "#cfe")

    # 74AHCT125, notch up: left column 1..7 top-down, right 14..8 top-down
    rect(147.2, 34, 152.8, 53, fill="#2d2d2d", rx="1")
    c = p(150, 53)
    add(f'<path d="M{c[0] - 14:.1f} {c[1]:.1f} A14 14 0 0 0 {c[0] + 14:.1f} {c[1]:.1f}" fill="#fbfbf9"/>')
    chip = {}
    for i in range(7):
        y = 51.12 - 2.54 * i
        chip[1 + i] = (146.2, y)
        chip[14 - i] = (153.8, y)
        for x in (146.2, 153.8):
            rect(x - 0.9, y - 0.4, x + 0.9, y + 0.4, fill="#bbb")
    q = p(150, 43.5)
    add(f'<text x="{q[0]:.1f}" y="{q[1]:.1f}" font-size="12" fill="#fff" font-weight="bold" '
        f'text-anchor="middle" dominant-baseline="central" '
        f'transform="rotate(-90 {q[0]:.1f} {q[1]:.1f})">74AHCT125</text>')
    c = p(146.2, 51.12)
    text(c[0] + 18, c[1], "1", 11, "start", "#fff", "bold")

    # capacitor, lying on the floor, legs down to the buses
    rect(130, 15, 138, 27, fill="#264653", rx="6")
    rect(136.4, 15, 138, 27, fill="#8ab")
    q = p(134, 21)
    text(q[0] - 6, q[1], "1000", 11, "middle", "#fff", "bold")
    text(p(131.5, 28.6)[0], p(131.5, 28.6)[1], "+", 15, "middle", RED, "bold")

    # 10k and 330
    rect(88.6, 29, 91.4, 37, fill="#f1e3c6", stroke="#8a6d1d", rx="3")
    text(p(92.8, 28.2)[0], p(92.8, 28.2)[1], "10k", 12, "start", "#555")
    rect(141.6, 47, 144.4, 53, fill="#f1e3c6", stroke="#8a6d1d", rx="3")
    text(p(140.6, 50)[0], p(140.6, 50)[1], "330", 12, "end", "#555")

    # ---- wires ----
    xl = iw0 - 1.0  # exit through the left wall notch
    # GND: jack lug, feed to the buses, chip column 1-4-5-7, board GND, cap -, 10k
    wire([(jm, 22.5), (143.2, 22.5), (143.2, 8), (xl, 8)], BLK)
    dot(143.2, 22.5, BLK)
    wire([(136.6, 15), (136.6, 8)], BLK)
    dot(136.6, 8, BLK)
    wire([chip[1], (145, 51.12), (145, 35.88)], BLK)
    for n in (4, 5, 7):
        dot(145, chip[n][1], BLK)
    wire([(145, 35.88), (143.2, 35.88), (143.2, 22.5)], BLK)
    wire([pin["GND"], (101.5, pin["GND"][1]), (101.5, 15), (90, 15)], BLK)
    dot(90, 15, BLK)
    wire([(90, 29), (90, 8)], BLK)
    dot(90, 8, BLK)
    # +5V: jack lug, fuse, chip column 14-13-12-10-9, board 5V, cap +, feed
    wire([(jp, 22.5), (fx, 22.5), (fx, 23.5)], RED)
    wire([(fx, 31), (fx, 32.5), (162.5, 32.5), (162.5, 51.12), chip[14]], RED)
    wire([chip[14], (155, 51.12), (155, 38.42)], RED)
    for n in (13, 12, 10, 9):
        dot(155, chip[n][1], RED)
    wire([(fx, 32.5), (127.6, 32.5), (127.6, 12), (xl, 12)], RED)
    dot(fx, 32.5, RED)
    wire([pin["5V"], (104.5, pin["5V"][1]), (104.5, 12)], RED)
    dot(104.5, 12, RED)
    wire([(131.5, 15), (131.5, 12), (127.6, 12)], RED)
    dot(127.6, 12, RED)
    # data: IO4 -> 1A, 1Y -> 330 -> up through the notch to the strip start
    nd, ns = inside[1], inside[0]  # notch x' for DIN and for the sensors
    yt = y1 + 0.5
    wire([pin["IO4"], (125.6, 29.0), (125.6, 38.5), (136, 38.5), (136, 48.58), chip[2]], GRN)
    wire([chip[3], (143, 46.04), (143, 47)], GRN)
    wire([(143, 53), (143, 54), (nd - 1, 54), (nd - 1, yt)], GRN)
    # five wires up through the sensor notch, nested so they do not cross:
    # TTP223 GND, 3V3 twice (photoresistor, TTP223), IO9, IO8
    s_gnd, s_3a, s_3b, s_l, s_b = ns - 4.5, ns - 2.5, ns - 0.5, ns + 1.5, ns + 3.5
    wire([(87.0, 8), (87.0, 53.2), (s_gnd, 53.2), (s_gnd, yt)], BLK)
    dot(87.0, 8, BLK)
    wire([pin["3V3"], (103.4, pin["3V3"][1]), (103.4, 51.8), (s_3b, 51.8), (s_3b, yt)], ORG)
    wire([(s_3a, 51.8), (s_3a, yt)], ORG)
    dot(s_3a, 51.8, ORG)
    # light sensor: IO9 node with the 10k to GND (crosses 3V3, not joined)
    wire([pin["9"], (104.8, pin["9"][1]), (104.8, 50.4), (s_l, 50.4), (s_l, yt)], BLU)
    wire([(104.8, 40), (92, 40), (92, 37), (90, 37)], BLU)
    dot(104.8, 40, BLU)
    # touch module output
    wire([pin["8"], (106.1, pin["8"][1]), (106.1, 49), (s_b, 49), (s_b, yt)], PUR)

    lab = [((L0 + 1, 10), "to the buses: +5 V, GND", "end", -14, RED),
           ((ns, y1 + 1.5), "to the sensors: photoresistor (3V3, IO9), TTP223 (GND, 3V3, OUT to IO8)",
            "middle", -20, BLU),
           ((nd - 1, y1 + 1.5), "DIN to the strip start", "start", -20, GRN)]
    for (x, y), s, anc, off, col in lab:
        q = p(x, y)
        text(q[0] + (off if anc == "end" else 0), q[1] + (0 if anc == "end" else off), s, 13, anc, col, "bold")

    ny = DY + (y1 - y0) * S + 50
    notes = [
        "Two grooves with the strip run under the box floor: lay the parts on top and tape the bottom of the board.",
        "11 mm under the lid: no pin headers on the board, solder the wires into its holes; lay the capacitor and the",
        "fuse on their side. Flash the board before mounting it: its USB faces a wall, later updates go over Wi-Fi.",
        "The photoresistor and the TTP223 sit in the top rim, about 20 cm away; the 10k resistor stays in the box.",
        "Spare 74AHCT125 pins as in docs/wiring.svg: left row 1-4-5-7 to GND, right row 14-13-12-10-9 to +5 V.",
    ]
    for i, s in enumerate(notes):
        text(40, ny + 22 * i, s, 14, "start", "#333")
    add("</svg>")
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    from docs._cli import main

    main(render)
