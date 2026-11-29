#!/usr/bin/env python3
"""Draw the electronics box layout and the wire runs on the back
(docs/box_layout.svg), seen from the back with the clock face down.

Positions of the box walls, jack, lid bosses, grooves and notches are the
values of ballclock/tray.py mirrored for the back view; part sizes are
typical (D1 mini 34.2 x 25.6 mm, DIP-14, capacitor 8 x 12 mm).

Usage: python3 docs/box_layout.py docs/box_layout.svg
"""
import sys

RED, BLK, ORG, GRN, BLU, PUR = "#d62828", "#222222", "#e67700", "#2b9348", "#1971c2", "#7b2cbf"
out = []
add = out.append


def text(x, y, s, size=15, anchor="start", fill="#222", weight="normal"):
    add(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" '
        f'fill="{fill}" font-weight="{weight}" dominant-baseline="central">{s}</text>')


# ---------------- overview (whole clock, back view) ----------------
W_MM, H_MM = 814.2, 257.2
OS, OX, OY = 1.45, 110, 70  # scale and origin of the overview


def o(x, y):  # x is already the back-view coordinate
    return OX + x * OS, OY + (H_MM - y) * OS


def ow(x):  # front x -> back x
    return W_MM - x


W, H = 1400, 1440
add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
    'font-family="Helvetica, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="#fff"/>')
text(40, 30, "The back of the clock (lying face down), about 1:0.7", 18, weight="bold")

hexo = [(5.0, 128.6), (76.4, 5.0), (737.8, 5.0), (809.2, 128.6), (737.8, 252.2), (76.4, 252.2)]
pts = " ".join(f"{o(ow(x), y)[0]:.1f},{o(ow(x), y)[1]:.1f}" for x, y in hexo)
add(f'<polygon points="{pts}" fill="#f4f4f2" stroke="#888" stroke-width="2"/>')
# grooves: 20 columns, pitch 39.9, first at front x 18.06
for i in range(20):
    x = ow(18.06 + 39.9 * i)
    y0, y1 = (111.0, 146.7) if i == 0 else (11.1, 246.1)
    if i == 1:
        y0, y1 = 44.2, 213.0
    if i == 19:
        y0, y1 = 77.9, 179.8
    if i == 18:
        y0, y1 = 44.2, 213.0
    a, b = o(x, y1), o(x, y0)
    add(f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" '
        'stroke="#e8c9a6" stroke-width="9" stroke-linecap="round"/>')
# box
bx0, by0 = o(ow(166.0), 56.0)
bx1, by1 = o(ow(84.0), 2.4)
add(f'<rect x="{bx0:.1f}" y="{bx0 and by0:.1f}" width="{bx1-bx0:.1f}" height="{by1-by0:.1f}" '
    'fill="#dbe7f3" stroke="#1d4f7a" stroke-width="2.5"/>')
text((bx0 + bx1) / 2, by1 + 22, "box (enlarged below)", 14, "middle", "#1d4f7a", "bold")
# sensor and touch in the top rim
sx, sy = o(ow(113.9), 257.2)
tx, ty = o(ow(143.9), 257.2)
add(f'<circle cx="{sx:.1f}" cy="{sy:.1f}" r="8" fill="#ffe066" stroke="#8a6d1d" stroke-width="2"/>')
add(f'<rect x="{tx-12:.1f}" y="{ty-6:.1f}" width="24" height="12" rx="3" fill="#c92a2a"/>')
text(sx + 14, sy - 20, "photoresistor", 13, "start", "#555")
text(tx - 14, ty - 20, "TTP223", 13, "end", "#555")
# strip start / end
s0 = o(ow(18.06), 111.0)
add(f'<circle cx="{s0[0]:.1f}" cy="{s0[1]:.1f}" r="7" fill="{GRN}"/>')
text(s0[0] - 10, s0[1] - 22, "strip start (DIN)", 13, "end", GRN, "bold")
# power buses across all strip pieces, soldered to the cut pads
for yb, col, name in ((112.0, RED, "+5 V bus, 112 mm"), (145.2, BLK, "GND bus, 145 mm")):
    a, b = o(14.6, yb), o(W_MM - 14.6, yb)
    add(f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" '
        f'stroke="{col}" stroke-width="3"/>')
    for i in range(20):
        q = o(ow(18.06 + 39.9 * i), yb)
        add(f'<circle cx="{q[0]:.1f}" cy="{q[1]:.1f}" r="4" fill="{col}"/>')
    text(o(40, yb)[0], o(40, yb)[1] - 14, name, 13, "start", col, "bold")


