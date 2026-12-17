#!/usr/bin/env python3
"""Write main/touch-key-cap.kicad_sch from design.py.

Every pin gets a net label (or a power symbol, or a no-connect flag), so
the drawing is generated from the same netlist as the board.
"""
import os
import re
import sys
import uuid

sys.path.insert(0, os.path.dirname(__file__))
import design as D  # noqa: E402

SYMDIR = "/usr/share/kicad/symbols"
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "main", "touch-key-cap.kicad_sch")
ROOT = str(uuid.uuid5(uuid.NAMESPACE_URL, "touch-key-cap-root"))
_n = [0]


def uid():
    _n[0] += 1
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "tkc-%d" % _n[0]))


def block(text, start):
    d = 0
    for j in range(start, len(text)):
        if text[j] == "(":
            d += 1
        elif text[j] == ")":
            d -= 1
            if d == 0:
                return text[start:j + 1]
    raise ValueError


_cache = {}


def lib_symbol(lib_id):
    """Flattened symbol text named lib_id, plus its pins {num: (x, y, angle)}."""
    if lib_id in _cache:
        return _cache[lib_id]
    lib, name = lib_id.split(":")
    text = open(os.path.join(SYMDIR, lib + ".kicad_sym")).read()
    i = text.find('(symbol "%s"' % name)
    blk = block(text, i)
    m = re.search(r'\(extends "([^"]+)"\)', blk)
    if m:
        base = block(text, text.find('(symbol "%s"' % m.group(1)))
        # take the base drawing, the derived properties
        props = re.findall(r'\(property "[^"]+".*?\n    \)', blk, re.S)
        body = base.replace('(symbol "%s"' % m.group(1), '(symbol "%s"' % name, 1)
        body = body.replace('"%s_' % m.group(1), '"%s_' % name)
        for p in props:
            key = re.match(r'\(property "([^"]+)"', p).group(1)
            body = re.sub(r'\(property "%s".*?\n    \)' % re.escape(key), lambda _: p, body, count=1, flags=re.S)
        blk = body
    blk = blk.replace('(symbol "%s"' % name, '(symbol "%s"' % lib_id, 1)
    pins = {}
    for pm in re.finditer(r'\(pin (\w+) \w+ \(at ([-\d.]+) ([-\d.]+) (\d+)\).*?\(number "([^"]*)"', blk, re.S):
        pins[pm.group(5)] = (float(pm.group(2)), float(pm.group(3)), int(pm.group(4)), pm.group(1))
    _cache[lib_id] = (blk, pins)
    return _cache[lib_id]


# Where each part is drawn (sheet mm), grouped by function
SCH = {
    "U1": (190.5, 132.08),
    "C1": (139.7, 63.5), "C2": (149.86, 63.5), "C3": (160.02, 63.5), "C4": (165.1, 182.88), "R1": (243.84, 203.2),
    "R2": (261.62, 101.6), "C5": (276.86, 101.6), "R3": (261.62, 152.4), "C6": (276.86, 152.4),
    "D1": (261.62, 190.5), "R4": (261.62, 177.8),
    "U2": (68.58, 45.72), "C7": (48.26, 53.34), "C8": (88.9, 53.34),
    "J1": (68.58, 228.6), "R5": (101.6, 215.9), "R6": (101.6, 223.52), "R7": (101.6, 231.14),
    "JP1": (106.68, 243.84), "JP2": (106.68, 254.0),
    "J2": (38.1, 132.08), "U3": (68.58, 167.64), "C9": (53.34, 106.68), "C10": (63.5, 106.68), "C11": (73.66, 106.68),
    "R8": (101.6, 119.38), "R9": (101.6, 127.0), "R10": (101.6, 134.62), "R11": (101.6, 142.24), "R12": (101.6, 149.86),
    "J4": (340.36, 101.6), "J5": (340.36, 152.4),
    "J3": (340.36, 213.36), "TP1": (340.36, 236.22),
}
ROT = {"R5": 90, "R6": 90, "R7": 90, "R8": 90, "R9": 90, "R10": 90, "R11": 90, "R12": 90,
       "R2": 90, "R3": 90, "JP1": 0, "JP2": 0}

POWER = {"GND": "power:GND", "+3V3": "power:+3V3", "+5V": "power:+5V"}

NOTES = [
    ((20, 36), "Touch key cap v1: STM32F042 key controller for the CardputerZero EXT header. "
               "Touch pads, the key jack and plug detect all go through the MCU, which drives "
               "G26 (dit) and G23 (dah) open-drain like a paddle, and G22 low when a key is plugged in. "
               "I2C (G2/G3, address 0x5B) is for settings and status."),
    ((20, 90), "Key jack: tip, ring and sleeve each have their own MCU pin, so any of them can be the common. "
               "TN and RN are the jack's normally-closed switches, used for plug detect."),
    ((20, 205), "Header J1 is on the underside and plugs into the device. 5V OUT feeds the LDO. "
                "Cut JP1/JP2 to take the MCU off the device's I2C bus."),
    ((230, 85), "Touch: TSC charge-transfer. Series 10k next to the MCU (AN5105). "
                "Front pad (dit) on group 4, back pad (dah) on group 2."),
    ((300, 195), "SWD pads for flashing. Short BOOT0 to 3V3 at reset for the ROM bootloader."),
]


