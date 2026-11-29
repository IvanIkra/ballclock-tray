"""Draw the strip serpentine (docs/strip.svg), seen from the back with the
clock face down: the 20 strip pieces in their grooves, LED numbers, the
direction and the jumper wires with their lengths, pad to pad.

Usage: python3 -m docs.strip [--ball-d MM] [--led-pitch MM] docs/strip.svg
"""

from __future__ import annotations

from ballclock.geometry import Layout
from ballclock.tray import Tray

GRN, RED = "#2b9348", "#d62828"


def render(layout: Layout) -> str:
    t = Tray(layout)
    out: list[str] = []
    add = out.append

    def text(x, y, s, size=13, anchor="middle", fill="#222", weight="normal"):
        add(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" '
            f'fill="{fill}" font-weight="{weight}" dominant-baseline="central">{s}</text>')

    w_mm, h_mm = layout.width, layout.height
    sc, ox, oy = 1.6, 50, 125
    W, H = round(w_mm * sc + 2 * ox), round(h_mm * sc + oy + 150)

    def o(x, y):  # front coordinates -> back view
        return ox + (w_mm - x) * sc, oy + (h_mm - y) * sc

    add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
        'font-family="Helvetica, Arial, sans-serif">')
    add(f'<rect width="{W}" height="{H}" fill="#fff"/>')
    add('<defs><marker id="arr" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="5" '
        'markerHeight="5" orient="auto"><path d="M0 0 L10 5 L0 10 z" fill="#b07a45"/></marker></defs>')
    text(40, 30, f"Strip serpentine, seen from the back (clock face down), ball {layout.p.ball_d:g} mm, "
         f"LED pitch {layout.p.led_pitch:g} mm", 18, "start", weight="bold")
    text(40, 55, "Pieces are numbered from the strip start next to the box; LED numbers are the strip order "
         "from 0.", 14, "start", "#555")

    pts = " ".join(f"{o(x, y)[0]:.1f},{o(x, y)[1]:.1f}" for x, y in layout.outline())
    add(f'<polygon points="{pts}" fill="#f4f4f2" stroke="#888" stroke-width="2"/>')
    x0, y0, x1, y1 = t.box
    a, b = o(x1, y1), o(x0, y0)
    add(f'<rect x="{a[0]:.1f}" y="{a[1]:.1f}" width="{b[0] - a[0]:.1f}" height="{b[1] - a[1]:.1f}" '
        'fill="#dbe7f3" stroke="#1d4f7a" stroke-width="1.5" fill-opacity="0.6"/>')
    text((a[0] + b[0]) / 2, b[1] + 14, "box", 13, fill="#1d4f7a", weight="bold")

    for g in t.grooves():
        a, b = o(g.x, g.y1), o(g.x, g.y0)
        add(f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" '
            'stroke="#f1dcc4" stroke-width="16" stroke-linecap="round"/>')

    wires = t.jumper_wires()
    pads = t._pads()
    for i, c in enumerate(t.channels()):
        q = [o(c.a[0], pads[i][1]), o(*c.a), o(*c.b), o(c.b[0], pads[i + 1][0])]
        d = "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in q)
        add(f'<path d="{d}" fill="none" stroke="{RED}" stroke-width="2.5" stroke-linejoin="round"/>')
        mx, my = (o(*c.a)[0] + o(*c.b)[0]) / 2, (o(*c.a)[1] + o(*c.b)[1]) / 2
        dy = -11 if c.a[1] > h_mm / 2 else 11
        add(f'<rect x="{mx - 17:.1f}" y="{my + dy - 8:.1f}" width="34" height="16" rx="3" fill="#fff" '
            'fill-opacity="0.85"/>')
        text(mx, my + dy, f"{wires[i]:.0f}", 12, fill=RED, weight="bold")

    for col in layout.columns:
        balls = [layout.balls[i] for i in col.leds]
        din, dout = o(col.x, pads[col.index][0]), o(col.x, pads[col.index][1])
        add(f'<line x1="{din[0]:.1f}" y1="{din[1]:.1f}" x2="{dout[0]:.1f}" y2="{dout[1]:.1f}" '
            'stroke="#b07a45" stroke-width="3" marker-end="url(#arr)"/>')
        for b in balls:
            q = o(b.led_x, b.led_y)
            add(f'<rect x="{q[0] - 7:.1f}" y="{q[1] - 7:.1f}" width="14" height="14" rx="2" '
                'fill="#fff" stroke="#555"/>')
            text(q[0], q[1], str(b.index), 8, fill="#333")
        lab = o(col.x, layout.height)
        text(lab[0], lab[1] - 26, f"#{col.index + 1}", 13, weight="bold")
        text(lab[0], lab[1] - 12, f"{len(col.leds)} LED", 10, fill="#555")

    s0 = o(layout.columns[0].x, pads[0][0])
    add(f'<circle cx="{s0[0]:.1f}" cy="{s0[1]:.1f}" r="6" fill="{GRN}"/>')
    text(s0[0] - 10, s0[1] + 16, "DIN", 13, "end", GRN, "bold")

    ly = oy + h_mm * sc + 40
    counts = [len(c.leds) for c in layout.columns]
    lines = [
        f"Cut the strip into {len(counts)} pieces: " + ", ".join(str(n) for n in counts)
        + f" LEDs ({sum(counts)} in all, about {sum(counts) * layout.p.led_pitch / 1000:.2f} m).",
        "Brown arrow: DIN to DOUT of a piece, the way the arrows engraved in the grooves point.",
        "Red: the jumpers in their channels, three wires each (+5 V, data, GND); numbers are the wire length "
        "pad to pad in mm,",
        "add about 10 mm for stripping. Lengths are also printed by make data.",
    ]
    for i, s in enumerate(lines):
        text(40, ly + 22 * i, s, 14, "start", "#333")
    add("</svg>")
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    from docs._cli import main

    main(render)
