#!/usr/bin/env python3
"""The parts list for the hand-solder cap: fab/touch-key-cap-diy-bom.csv.

Every part is soldered by hand, so there is one list, in the order you'd
fit them (smallest first), with LCSC numbers for a single parts order.
"""
import csv
import os
import sys
from collections import OrderedDict

sys.path.insert(0, os.path.dirname(__file__))
import design as D  # noqa: E402

FAB = os.path.join(os.path.dirname(__file__), "..", "fab")

ORDER = ["U2", "U1", "C", "R", "D", "J4", "J5", "J2", "J1"]   # fitting order, by ref prefix


def rank(ref):
    for i, k in enumerate(ORDER):
        if ref == k or (len(k) == 1 and ref.startswith(k) and ref[1:].isdigit()):
            return i
    return len(ORDER)


rows = OrderedDict()
for ref in sorted(D.P, key=lambda r: (rank(r), r[0], int("".join(c for c in r if c.isdigit()) or 0))):
    p = D.P[ref]
    if p["dnp"] or ref.startswith("JP"):   # solder jumpers and bare pads are copper only
        continue
    fp = p["fp"].split(":")[1]
    rows.setdefault((p["value"], fp, p["lcsc"]), []).append(ref)
missing = [r for (v, fp, l), refs in rows.items() if not l for r in refs]
assert not missing, f"parts without an LCSC number: {missing}"

os.makedirs(FAB, exist_ok=True)
with open(os.path.join(FAB, "touch-key-cap-diy-bom.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["Part", "Designator", "Footprint", "Qty", "LCSC Part #", "Note"])
    for (val, fp, lcsc), refs in rows.items():
        notes = {D.P[r]["note"] for r in refs}
        note = notes.pop() if len(notes) == 1 else ""
        w.writerow([val, ",".join(refs), fp, len(refs), lcsc, note])
    w.writerow(["1x3 male header, 2.54 mm, SMD vertical", "J1 on each touch pad board",
                "PinHeader_1x03_P2.54mm_Vertical_SMD_Pin1Left", 2, D.PAD_HDR_LCSC, "One per touch pad board"])
print("BOM rows", len(rows) + 1, "parts", sum(len(r) for r in rows.values()) + 2)