def opath(pts, color, dash=""):
    d = "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in pts)
    add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="3" {dash} '
        'stroke-linejoin="round"/>')


# wire runs on the back (dashed)
dash = 'stroke-dasharray="8 5"'
nb = o(ow(97.9), 56.0)  # top notch over groove 2
nt = o(ow(137.8), 56.0)  # top notch over groove 3
nl = o(ow(164.9), 11.1)  # side-wall notch, power feed to the buses
opath([nb, (nb[0], o(0, 95)[1]), (s0[0], o(0, 95)[1]), s0], GRN, dash)
opath([(nt[0] + 5, nt[1]), (nt[0] + 5, sy + 14), (sx, sy + 14), (sx, sy + 8)], BLU, dash)
opath([(nt[0], nt[1]), (nt[0], ty + 14), (tx, ty + 14), (tx, ty + 6)], PUR, dash)
xa, xb = o(644.0, 0)[0], o(646.5, 0)[0]
opath([nl, (xa, nl[1]), (xa, o(0, 112.0)[1])], RED, dash)
opath([(nl[0], nl[1] + 3), (xb, nl[1] + 3), (xb, o(0, 145.2)[1])], BLK, dash)
text(xa - 8, o(0, 70)[1], "feed 0.5 mm²", 13, "end", RED, "bold")
text(70, OY + H_MM * OS + 60,
     "Seen from the back, so mirrored: the box is at the lower right, the strip starts on the right. Dots: solder points.",
     14, "start", "#444")

# ---------------- box detail ----------------
S, DX, DY = 11.0, 300, 640  # px per mm, origin (x'=84 mm, y=56 mm)
text(40, DY - 75, "Inside the box, lid off, 11:1 (grid 5 mm)", 18, weight="bold")


def p(x, y):  # x' back-view mm (84..166), y mm (2.4..56)
    return DX + (x - 84.0) * S, DY + (56.0 - y) * S


def rect(x0, y0, x1, y1, **kw):
    a, b = p(x0, y1), p(x1, y0)
    attrs = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in kw.items())
    add(f'<rect x="{a[0]:.1f}" y="{a[1]:.1f}" width="{b[0]-a[0]:.1f}" height="{b[1]-a[1]:.1f}" {attrs}/>')


def wire(pts, color, width=3.5):
    q = [p(*t) for t in pts]
    d = "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in q)
    add(f'<path d="{d}" fill="none" stroke="#fff" stroke-width="{width+5}" stroke-linejoin="round"/>')
    add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" '
        'stroke-linejoin="round" stroke-linecap="round"/>')


def dot(x, y, c):
    q = p(x, y)
    add(f'<circle cx="{q[0]:.1f}" cy="{q[1]:.1f}" r="5" fill="{c}"/>')


# walls and grid
rect(84, 2.4, 166, 56, fill="#9aa5b1")
rect(86, 4.4, 164, 54, fill="#fbfbf9")
for gx in range(90, 165, 5):
    a, b = p(gx, 4.4), p(gx, 54)
    add(f'<line x1="{a[0]}" y1="{a[1]}" x2="{b[0]}" y2="{b[1]}" stroke="#eee"/>')
for gy in range(5, 55, 5):
    a, b = p(86, gy), p(164, gy)
    add(f'<line x1="{a[0]}" y1="{a[1]}" x2="{b[0]}" y2="{b[1]}" stroke="#eee"/>')
# grooves with the strip under the floor
for gx in (112.2, 152.1):
    rect(gx - 5.3, 4.4, gx + 5.3, 54, fill="#f6e3cf", stroke="#e0b98f", stroke_dasharray="6 4")
text(p(112.2, 6)[0], p(112.2, 6)[1], "strip", 12, "middle", "#b07a45")
# wall notches
for (x, y, vertical) in ((112.2, 55, False), (152.1, 55, False), (85, 11.1, True), (165, 21.9, True)):
    if vertical:
        rect(x - 1, y - 4, x + 1, y + 4, fill="#fbfbf9")
    else:
        rect(x - 5.3, y - 1, x + 5.3, y + 1, fill="#fbfbf9")
