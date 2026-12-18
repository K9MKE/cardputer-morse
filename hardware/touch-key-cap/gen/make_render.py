#!/usr/bin/env python3
"""A 3D picture of the assembled boards without the case: the main board with
its parts, and the two touch pad boards plugged into their sockets.

Writes images/assembly.scad (simple solid models placed from the KiCad board)
and renders it with OpenSCAD to images/boards-assembled-*.png.
"""
import math
import os
import subprocess
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(__file__))
import design as D  # noqa: E402

HERE = os.path.join(os.path.dirname(__file__), "..")
IMG = os.path.join(HERE, "images")
B = pcbnew.LoadBoard(os.path.join(HERE, "main", "touch-key-cap.kicad_pcb"))
Z0 = D.HEADER_GAP               # main board underside
Z1 = D.HEADER_GAP + D.MAIN_T    # main board top
out = []
mm = lambda v: v / 1e6  # noqa: E731

SOLDER = "[0.78,0.78,0.80]"
MASK = "[0.05,0.38,0.18]"
BLACK = "[0.10,0.10,0.11]"
PIN = "[0.85,0.72,0.35]"


def box(c, x0, y0, z0, x1, y1, z1, rot=None):
    t = f"translate([{x0:.3f},{y0:.3f},{z0:.3f}]) cube([{x1-x0:.3f},{y1-y0:.3f},{z1-z0:.3f}]);"
    out.append(f"color({c}) {t}")


def cbox(c, cx, cy, w, h, z0, z1, rot=0):
    out.append(f"color({c}) translate([{cx:.3f},{cy:.3f},{z0:.3f}]) rotate([0,0,{-rot:.1f}]) "
               f"translate([{-w/2:.3f},{-h/2:.3f},0]) cube([{w:.3f},{h:.3f},{z1-z0:.3f}]);")


# --- board with holes
x0, y0, x1, y1 = (D.BOARD[k] for k in ("x0", "y0", "x1", "y1"))
holes = "".join(f"translate([{hx},{hy},-1]) cylinder(d=2.2,h=10,$fn=24);" for hx, hy in D.HOLES)
pth = []
for f in B.GetFootprints():
    for p in f.Pads():
        if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH:
            q = p.GetPosition()
            pth.append((mm(q.x), mm(q.y), mm(p.GetDrillSize().x), mm(p.GetSize().x), f.GetReference()))
holes += "".join(f"translate([{x:.3f},{y:.3f},-1]) cylinder(d={d:.2f},h=10,$fn=16);" for x, y, d, _, _ in pth)
out.append(f"color({MASK}) difference() {{ translate([{x0},{y0},{Z0}]) cube([{x1-x0},{y1-y0},{D.MAIN_T}]); {holes} }}")

# --- copper pads (HASL)
for f in B.GetFootprints():
    for p in f.Pads():
        q, s = p.GetPosition(), p.GetSize()
        x, y, w, h = mm(q.x), mm(q.y), mm(s.x), mm(s.y)
        rot = p.GetOrientationDegrees()
        if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH:
            d = mm(p.GetDrillSize().x)
            for z in (Z0 - 0.04, Z1):
                out.append(f"color({SOLDER}) translate([{x:.3f},{y:.3f},{z:.3f}]) difference() {{ "
                           f"cylinder(d={max(w, h):.2f},h=0.04,$fn=24); translate([0,0,-1]) cylinder(d={d:.2f},h=3,$fn=16); }}")
        elif p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD:
            z = Z1 if p.IsOnLayer(pcbnew.F_Cu) else Z0 - 0.04
            cbox(SOLDER, x, y, w, h, z, z + 0.04, rot)

