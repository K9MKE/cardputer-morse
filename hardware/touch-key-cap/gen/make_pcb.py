#!/usr/bin/env python3
"""Build main/touch-key-cap.kicad_pcb from design.py (placement and nets).

Stage "place" writes the placed, unrouted board and a Specctra DSN for
Freerouting. Stage "finish" imports the routed SES, adds the ground pours
and silkscreen, and saves the final board.
"""
import math
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(__file__))
import design as D  # noqa: E402

FPLIB = "/usr/share/kicad/footprints"
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "main", "touch-key-cap.kicad_pcb")
MM = pcbnew.FromMM


def vec(x, y):
    return pcbnew.VECTOR2I(MM(x), MM(y))


def load_fp(fpid):
    lib, name = fpid.split(":")
    fp = pcbnew.FootprintLoad(os.path.join(FPLIB, lib + ".pretty"), name)
    if fp is None:
        raise SystemExit("footprint not found: " + fpid)
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp


def pad_pos(fp, num):
    for p in fp.Pads():
        if p.GetNumber() == num:
            v = p.GetPosition()
            return pcbnew.ToMM(v.x), pcbnew.ToMM(v.y)
    raise KeyError(num)


def solve(fp, flip, targets):
    """Try the four rotations (and the given side) so pads land on targets {pad: (x, y)}."""
    if flip:
        fp.Flip(fp.GetPosition(), False)
    for rot in (0, 90, 180, 270):
        fp.SetOrientationDegrees(rot)
        fp.SetPosition(vec(0, 0))
        (n0, (tx, ty)) = next(iter(targets.items()))
        px, py = pad_pos(fp, n0)
        fp.SetPosition(vec(tx - px, ty - py))
        if all(math.hypot(pad_pos(fp, n)[0] - x, pad_pos(fp, n)[1] - y) < 0.01 for n, (x, y) in targets.items()):
            return
    raise SystemExit("no orientation fits %s" % fp.GetReference())


def body_side(fp):
    """Centre of the footprint's fab/courtyard box."""
    bb = fp.GetBoundingBox(False, False)
    return pcbnew.ToMM(bb.GetCenter().x), pcbnew.ToMM(bb.GetCenter().y)


def tidy(fp):
    # no board-outline pieces from footprints; small references; values off the silk
    for g in list(fp.GraphicalItems()):
        if g.GetLayer() == pcbnew.Edge_Cuts:
            fp.Remove(g)
    r = fp.Reference()
    r.SetTextSize(vec(0.7, 0.7))
    r.SetTextThickness(MM(0.12))
    fp.Value().SetVisible(False)
    # the jack's library footprint opts out of the position and BOM files, but
    # JLC fits it, so it has to be in both
    if fp.GetReference() == "J2":
        fp.SetAttributes(fp.GetAttributes() & ~(pcbnew.FP_EXCLUDE_FROM_POS_FILES | pcbnew.FP_EXCLUDE_FROM_BOM))


def place(board):
    nets = {}

    def net(name):
        if name not in nets:
            n = pcbnew.NETINFO_ITEM(board, name)
            board.Add(n)
            nets[name] = n
        return nets[name]

    for ref, p in D.P.items():
        fp = load_fp(p["fp"])
        fp.SetReference(ref)
        fp.SetValue(p["value"])
        tidy(fp)
        board.Add(fp)
        x, y, rot = p["at"]
        if ref == "J1":
            solve(fp, True, {"1": D.hdr_pin(1), "2": D.hdr_pin(2), "3": D.hdr_pin(3)})
        elif ref in ("J4", "J5"):
            front = ref == "J4"
            sx = D.FRONT_SOCKET_X if front else D.BACK_SOCKET_X
            sy = D.FRONT_SOCKET_Y if front else D.BACK_SOCKET_Y
            # pins along x; the body must run toward its wall (front: +y, back: -y)
            for order in ((sx - 2.54, sx, sx + 2.54), (sx + 2.54, sx, sx - 2.54)):
                solve(fp, False, {"1": (order[0], sy), "2": (order[1], sy), "3": (order[2], sy)})
                cy = body_side(fp)[1]
                if (cy > sy) == front:
                    break
            else:
                raise SystemExit("socket direction")
        else:
            if p["side"] == "B":
                fp.Flip(fp.GetPosition(), False)
            fp.SetOrientationDegrees(rot)
            fp.SetPosition(vec(x, y))
        if p.get("dnp"):
            fp.SetAttributes(fp.GetAttributes() | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_EXCLUDE_FROM_POS_FILES)
        for pad in fp.Pads():
            n = p["pins"].get(pad.GetNumber())
            if n:
                pad.SetNet(net(n))
        if p["lcsc"]:
            fp.SetField("LCSC", p["lcsc"]) if hasattr(fp, "SetField") else None

    # case screws
    for i, (hx, hy) in enumerate(D.HOLES):
        fp = load_fp("MountingHole:MountingHole_2.2mm_M2")
        fp.SetReference("H%d" % (i + 1))
        fp.SetPosition(vec(hx, hy))
        tidy(fp)
        board.Add(fp)

    # outline
    b = D.BOARD
    pts = [(b["x0"], b["y0"]), (b["x1"], b["y0"]), (b["x1"], b["y1"]), (b["x0"], b["y1"])]
    for i in range(4):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(vec(*pts[i]))
        s.SetEnd(vec(*pts[(i + 1) % 4]))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(MM(0.1))
        board.Add(s)
    return nets


