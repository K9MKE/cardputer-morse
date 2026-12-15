#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draw the schematic and wiring diagram as SVG (no dependencies).

    python3 make_drawings.py ../images
"""
import os
import sys

FONT = "font-family='DejaVu Sans, Helvetica, Arial, sans-serif'"
INK = "#1d2330"
MUTED = "#6b7280"
ACCENT = "#c2410c"


class Svg:
    def __init__(self, w, h):
        self.w, self.h, self.parts = w, h, []

    def add(self, s):
        self.parts.append(s)

    def line(self, *pts, color=INK, width=2, dash=None):
        d = " ".join(f"{x},{y}" for x, y in pts)
        da = f" stroke-dasharray='{dash}'" if dash else ""
        self.add(f"<polyline points='{d}' fill='none' stroke='{color}' stroke-width='{width}' "
                 f"stroke-linecap='round' stroke-linejoin='round'{da}/>")

    def rect(self, x, y, w, h, fill="none", color=INK, width=2, rx=0):
        self.add(f"<rect x='{x}' y='{y}' width='{w}' height='{h}' rx='{rx}' fill='{fill}' "
                 f"stroke='{color}' stroke-width='{width}'/>")

    def circle(self, x, y, r, fill=INK, color=INK, width=0):
        self.add(f"<circle cx='{x}' cy='{y}' r='{r}' fill='{fill}' stroke='{color}' stroke-width='{width}'/>")

    def text(self, x, y, s, size=15, color=INK, anchor="start", weight="normal"):
        s = s.replace("&", "&amp;").replace("<", "&lt;")
        self.add(f"<text x='{x}' y='{y}' {FONT} font-size='{size}' fill='{color}' "
                 f"text-anchor='{anchor}' font-weight='{weight}'>{s}</text>")

    def save(self, path):
        with open(path, "w") as f:
            f.write(f"<svg xmlns='http://www.w3.org/2000/svg' width='{self.w}' height='{self.h}' "
                    f"viewBox='0 0 {self.w} {self.h}'>\n<rect width='100%' height='100%' fill='white'/>\n")
            f.write("\n".join(self.parts))
            f.write("\n</svg>\n")


def ground(s, x, y):
    s.line((x, y), (x, y + 12))
    s.line((x - 12, y + 12), (x + 12, y + 12))
    s.line((x - 7, y + 17), (x + 7, y + 17))
    s.line((x - 3, y + 22), (x + 3, y + 22))


def resistor(s, x, y, ref, val):
    s.rect(x - 28, y - 9, 56, 18, fill="white")
    s.text(x, y - 16, ref, 14, anchor="middle", weight="bold")
    s.text(x, y + 30, val, 13, MUTED, anchor="middle")


def capacitor_down(s, x, y, ref, val):
    # From the signal line at y down to ground.
    s.circle(x, y, 4)
    s.line((x, y), (x, y + 30))
    s.line((x - 14, y + 30), (x + 14, y + 30), width=3)
    s.line((x - 14, y + 38), (x + 14, y + 38), width=3)
    s.line((x, y + 38), (x, y + 60))
    ground(s, x, y + 60)
    s.text(x + 20, y + 32, ref, 14, weight="bold")
    s.text(x + 20, y + 48, val, 13, MUTED)


def tvs_down(s, x, y, ref, val):
    # Bidirectional TVS: two back-to-back diodes.
    s.circle(x, y, 4)
    s.line((x, y), (x, y + 18))
    for top in (y + 18, y + 44):
        # triangle pointing down for the first, up for the second
        if top == y + 18:
            s.add(f"<polygon points='{x-10},{top} {x+10},{top} {x},{top+13}' fill='white' stroke='{INK}' stroke-width='2'/>")
            s.line((x - 10, top + 13), (x + 10, top + 13))
        else:
            s.add(f"<polygon points='{x-10},{top+13} {x+10},{top+13} {x},{top}' fill='white' stroke='{INK}' stroke-width='2'/>")
            s.line((x - 10, top), (x + 10, top))
    s.line((x, y + 31), (x, y + 44))
    s.line((x, y + 57), (x, y + 70))
    ground(s, x, y + 70)
    s.text(x + 18, y + 36, ref, 14, weight="bold")
    s.text(x + 18, y + 52, val, 13, MUTED)


def schematic(path):
    s = Svg(940, 560)
    s.text(30, 38, "Cardputer key adapter: schematic", 22, weight="bold")
    s.text(30, 62, "One circuit per contact: 1 k series resistor, 1 nF filter to ground, ESD clamp at the jack.", 14, MUTED)

    # J2: Grove pigtail
    s.rect(40, 110, 170, 330, fill="#f8fafc", rx=6)
    s.text(125, 100, "J2  Grove pigtail", 15, anchor="middle", weight="bold")
    s.text(125, 460, "to CardputerZero Grove port", 13, MUTED, anchor="middle")
    pins = [("Yellow", "G14", 160), ("White", "G15", 280), ("Black", "GND", 380), ("Red", "5V", 420)]
    for color, name, y in pins:
        s.text(56, y + 5, f"{color}", 14)
        s.text(196, y + 5, name, 14, anchor="end", weight="bold")
        s.line((210, y), (240, y))
    # 5V not connected
    s.line((240, 420), (262, 420))
    s.line((256, 412), (268, 428), color=ACCENT, width=2.5)
    s.line((256, 428), (268, 412), color=ACCENT, width=2.5)
    s.text(278, 425, "not connected", 13, ACCENT)
    # GND pin to ground
    s.line((240, 380), (270, 380))
    ground(s, 270, 380)

    # J1: 3.5 mm jack
    jx = 770
    s.rect(jx, 110, 130, 330, fill="#f8fafc", rx=6)
    s.text(jx + 65, 100, "J1  3.5 mm stereo jack", 15, anchor="middle", weight="bold")
    s.text(jx + 65, 460, "CUI SJ1-3523N", 13, MUTED, anchor="middle")
    for label, y in (("Tip", 160), ("Ring", 280), ("Sleeve", 380)):
        s.text(jx + 16, y + 5, label, 14, weight="bold")
    s.line((jx - 30, 380), (jx, 380))
    ground(s, jx - 30, 380)

    for y, sig, line, rref, cref, dpin in ((160, "DIT", "TIP", "R1", "C1", "D1a"),
                                           (280, "DAH", "RING", "R2", "C2", "D1b")):
        s.line((240, y), (jx, y))
        s.text(300, y - 10, sig, 14, ACCENT, weight="bold")
        capacitor_down(s, 360, y, cref, "1 nF C0G")
        resistor(s, 500, y, rref, "1 k")
        s.text(640, y - 10, line, 14, ACCENT, weight="bold")
        tvs_down(s, 690, y, dpin, "")
    s.text(500, 445, "D1 = PESD5V0S2BT (dual, SOT-23)", 13, MUTED)

    s.text(30, 510, "Pressing a paddle or key shorts Tip or Ring to Sleeve. The app enables the GPIO pull-ups and reads", 13, MUTED)
    s.text(30, 528, "a low line as pressed. Straight keys and bugs use Tip and Sleeve only. Never connect the red 5 V wire.", 13, MUTED)
    s.save(path)


def plug(s, x, y, kind):
    """Draw a 3.5 mm plug pointing left at (x, y)."""
    s.rect(x, y - 9, 70, 18, fill="#e5e7eb", rx=3)
    s.rect(x - 34, y - 5, 34, 10, fill="#d1d5db", width=1.5)
    if kind == "stereo":
        s.line((x - 22, y - 5), (x - 22, y + 5), width=1.5)
        s.line((x - 12, y - 5), (x - 12, y + 5), width=1.5)
    else:
        s.line((x - 18, y - 5), (x - 18, y + 5), width=1.5)
    s.line((x + 70, y), (x + 120, y), width=4, color="#374151")


def wiring(path):
    s = Svg(1000, 600)
    s.text(30, 38, "Cardputer key adapter: wiring", 22, weight="bold")

    # CardputerZero
    s.rect(30, 90, 220, 150, fill="#f1f5f9", rx=14)
    s.text(140, 135, "CardputerZero", 18, anchor="middle", weight="bold")
    s.text(140, 160, "Grove port (HY2.0-4P)", 13, MUTED, anchor="middle")
    s.rect(230, 150, 30, 40, fill="#ffffff", rx=3)
    # Grove cable: wires land on the board in its pad order W, B, Y, R.
    grove = {"Y": ("#eab308", 0), "W": ("#d1d5db", 1), "R": ("#dc2626", 2), "B": ("#111827", 3)}
    board_order = [("W", "W  DAH"), ("B", "B  GND"), ("Y", "Y  DIT"), ("R", "R  5V, isolated")]
    bx, by = 440, 270
    for i, (key, _) in enumerate(board_order):
        c, gi = grove[key]
        s.line((260, 156 + gi * 9), (330 + gi * 8, 156 + gi * 9), (390 + i * 6, by + 30 + i * 22),
               (bx + 14, by + 30 + i * 22), color=c, width=5)
    s.text(140, 270, "Grove cable, one end cut off", 13, MUTED, anchor="middle")

    # Adapter board
    s.rect(bx, by, 190, 140, fill="#166534", color="#14532d", rx=10)
    s.text(bx + 95, by - 14, "Key adapter (22 x 28 mm)", 14, anchor="middle", weight="bold")
    for i, (_, label) in enumerate(board_order):
        s.circle(bx + 14, by + 30 + i * 22, 6, fill="#fbbf24", color="#92400e", width=1.5)
        s.text(bx + 28, by + 35 + i * 22, label, 12, "#ecfdf5")
    s.rect(bx + 120, by + 35, 60, 60, fill="#111827", rx=4)
    s.text(bx + 150, by + 70, "3.5 mm", 12, "#e5e7eb", anchor="middle")
    s.circle(bx + 190, by + 65, 9, fill="#374151")

    # Paddle
    s.text(700, 105, "Iambic paddle", 16, weight="bold")
    s.text(700, 125, "stereo plug: Tip = dit, Ring = dah", 13, MUTED)
    plug(s, 700, 160, "stereo")
    s.rect(830, 135, 140, 50, fill="#f8fafc", rx=8)
    s.text(900, 165, "paddle", 14, anchor="middle")

    s.text(700, 245, "Straight key or bug", 16, weight="bold")
    s.text(700, 265, "Tip and Sleeve (mono or stereo plug)", 13, MUTED)
    plug(s, 700, 300, "mono")
    s.rect(830, 275, 140, 50, fill="#f8fafc", rx=8)
    s.text(900, 305, "key / bug", 14, anchor="middle")

    s.text(700, 385, "Sideswiper (cootie)", 16, weight="bold")
    s.text(700, 405, "stereo plug, both contacts key", 13, MUTED)
    plug(s, 700, 440, "stereo")
    s.rect(830, 415, 140, 50, fill="#f8fafc", rx=8)
    s.text(900, 445, "sideswiper", 14, anchor="middle")

    s.line((640, 335), (665, 335), (665, 160), (662, 160), color=MUTED, width=1.5, dash="5,5")
    s.line((665, 300), (662, 300), color=MUTED, width=1.5, dash="5,5")
    s.line((665, 335), (665, 440), (662, 440), color=MUTED, width=1.5, dash="5,5")

    notes = [
        "Settings > Keyer mode: Iambic A/B or Ultimatic for a paddle, Straight for a key, bug or sideswiper.",
        "Dits and dahs swapped? Turn on Settings > Swap paddles instead of rewiring.",
        "A mono plug grounds the Ring: after a 2 s tone the app ignores the stuck contact and the key works.",
        "The red 5 V wire is soldered to its own isolated pad. It must never reach the key or a GPIO.",
    ]
    for i, n in enumerate(notes):
        s.text(30, 500 + i * 22, "• " + n, 14)
    s.save(path)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    schematic(os.path.join(out, "schematic.svg"))
    wiring(os.path.join(out, "wiring.svg"))


if __name__ == "__main__":
    main()