# --- parts
for f in B.GetFootprints():
    ref = f.GetReference()
    q = f.GetPosition()
    x, y, rot = mm(q.x), mm(q.y), f.GetOrientationDegrees()
    name = str(f.GetFPID().GetLibItemName())
    if ref in D.P and D.P[ref]["dnp"]:
        continue
    if "0603" in name and ref.startswith(("R", "C")):
        col = "[0.15,0.15,0.15]" if ref[0] == "R" else "[0.72,0.58,0.40]"
        cbox(col, x, y, 1.0, 0.8, Z1 + 0.04, Z1 + 0.5, rot)
        for s in (-1, 1):
            dx, dy = s * 0.65 * math.cos(math.radians(-rot)), s * 0.65 * math.sin(math.radians(-rot))
            cbox(SOLDER, x + dx, y + dy, 0.3, 0.82, Z1 + 0.04, Z1 + 0.5, rot)
    elif ref == "D1":
        cbox("[0.9,0.95,0.9]", x, y, 1.6, 0.8, Z1 + 0.04, Z1 + 0.6, rot)
        cbox("[0.2,0.9,0.3,0.8]", x, y, 1.0, 0.7, Z1 + 0.6, Z1 + 0.7, rot)
    elif ref == "U1":
        cbox(BLACK, x, y, 7.0, 7.0, Z1 + 0.1, Z1 + 1.5, rot)
        out.append(f"color([0.3,0.3,0.32]) translate([{x - 2.5:.3f},{y - 2.5:.3f},{Z1 + 1.5}]) cylinder(d=0.8,h=0.02,$fn=16);")
        for p in f.Pads():
            pq, ps = p.GetPosition(), p.GetSize()
            cbox("[0.8,0.8,0.82]", mm(pq.x), mm(pq.y), mm(ps.x) * 0.9, mm(ps.y) * 0.6, Z1 + 0.04, Z1 + 0.25, p.GetOrientationDegrees())
    elif ref in ("U2", "U3"):
        w, h = (2.9, 1.3) if ref == "U2" else (2.9, 1.6)
        cbox(BLACK, x, y, w, h, Z1 + 0.1, Z1 + 1.1, rot)
        for p in f.Pads():
            pq = p.GetPosition()
            cbox("[0.8,0.8,0.82]", mm(pq.x), mm(pq.y), 0.4, 0.9, Z1 + 0.04, Z1 + 0.3, rot)
    elif ref == "J2":
        # SJ1-3525N: body back to x = 14, nose at the board's left end
        box(BLACK, 1.6, y - 3.0, Z1, 14.0, y + 3.0, Z1 + 5.5)
        out.append(f"color({BLACK}) translate([0,{y},{Z1 + 3.0}]) rotate([0,90,0]) difference() {{ "
                   f"cylinder(d=5.0,h=1.7,$fn=40); translate([0,0,-1]) cylinder(d=3.6,h=4,$fn=32); }}")
        out.append(f"color([0.2,0.2,0.2]) translate([1.5,{y},{Z1 + 3.0}]) rotate([0,90,0]) cylinder(d=3.6,h=0.2,$fn=32);")
    elif ref in ("J4", "J5"):
        pins = sorted((mm(p.GetPosition().x), mm(p.GetPosition().y)) for p in f.Pads())
        py = pins[0][1]
        sgn = 1 if ref == "J4" else -1          # J4 opens to the screen side, J5 to the back
        xa, xb = pins[0][0] - 1.27, pins[-1][0] + 1.27
        ya, yb = sorted((py + sgn * 1.52, py + sgn * D.SOCKET_DEPTH))
        box(BLACK, xa, ya, Z1, xb, yb, Z1 + 2.54)
        for px, _ in pins:
            face = py + sgn * D.SOCKET_DEPTH
            box("[0.03,0.03,0.03]", px - 0.5, face - (0.3 if sgn > 0 else 0), Z1 + 0.77,
                px + 0.5, face + (0.3 if sgn < 0 else 0) - (0 if sgn < 0 else 0) + (0.01 if sgn > 0 else 0), Z1 + 1.77)
            # bent leads: along the board, then down through it
            box(PIN, px - 0.32, min(py, py + sgn * 1.52), Z1 + 0.95, px + 0.32, max(py, py + sgn * 1.52), Z1 + 1.59)
            box(PIN, px - 0.32, py - 0.32, Z0 - 1.0, px + 0.32, py + 0.32, Z1 + 1.59)
    elif ref == "J1":
        pins = [(mm(p.GetPosition().x), mm(p.GetPosition().y)) for p in f.Pads()]
        xs, ys = [p[0] for p in pins], [p[1] for p in pins]
        box(BLACK, min(xs) - 1.27, min(ys) - 1.27, Z0 - 2.5, max(xs) + 1.27, max(ys) + 1.27, Z0)
        for px, py in pins:
            box(PIN, px - 0.32, py - 0.32, Z0 - 2.5 - 6.0, px + 0.32, py + 0.32, Z1 + 1.0)

# through-hole joints on the underside (jack)
for x, y, d, w, ref in pth:
    if ref == "J2":
        out.append(f"color({SOLDER}) translate([{x:.3f},{y:.3f},{Z0 - 0.8}]) cylinder(d1=0.8,d2={w:.2f},h=0.8,$fn=16);")

# --- touch pad boards, standing against the walls, plugged into the sockets
pin_z = Z1 + D.SOCKET_HOLE_Z
for inner, sgn, hx, var in ((D.WALL + D.PAD_T, 1, D.BACK_SOCKET_X, "ob"),
                             (D.DEV_T - D.WALL - D.PAD_T, -1, D.FRONT_SOCKET_X, "of")):
    out.append(f"if ({var}_show) translate([0,{-sgn}*{var},{var}_up]) {{")
    outer = inner - sgn * D.PAD_T
    ya, yb = sorted((inner, outer))
    box(MASK, D.PAD_BOARD_X0, ya, D.PAD_BOTTOM_Z, D.PAD_BOARD_X1, yb, D.PAD_TOP_Z)
    # electrode on the outer face, under the mask
    eo = outer - sgn * 0.03
    box("[0.10,0.48,0.24]", D.PAD_BOARD_X0 + 1.0, min(outer, eo), D.PAD_BOTTOM_Z + 1.0,
        D.PAD_BOARD_X1 - 1.0, max(outer, eo), D.PAD_TOP_Z - 1.0)
    # the plug: plastic on the inner face, pins into the socket
    ys = sorted((inner, inner + sgn * D.PLUG_BODY))
    box(BLACK, hx - 3.81, ys[0], pin_z - 1.27, hx + 3.81, ys[1], pin_z + 1.27)
    for k in (-1, 0, 1):
        px = hx + 2.54 * k
        ys = sorted((inner, inner + sgn * (D.PLUG_BODY + D.SOCKET_GAP + 5.8)))
        box(PIN, px - 0.32, ys[0], pin_z - 0.32, px + 0.32, ys[1], pin_z + 0.32)
    out.append("}")