def fmt(v):
    return ("%.4f" % v).rstrip("0").rstrip(".")


def main():
    out = []
    used = sorted({p["sym"] for p in D.P.values()} | set(POWER.values()))
    libs = "\n".join(lib_symbol(s)[0] for s in used)
    items = []
    pwr_n = [0]

    def power(net, x, y):
        pwr_n[0] += 1
        ref = "#PWR%02d" % pwr_n[0]
        rot = 0 if net != "GND" else 0
        items.append(
            '(symbol (lib_id "%s") (at %s %s %d) (unit 1) (in_bom yes) (on_board yes) (dnp no) (uuid %s)\n'
            '  (property "Reference" "%s" (at %s %s 0) (effects (font (size 1.27 1.27)) hide))\n'
            '  (property "Value" "%s" (at %s %s 0) (effects (font (size 1.27 1.27))))\n'
            '  (property "Footprint" "" (at %s %s 0) (effects (font (size 1.27 1.27)) hide))\n'
            '  (pin "1" (uuid %s))\n'
            '  (instances (project "touch-key-cap" (path "/%s" (reference "%s") (unit 1)))))'
            % (POWER[net], fmt(x), fmt(y), rot, uid(), ref, fmt(x), fmt(y + 3), net, fmt(x),
               fmt(y + (5 if net == "GND" else -4)), fmt(x), fmt(y), uid(), ROOT, ref))

    for ref, p in D.P.items():
        X, Y = SCH[ref]
        rot = ROT.get(ref, 0)
        blk, pins = lib_symbol(p["sym"])
        fpid = p["fp"]
        if rot == 90:
            props = [("Reference", ref, X, Y - 2.54), ("Value", p["value"], X, Y + 2.54)]
        else:
            props = [("Reference", ref, X + 2.54, Y - 3.81), ("Value", p["value"], X + 2.54, Y + 3.81)]
        props += [
("Footprint", fpid, X, Y), ("Datasheet", "", X, Y), ("LCSC", p["lcsc"], X, Y)]
        ptxt = ""
        for k, v, px, py in props:
            hide = " hide" if k in ("Footprint", "Datasheet", "LCSC") else ""
            ptxt += '  (property "%s" "%s" (at %s %s %d) (effects (font (size 1.27 1.27))%s))\n' % (k, v, fmt(px), fmt(py), rot, hide)
        pin_txt = "".join('  (pin "%s" (uuid %s))\n' % (n, uid()) for n in pins)
        items.append('(symbol (lib_id "%s") (at %s %s %d) (unit 1) (in_bom %s) (on_board yes) (dnp %s) (uuid %s)\n%s%s'
                     '  (instances (project "touch-key-cap" (path "/%s" (reference "%s") (unit 1)))))'
                     % (p["sym"], fmt(X), fmt(Y), rot, "no" if p["dnp"] else "yes", "yes" if p["dnp"] else "no",
                        uid(), ptxt, pin_txt, ROOT, ref))
        for num, (px, py, ang, etype) in pins.items():
            # rotate the pin offset (library y up) into sheet coordinates (y down)
            import math
            a = math.radians(rot)
            rx = px * math.cos(a) - py * math.sin(a)
            ry = px * math.sin(a) + py * math.cos(a)
            x, y = X + rx, Y - ry
            pang = (ang + rot) % 360
            lab_ang = {0: 180, 180: 0, 90: 270, 270: 90}[pang]
            net = p["pins"].get(num)
            if net is None:
                items.append('(no_connect (at %s %s) (uuid %s))' % (fmt(x), fmt(y), uid()))
            elif net in POWER:
                power(net, x, y)
            else:
                just = "left" if lab_ang in (0, 90) else "right"
                items.append('(label "%s" (at %s %s %d) (fields_autoplaced) (effects (font (size 1.27 1.27)) (justify %s bottom)) (uuid %s))'
                             % (net, fmt(x), fmt(y), lab_ang, just, uid()))
    import textwrap
    for (x, y), t in NOTES:
        t = "\\n".join(textwrap.wrap(t, 90 if x < 200 else 60))
        items.append('(text "%s" (at %s %s 0) (effects (font (size 1.8 1.8)) (justify left bottom)) (uuid %s))'
                     % (t, x, y, uid()))

    out.append('(kicad_sch (version 20230121) (generator eeschema)\n  (uuid %s)\n  (paper "A3")\n'
               '  (title_block (title "Cardputer Morse touch key cap") (date "2026-12-17") (rev "1")\n'
               '    (comment 1 "Generated by hardware/touch-key-cap/gen/make_sch.py from design.py"))\n' % ROOT)
    out.append("  (lib_symbols\n" + libs + "\n  )\n")
    out.extend("  " + i + "\n" for i in items)
    out.append('  (sheet_instances (path "/" (page "1")))\n)\n')
    open(OUT, "w").write("".join(out))


if __name__ == "__main__":
    main()