def rules(board):
    ds = board.GetDesignSettings()
    ds.SetCopperLayerCount(2)
    ds.m_TrackMinWidth = MM(0.15)
    ds.m_MinClearance = MM(0.15)
    ds.m_ViasMinSize = MM(0.5)
    ds.m_MinThroughDrill = MM(0.3)
    ds.m_CopperEdgeClearance = MM(0.25)
    ns = ds.m_NetSettings
    dflt = ns.m_DefaultNetClass
    dflt.SetClearance(MM(0.2))
    dflt.SetTrackWidth(MM(0.25))
    dflt.SetViaDiameter(MM(0.6))
    dflt.SetViaDrill(MM(0.3))


def zones(board):
    gnd = board.FindNet("GND")
    b = D.BOARD
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(gnd)
        z.SetLocalClearance(MM(0.3))
        z.SetMinThickness(MM(0.2))
        z.SetThermalReliefGap(MM(0.3))
        z.SetThermalReliefSpokeWidth(MM(0.35))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        ol = z.Outline()
        ol.NewOutline()
        for x, y in [(b["x0"], b["y0"]), (b["x1"], b["y0"]), (b["x1"], b["y1"]), (b["x0"], b["y1"])]:
            ol.Append(MM(x), MM(y))
        board.Add(z)
    # keep copper pour well back from the touch lines (AN5105: hatched ground, ~5 mm away)
    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())


def silk(board):
    def text(s, x, y, size=0.8, layer=pcbnew.F_SilkS, mirror=False):
        t = pcbnew.PCB_TEXT(board)
        t.SetText(s)
        t.SetPosition(vec(x, y))
        t.SetTextSize(vec(size, size))
        t.SetTextThickness(MM(size * 0.15))
        t.SetLayer(layer)
        if mirror:
            t.SetMirrored(True)
        board.Add(t)
    text("TOUCH KEY CAP v1", 38.5, 19.6, 0.9)
    text("github.com/K9MKE/cardputer-morse", 40.0, 3.4, 0.7)
    text("SWD: 3V3 BOOT0 DIO CLK RST GND", 42.0, 3.4, 0.7, pcbnew.B_SilkS, True)
    text("BACK PAD (DAH)", 66.0, 3.4, 0.7)
    text("FRONT PAD (DIT)", 70.0, 19.6, 0.7)


def main():
    stage = sys.argv[1] if len(sys.argv) > 1 else "place"
    if stage == "place":
        board = pcbnew.CreateEmptyBoard() if hasattr(pcbnew, "CreateEmptyBoard") else pcbnew.BOARD()
        rules(board)
        place(board)
        board.Save(OUT)
        pcbnew.ExportSpecctraDSN(board, OUT.replace(".kicad_pcb", ".dsn"))
        for ref in ("J1", "J2", "J4", "J5"):
            fp = board.FindFootprintByReference(ref)
            print(ref, [(p.GetNumber(), round(pcbnew.ToMM(p.GetPosition().x), 2), round(pcbnew.ToMM(p.GetPosition().y), 2)) for p in fp.Pads()][:6], "body", body_side(fp))
    elif stage == "finish":
        board = pcbnew.LoadBoard(OUT)
        ses = OUT.replace(".kicad_pcb", ".ses")
        if os.path.exists(ses):
            from ses_import import import_ses
            print("imported tracks, vias:", import_ses(board, ses))
        silk(board)
        zones(board)
        board.Save(OUT)


if __name__ == "__main__":
    main()