# lid bosses
for bx, by in ((132.2, 49.0), (96.5, 22.4)):
    c = p(bx, by)
    add(f'<circle cx="{c[0]:.1f}" cy="{c[1]:.1f}" r="{4*S:.1f}" fill="#c8cdd2" stroke="#8a939c" stroke-width="1.5"/>')
    add(f'<circle cx="{c[0]:.1f}" cy="{c[1]:.1f}" r="{1.9*S:.1f}" fill="#8a939c"/>')
c = p(96.5, 22.4)
text(c[0], c[1] + 58, "lid boss", 12, "middle", "#666")

# DC jack (body behind the wall, nut on the wall)
rect(143, 4.4, 157, 7.4, fill="#888", stroke="#555")
rect(145, 7.4, 155, 20, fill="#444", rx="4")
rect(146.2, 20, 147.8, 22.5, fill="#bbb", stroke="#555")
rect(152.2, 20, 153.8, 22.5, fill="#bbb", stroke="#555")
q = p(150, 13.5)
text(q[0], q[1] - 10, "jack", 13, "middle", "#fff", "bold")
text(q[0], q[1] + 10, "DC 5.5", 12, "middle", "#ddd")
text(p(146.9, 23.8)[0] - 6, p(146.9, 23.8)[1], "−", 16, "end", BLK, "bold")
# fuse
rect(156.5, 23.5, 161.5, 31, fill="#f4d35e", stroke="#9c7c00", rx="6")
q = p(159, 27.2)
text(q[0] + 36, q[1], "MF-R300", 12, "start", "#7a5c00", "bold")

# D1 mini, antenna up
rect(101, 14, 126.6, 48.2, fill="#1d4f7a", rx="6")
rect(104, 32, 123.6, 47, fill="#cfd8dc", stroke="#90a4ae")
q = p(113.8, 39.5)
text(q[0], q[1] - 10, "ESP-12", 13, "middle", "#37474f", "bold")
text(q[0], q[1] + 12, "antenna up", 11, "middle", "#37474f")
rect(108, 14, 119.6, 16.5, fill="#aaa")
left = ["RST", "A0", "D0", "D5", "D6", "D7", "D8", "3V3"]
right = ["TX", "RX", "D1", "D2", "D3", "D4", "G", "5V"]
pin = {}
for i in range(8):
    y = 39.99 - 2.54 * i
    for x, name, side in ((102.6, left[i], 1), (125.0, right[i], -1)):
        c = p(x, y)
        add(f'<circle cx="{c[0]:.1f}" cy="{c[1]:.1f}" r="6" fill="#e9c46a" stroke="#8a6d1d"/>')
        pin[name] = (x, y)
        if name in ("A0", "3V3", "RX", "D2", "G", "5V"):
            text(c[0] + 10 * side, c[1], name, 11, "start" if side > 0 else "end", "#fff", "bold")
q = p(113.8, 25)
text(q[0], q[1], "D1 mini", 14, "middle", "#fff", "bold")

# 74AHCT125, notch up: left column 1..7 top-down, right 14..8 top-down
rect(147.2, 34, 152.8, 53, fill="#2d2d2d", rx="1")
c = p(150, 53)
add(f'<path d="M{c[0]-14:.1f} {c[1]:.1f} A14 14 0 0 0 {c[0]+14:.1f} {c[1]:.1f}" fill="#fbfbf9"/>')
chip = {}
for i in range(7):
    y = 51.12 - 2.54 * i
    chip[1 + i] = (146.2, y)
    chip[14 - i] = (153.8, y)
    for x in (146.2, 153.8):
        rect(x - 0.9, y - 0.4, x + 0.9, y + 0.4, fill="#bbb")
q = p(150, 43.5)
add(f'<text x="{q[0]:.1f}" y="{q[1]:.1f}" font-size="12" fill="#fff" font-weight="bold" '
    f'text-anchor="middle" dominant-baseline="central" transform="rotate(-90 {q[0]:.1f} {q[1]:.1f})">74AHCT125</text>')
c = p(146.2, 51.12)
text(c[0] + 18, c[1], "1", 11, "start", "#fff", "bold")

