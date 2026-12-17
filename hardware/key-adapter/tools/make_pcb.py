#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate the key adapter PCB (KiCad 7) from scratch.

    python3 make_pcb.py ../pcb/key-adapter.kicad_pcb

Needs KiCad 7's pcbnew module and the stock footprint libraries
(Ubuntu/Debian: apt install kicad kicad-footprints). Everything about the
board lives in this file, so a change here plus a rerun rebuilds the board,
the DRC report and the fabrication files (see make_fab.sh).

Coordinates are in mm, origin at the board's top-left corner, y down.
The 3.5 mm jack faces down (bottom edge); the Grove pigtail leaves the
top edge.
"""
import sys

import pcbnew
from pcbnew import FromMM, VECTOR2I

FP_LIB = "/usr/share/kicad/footprints"

W, H = 22.0, 28.0          # board size
JACK = (11.0, H - 3.65)    # SJ1-3523N origin; its "PCB edge" line is +3.65
WIRE_Y = 6.5               # row of pigtail solder pads
TIE_Y = 2.6                # zip-tie slots for strain relief

# Pigtail pads, left to right: (label, net, x)
WIRES = [("W", "DAH", 7.25), ("B", "GND", 9.75), ("Y", "DIT", 12.25), ("R", "5V_NC", 14.75)]

board = pcbnew.BOARD()
board.SetCopperLayerCount(2)
ds = board.GetDesignSettings()
ds.SetCopperLayerCount(2)
ds.m_TrackMinWidth = FromMM(0.2)
ds.m_MinClearance = FromMM(0.2)
ds.m_ViasMinSize = FromMM(0.6)
ds.m_MinThroughDrill = FromMM(0.3)
ds.m_CopperEdgeClearance = FromMM(0.4)

nets = {}
for name in ["GND", "DIT", "DAH", "TIP", "RING", "5V_NC"]:
    n = pcbnew.NETINFO_ITEM(board, name)
    board.Add(n)
    nets[name] = n


def mm(x, y):
    return VECTOR2I(FromMM(x), FromMM(y))


def load(lib, name, ref, value, x, y, rot=0.0):
    fp = pcbnew.FootprintLoad(f"{FP_LIB}/{lib}.pretty", name)
    fp.SetReference(ref)
    fp.SetValue(value)
    fp.SetPosition(mm(x, y))
    fp.SetOrientationDegrees(rot)
    board.Add(fp)
    return fp


def pad(fp, num):
    for p in fp.Pads():
        if p.GetNumber() == num:
            return p
    raise KeyError(f"{fp.GetReference()} pad {num}")


def setnet(fp, num, net):
    pad(fp, num).SetNet(nets[net])


def pos(fp, num):
    p = pad(fp, num).GetPosition()
    return (pcbnew.ToMM(p.x), pcbnew.ToMM(p.y))


def track(points, net, width=0.4, layer=pcbnew.F_Cu):
    for a, b in zip(points, points[1:]):
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(mm(*a))
        t.SetEnd(mm(*b))
        t.SetWidth(FromMM(width))
        t.SetLayer(layer)
        t.SetNet(nets[net])
        board.Add(t)


def via(x, y, net):
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(mm(x, y))
    v.SetWidth(FromMM(0.7))
    v.SetDrill(FromMM(0.35))
    v.SetNet(nets[net])
    board.Add(v)


def text(s, x, y, size=0.8, layer=pcbnew.F_SilkS, rot=0):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(s)
    t.SetPosition(mm(x, y))
    t.SetLayer(layer)
    t.SetTextSize(VECTOR2I(FromMM(size), FromMM(size)))
    t.SetTextThickness(FromMM(size * 0.15))
    t.SetTextAngleDegrees(rot)
    if layer == pcbnew.B_SilkS:
        t.SetMirrored(True)
    board.Add(t)


# ---- outline (rounded rectangle) -------------------------------------------
R = 1.5
def edge_line(a, b):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(mm(*a)); s.SetEnd(mm(*b))
    s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.1))
    board.Add(s)

def edge_arc(center, start, angle):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_ARC)
    s.SetCenter(mm(*center)); s.SetStart(mm(*start))
    s.SetArcAngleAndEnd(pcbnew.EDA_ANGLE(angle, pcbnew.DEGREES_T), True)
    s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.1))
    board.Add(s)

edge_line((R, 0), (W - R, 0))
edge_line((W, R), (W, H - R))
edge_line((W - R, H), (R, H))
edge_line((0, H - R), (0, R))
edge_arc((W - R, R), (W - R, 0), 90)
edge_arc((W - R, H - R), (W, H - R), 90)
edge_arc((R, H - R), (R, H), 90)
edge_arc((R, R), (0, R), 90)

# ---- parts -------------------------------------------------------------------
j1 = load("Connector_Audio", "Jack_3.5mm_CUI_SJ1-3523N_Horizontal", "J1", "SJ1-3523N", *JACK)
# The library jack draws its own Edge.Cuts marks and nose silk past the
# board edge; move both to a drawing layer, the outline below is the real one.
for item in list(j1.GraphicalItems()):
    bb = item.GetBoundingBox()
    if item.GetLayer() == pcbnew.Edge_Cuts or (
            item.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS) and pcbnew.ToMM(bb.GetBottom()) > H - 0.2):
        item.SetLayer(pcbnew.Dwgs_User)
setnet(j1, "T", "TIP"); setnet(j1, "R", "RING"); setnet(j1, "S", "GND")

# Pigtail pads and zip-tie slots, as one footprint so they move together.
j2 = pcbnew.FOOTPRINT(board)
j2.SetReference("J2"); j2.SetValue("Grove pigtail")
j2.SetPosition(mm(0, 0))
board.Add(j2)
for i, (label, net, x) in enumerate(WIRES, start=1):
    p = pcbnew.PAD(j2)
    p.SetNumber(str(i))
    p.SetAttribute(pcbnew.PAD_ATTRIB_PTH)
    p.SetShape(pcbnew.PAD_SHAPE_RECT if i == 1 else pcbnew.PAD_SHAPE_CIRCLE)
    p.SetSize(VECTOR2I(FromMM(1.9), FromMM(1.9)))
    p.SetDrillSize(VECTOR2I(FromMM(1.0), FromMM(1.0)))
    p.SetLayerSet(pcbnew.PAD.PTHMask())
    p.SetNet(nets[net])
    j2.Add(p)
    p.SetPos0(mm(x, WIRE_Y)); p.SetPosition(mm(x, WIRE_Y))
for x in (5.0, 17.0):
    p = pcbnew.PAD(j2)
    p.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
    p.SetShape(pcbnew.PAD_SHAPE_OVAL)
    p.SetSize(VECTOR2I(FromMM(1.4), FromMM(3.0)))
    p.SetDrillShape(pcbnew.PAD_DRILL_SHAPE_OBLONG)
    p.SetDrillSize(VECTOR2I(FromMM(1.4), FromMM(3.0)))
    p.SetLayerSet(pcbnew.PAD.UnplatedHoleMask())
    j2.Add(p)
    p.SetPos0(mm(x, TIE_Y + 0.6)); p.SetPosition(mm(x, TIE_Y + 0.6))
j2.SetAttributes(pcbnew.FP_THROUGH_HOLE | pcbnew.FP_EXCLUDE_FROM_POS_FILES | pcbnew.FP_EXCLUDE_FROM_BOM)
j2.Reference().SetVisible(False)
j2.Value().SetVisible(False)

# Series resistors (vertical), filter caps, dual TVS.
r1 = load("Resistor_SMD", "R_0805_2012Metric", "R1", "1k", 16.0, 13.0, 90)
r2 = load("Resistor_SMD", "R_0805_2012Metric", "R2", "1k", 6.0, 13.0, 90)
c1 = load("Capacitor_SMD", "C_0805_2012Metric", "C1", "1nF C0G", 17.5, 9.2, 0)
c2 = load("Capacitor_SMD", "C_0805_2012Metric", "C2", "1nF C0G", 4.5, 9.2, 180)
d1 = load("Package_TO_SOT_SMD", "SOT-23", "D1", "PESD5V0S2BT", 11.0, 13.6, 90)

# R pads: "1" is at the jack side after rotation? Decide by position.
def low_high(fp):
    a, b = pos(fp, "1"), pos(fp, "2")
    return ("1", "2") if a[1] > b[1] else ("2", "1")   # (jack side, Grove side)

r1_j, r1_g = low_high(r1)
r2_j, r2_g = low_high(r2)
setnet(r1, r1_j, "TIP"); setnet(r1, r1_g, "DIT")
setnet(r2, r2_j, "RING"); setnet(r2, r2_g, "DAH")
# Caps: pad nearer the middle of the board is the signal side.
def inner_outer(fp):
    a, b = pos(fp, "1"), pos(fp, "2")
    return ("1", "2") if abs(a[0] - W / 2) < abs(b[0] - W / 2) else ("2", "1")
c1_s, c1_g = inner_outer(c1)
c2_s, c2_g = inner_outer(c2)
setnet(c1, c1_s, "DIT"); setnet(c1, c1_g, "GND")
setnet(c2, c2_s, "DAH"); setnet(c2, c2_g, "GND")
# TVS: pins 1 and 2 are the two lines, pin 3 the common.
d1_tip, d1_ring = ("1", "2") if pos(d1, "1")[0] > pos(d1, "2")[0] else ("2", "1")
setnet(d1, d1_tip, "TIP"); setnet(d1, d1_ring, "RING"); setnet(d1, "3", "GND")

for fp in (j1, r1, r2, c1, c2, d1):
    fp.Value().SetVisible(False)
    fp.Reference().SetVisible(False)

# ---- routing -----------------------------------------------------------------
T, Rg = pos(j1, "T"), pos(j1, "R")
r1j, r1g = pos(r1, r1_j), pos(r1, r1_g)
r2j, r2g = pos(r2, r2_j), pos(r2, r2_g)
dt, dr = pos(d1, d1_tip), pos(d1, d1_ring)
c1s, c2s = pos(c1, c1_s), pos(c2, c2_s)
wx = {label: x for label, _, x in WIRES}

# Tip: jack -> TVS -> R1.  Ring: jack -> TVS -> R2.
track([T, (T[0], r1j[1])], "TIP"); track([(T[0], r1j[1]), r1j], "TIP")
track([(T[0], dt[1]), dt], "TIP")
track([Rg, (Rg[0], r2j[1])], "RING"); track([(Rg[0], r2j[1]), r2j], "RING")
track([(Rg[0], dr[1]), dr], "RING")
# R1 -> C1 -> Y pad.  R2 -> C2 -> W pad.
track([r1g, (r1g[0], c1s[1]), c1s], "DIT")
track([(r1g[0], c1s[1]), (wx["Y"] + 1.2, c1s[1]), (wx["Y"], c1s[1] - 1.2), (wx["Y"], WIRE_Y)], "DIT")
track([r2g, (r2g[0], c2s[1]), c2s], "DAH")
track([(r2g[0], c2s[1]), (wx["W"], c2s[1]), (wx["W"], WIRE_Y)], "DAH")

# Stitching vias so the top-side ground islands reach the bottom pour.
for x, y in [(11.0, 10.2), (19.5, 11.0), (2.5, 11.0), (19.5, 17.0), (2.5, 17.0),
             (pos(c1, c1_g)[0] + 1.3, pos(c1, c1_g)[1]), (pos(c2, c2_g)[0] - 1.3, pos(c2, c2_g)[1])]:
    via(x, y, "GND")

# ---- ground pours, both layers -------------------------------------------------
for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer)
    z.SetNet(nets["GND"])
    z.SetLocalClearance(FromMM(0.3))
    z.SetMinThickness(FromMM(0.25))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetThermalReliefGap(FromMM(0.3))
    z.SetThermalReliefSpokeWidth(FromMM(0.4))
    o = z.Outline()
    o.NewOutline()
    for x, y in [(0, 0), (W, 0), (W, H), (0, H)]:
        o.Append(FromMM(x), FromMM(y))
    board.Add(z)

# ---- silkscreen ------------------------------------------------------------------
for label, _, x in WIRES:
    text(label, x, WIRE_Y - 2.0, 1.0)
text("5V NOT CONNECTED", 11.0, WIRE_Y + 2.6, 0.8, pcbnew.B_SilkS)
text("DIT", 19.6, 14.0, 0.8, rot=90)
text("DAH", 2.4, 14.0, 0.8, rot=90)
text("CARDPUTER", 11.0, 2.3, 0.8, pcbnew.B_SilkS)
text("KEY ADAPTER", 11.0, 3.4, 0.8, pcbnew.B_SilkS)
text("T=DIT R=DAH S=GND", 11.0, 11.2, 0.8, pcbnew.B_SilkS)
text("v1.0", 11.0, 12.6, 0.8, pcbnew.B_SilkS)

out = sys.argv[1] if len(sys.argv) > 1 else "key-adapter.kicad_pcb"
board.Save(out)
# Fill the pours on a freshly loaded copy: filling a board built in memory
# crashes KiCad 7, a loaded one is fine.
board = pcbnew.LoadBoard(out)
board.BuildConnectivity()
pcbnew.ZONE_FILLER(board).Fill(board.Zones())
board.Save(out)
print("wrote", out)
