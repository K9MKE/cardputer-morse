#!/usr/bin/env python3
"""Touch pad board: one design, fitted twice (front wall and back wall).

PCB frame: X along the board, Y down from its top edge. F.Cu is the inner
face (the side with the plug), B.Cu is the outer face (the electrode).
Seen from the plug side, the plug sits PAD_HDR_FROM_END from the left end.
(Back board, seen from inside: its left end is the jack end. Front board,
seen from inside: its left end is the far end. Both match the sockets.)
"""
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(__file__))
import design as D  # noqa: E402
from make_pcb import load_fp, vec, MM, tidy  # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pad", "touch-pad.kicad_pcb")
L, H = D.PAD_L, D.PAD_H


def zone(board, net, layer, pts, hatch=False, clearance=0.3, priority=0):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer)
    z.SetNet(net)
    z.SetLocalClearance(MM(clearance))
    z.SetMinThickness(MM(0.2))
    z.SetAssignedPriority(priority)
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
    if hatch:
        z.SetFillMode(pcbnew.ZONE_FILL_MODE_HATCH_PATTERN)
        z.SetHatchThickness(MM(0.3))
        z.SetHatchGap(MM(0.9))   # about 40 % copper
    ol = z.Outline()
    ol.NewOutline()
    for x, y in pts:
        ol.Append(MM(x), MM(y))
    board.Add(z)
    return z


def main():
    board = pcbnew.CreateEmptyBoard()
    ds = board.GetDesignSettings()
    ds.SetCopperLayerCount(2)
    ds.SetBoardThickness(MM(1.0))
    ds.m_CopperEdgeClearance = MM(0.3)
    nc = ds.m_NetSettings.m_DefaultNetClass
    nc.SetClearance(MM(0.2))
    nc.SetTrackWidth(MM(0.25))
    nets = {}
    for n in ("GND", "PAD"):
        ni = pcbnew.NETINFO_ITEM(board, n)
        board.Add(ni)
        nets[n] = ni

    hx = D.PAD_HDR_FROM_END
    hy = H - D.PAD_PIN_FROM_BOTTOM
    fp = load_fp("Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical_SMD_Pin1Left")
    fp.SetReference("J1")
    fp.SetValue("1x3 SMD male")
    tidy(fp)
    board.Add(fp)
    fp.SetOrientationDegrees(90)
    fp.SetPosition(vec(hx, hy))
    for p in fp.Pads():
        p.SetNet(nets["PAD" if p.GetNumber() == "2" else "GND"])
    pin2 = next(p for p in fp.Pads() if p.GetNumber() == "2")
    p2 = pin2.GetPosition()
    # via from pin 2 up to the electrode, beside the pad
    pad_end = pcbnew.VECTOR2I(p2.x, p2.y + MM(1.25 + 0.9)) if pcbnew.ToMM(p2.y) < hy else pcbnew.VECTOR2I(p2.x, p2.y - MM(1.25 + 0.9))
    t = pcbnew.PCB_TRACK(board)
    t.SetStart(p2)
    t.SetEnd(pad_end)
    t.SetWidth(MM(0.4))
    t.SetLayer(pcbnew.F_Cu)
    t.SetNet(nets["PAD"])
    board.Add(t)
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(pad_end)
    v.SetWidth(MM(0.7))
    v.SetDrill(MM(0.35))
    v.SetNet(nets["PAD"])
    board.Add(v)

    # outline
    pts = [(0, 0), (L, 0), (L, H), (0, H)]
    for i in range(4):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(vec(*pts[i]))
        s.SetEnd(vec(*pts[(i + 1) % 4]))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(MM(0.1))
        board.Add(s)

    m = 0.5
    # outer face: one solid electrode
    zone(board, nets["PAD"], pcbnew.B_Cu, [(m, m), (L - m, m), (L - m, H - m), (m, H - m)])
    # inner face: hatched ground, a shield against the main board
    zone(board, nets["GND"], pcbnew.F_Cu, [(m, m), (L - m, m), (L - m, H - m), (m, H - m)], hatch=True)

    def text(s, x, y, size, layer, mirror=False):
        tx = pcbnew.PCB_TEXT(board)
        tx.SetText(s)
        tx.SetPosition(vec(x, y))
        tx.SetTextSize(vec(size, size))
        tx.SetTextThickness(MM(size * 0.15))
        tx.SetLayer(layer)
        tx.SetMirrored(mirror)
        board.Add(tx)
    text("TOUCH PAD v1  plug side faces in", 12.5, 1.4, 0.8, pcbnew.F_SilkS)
    text("THIS EDGE DOWN", 18.0, H - 1.4, 0.8, pcbnew.F_SilkS)
    text("TOUCH SIDE", L / 2, H / 2, 1.2, pcbnew.B_SilkS, True)

    board.Save(OUT)
    board = pcbnew.LoadBoard(OUT)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(OUT)


if __name__ == "__main__":
    main()
