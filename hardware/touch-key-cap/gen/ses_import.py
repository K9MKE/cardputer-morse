"""Minimal Specctra SES importer for pcbnew (KiCad 7's Python ImportSpecctraSES
needs the GUI). Reads wires and vias from network_out."""
import re

import pcbnew


def tokenize(s):
    return re.findall(r'\(|\)|"[^"]*"|[^\s()]+', s)


def parse(tokens):
    stack = [[]]
    for t in tokens:
        if t == "(":
            stack.append([])
        elif t == ")":
            x = stack.pop()
            stack[-1].append(x)
        else:
            stack[-1].append(t.strip('"'))
    return stack[0][0]


def find(node, key):
    for c in node:
        if isinstance(c, list) and c and c[0] == key:
            yield c


def import_ses(board, path, via_d=0.6, via_drill=0.3):
    tree = parse(tokenize(open(path).read()))
    routes = next(find(tree, "routes"))
    res = next(find(routes, "resolution"))
    scale = {"um": 1e-3, "mm": 1.0, "mil": 0.0254}[res[1]] / float(res[2])
    layers = {"F.Cu": pcbnew.F_Cu, "B.Cu": pcbnew.B_Cu}

    def pt(x, y):
        return pcbnew.VECTOR2I(pcbnew.FromMM(float(x) * scale), pcbnew.FromMM(-float(y) * scale))
    n_tr = n_via = 0
    for net in find(next(find(routes, "network_out")), "net"):
        ni = board.FindNet(net[1])
        for w in find(net, "wire"):
            path_ = next(find(w, "path"))
            layer, width = path_[1], float(path_[2]) * scale
            xy = path_[3:]
            pts = [pt(xy[i], xy[i + 1]) for i in range(0, len(xy), 2)]
            for a, b in zip(pts, pts[1:]):
                t = pcbnew.PCB_TRACK(board)
                t.SetStart(a)
                t.SetEnd(b)
                t.SetWidth(pcbnew.FromMM(width))
                t.SetLayer(layers[layer])
                t.SetNet(ni)
                board.Add(t)
                n_tr += 1
        for v in find(net, "via"):
            via = pcbnew.PCB_VIA(board)
            via.SetPosition(pt(v[2], v[3]))
            via.SetWidth(pcbnew.FromMM(via_d))
            via.SetDrill(pcbnew.FromMM(via_drill))
            via.SetNet(ni)
            board.Add(via)
            n_via += 1
    return n_tr, n_via