# capacitor, standing on the floor, legs down to the buses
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
# GND: jack - tab, feed to the buses, chip column 1-4-5-7, D1 G, cap -, 10k
wire([(147, 22.5), (143.2, 22.5), (143.2, 8), (85, 8)], BLK)
dot(143.2, 22.5, BLK)
wire([(136.6, 15), (136.6, 8)], BLK); dot(136.6, 8, BLK)
wire([chip[1], (145, 51.12), (145, 35.88)], BLK)
for n in (4, 5, 7):
    dot(145, chip[n][1], BLK)
wire([(145, 35.88), (143.2, 35.88), (143.2, 22.5)], BLK)
wire([pin["G"], (129, 22.21 + 2.54), (129, 8)], BLK); dot(129, 8, BLK)
wire([(90, 29), (90, 8)], BLK); dot(90, 8, BLK)
# +5V: jack + tab, fuse, chip column 14-13-12-10-9, D1 5V, cap +, feed to the buses
wire([(153, 22.5), (159, 22.5), (159, 23.5)], RED)
wire([(159, 31), (159, 32.5), (162.5, 32.5), (162.5, 51.12), chip[14]], RED)
wire([chip[14], (155, 51.12), (155, 38.42)], RED)
for n in (13, 12, 10, 9):
    dot(155, chip[n][1], RED)
wire([(159, 32.5), (127.6, 32.5), (127.6, 12), (85, 12)], RED)
dot(159, 32.5, RED)
wire([pin["5V"], (127.6, 22.21)], RED); dot(127.6, 22.21, RED)
wire([(131.5, 15), (131.5, 12), (127.6, 12)], RED); dot(127.6, 12, RED)
# data: RX -> 1A, 1Y -> 330 -> up through the notch to the strip start
wire([pin["RX"], (136, 37.45), (136, 48.58), chip[2]], GRN)
wire([chip[3], (143, 46.04), (143, 47)], GRN)
wire([(143, 53), (143, 54), (151, 54), (151, 56.5)], GRN)
# light sensor: A0 node with 10k, two wires up to the photoresistor
wire([pin["A0"], (92, 37.45), (92, 37), (90, 37)], BLU); dot(92, 37.45, BLU)
wire([(92, 37.45), (92, 52), (108.5, 52), (108.5, 56.5)], BLU)
wire([pin["3V3"], (99.5, 22.21), (99.5, 27), (100.5, 27)], ORG)
wire([(100.5, 27), (100.5, 53), (111, 53), (111, 56.5)], ORG)
# touch module: D2 and its own 3V3 / GND go up through the other notch
wire([pin["D2"], (127.9, 32.42), (127.9, 51.5), (116, 51.5), (116, 56.5)], PUR)
wire([(87.0, 8), (87.0, 52.5), (106, 52.5)], BLK)
wire([(106, 52.5), (106, 56.5)], BLK)
dot(87.0, 8, BLK)
wire([(100.5, 53), (113.5, 53), (113.5, 56.5)], ORG)
dot(100.5, 27, ORG)

# exit labels
lab = [((85, 10), "to the buses: +5 V, GND", "end", -14, RED),
       ((112, 57.5), "to the sensors: photoresistor (3V3, A0), TTP223 (OUT, 3V3, GND)", "middle", -20, BLU),
       ((151, 57.5), "DIN to the strip start", "start", -20, GRN)]
for (x, y), s, anc, off, col in lab:
    q = p(x, y)
    text(q[0] + (off if anc == "end" else 0), q[1] + (0 if anc == "end" else off), s, 13, anc, col, "bold")

# notes
ny = DY + (56 - 2.4) * S + 50
notes = [
    "Two grooves with the strip run under the box floor: lay the parts on top and tape the bottom of the D1 mini.",
    "11 mm under the lid: no pin headers on the D1 mini, solder the wires into its holes; lay the capacitor and the",
    "fuse on their side. Flash the D1 mini before mounting it: its USB faces a wall, later updates go over Wi-Fi.",
    "The photoresistor and the TTP223 sit in the top rim, about 20 cm away; the 10k resistor stays in the box.",
    "Spare 74AHCT125 pins as in docs/wiring.svg: left row 1-4-5-7 to GND, right row 14-13-12-10-9 to +5 V.",
]
for i, s in enumerate(notes):
    text(40, ny + 22 * i, s, 14, "start", "#333")

add("</svg>")
open(sys.argv[1], "w").write("\n".join(out))