scad = os.path.join(IMG, "assembly.scad")
with open(scad, "w") as f:
    f.write("// Generated by gen/make_render.py. The boards only, no case.\n")
    f.write("// ob/of: how far the back/front touch pad board is pulled out; _up lifts it\n")
    f.write("ob = 0; of = 0; ob_up = 0; of_up = 0; ob_show = true; of_show = true;\n")
    f.write(f"translate([0,{D.DEV_T},0]) mirror([0,1,0]) {{\n")   # true-handed, as the case does
    f.write("\n".join(out))
    f.write("\n}\n")

views = {
    "front": "125,-95,75,42,12,4",     # from the screen side, above
    "back": "-40,120,70,42,12,4",      # from the back, above, jack end
}
for name, cam in views.items():
    png = os.path.join(IMG, f"boards-assembled-{name}.png")
    subprocess.run(["xvfb-run", "-a", "openscad", "-o", png, "--imgsize=4000,2500", "--camera=" + cam,
                    "--projection=p", "--colorscheme=Tomorrow", "--autocenter", "--viewall", scad],
                   check=True, capture_output=True)
    # trim the empty background, keeping a margin
    from PIL import Image, ImageChops
    im = Image.open(png).convert("RGB")
    bg = Image.new("RGB", im.size, im.getpixel((0, 0)))
    l, t, r, b = ImageChops.difference(im, bg).getbbox()
    m = 60
    im.crop((max(l - m, 0), max(t - m, 0), min(r + m, im.width), min(b + m, im.height))).save(png)
    print(png)

# --- assembly animation: each touch pad board slides straight into its socket
if "--anim" in sys.argv:
    from PIL import Image
    frames, tmp = [], "/tmp/anim"
    os.makedirs(tmp, exist_ok=True)

    def ease(t):
        t = min(max(t, 0.0), 1.0)
        return t * t * (3 - 2 * t)

    def pose(t):
        """t from 0 to 1 over one board's move: slide straight in, plug into socket."""
        return 16.0 * (1 - ease(t)), 0.0

    n = 28
    out_, home = pose(0), (0.0, 0.0)
    seq = [(out_, out_)] * 6 + [(pose(i / n), out_) for i in range(n + 1)] + [(home, out_)] * 4 \
        + [(home, pose(i / n)) for i in range(n + 1)] + [(home, home)] * 14
    cam = "118,-92,80,46,12,4"
    for k, ((ob, obu), (of, ofu)) in enumerate(seq):
        show_front = k >= 6 + n + 1 + 4      # the front board appears for its own move
        png = f"{tmp}/f{k:03d}.png"
        subprocess.run(["xvfb-run", "-a", "openscad", "-o", png, "--imgsize=1600,1000", "--camera=" + cam,
                        "--projection=p", "--colorscheme=Tomorrow",
                        "-D", f"ob={ob:.3f}", "-D", f"ob_up={obu:.3f}",
                        "-D", f"of={of:.3f}", "-D", f"of_up={ofu:.3f}",
                        "-D", f"of_show={'true' if show_front else 'false'}", scad],
                       check=True, capture_output=True)
        frames.append(Image.open(png).convert("RGB"))
    # one crop for every frame: the union of what moves
    from PIL import ImageChops
    bg = Image.new("RGB", frames[0].size, frames[0].getpixel((0, 0)))
    boxes = [ImageChops.difference(f, bg).getbbox() for f in frames]
    l = min(b[0] for b in boxes) - 30; t = min(b[1] for b in boxes) - 30
    r = max(b[2] for b in boxes) + 30; bt = max(b[3] for b in boxes) + 30
    frames = [f.crop((max(l, 0), max(t, 0), min(r, f.width), min(bt, f.height))) for f in frames]
    w = 1000
    frames = [f.resize((w, round(f.height * w / f.width)), Image.LANCZOS) for f in frames]
    pal = [f.quantize(colors=128, method=Image.MEDIANCUT) for f in frames]
    gif = os.path.join(IMG, "touch-pads-assembly.gif")
    pal[0].save(gif, save_all=True, append_images=pal[1:], duration=60, loop=0)
    print(gif, len(frames))
