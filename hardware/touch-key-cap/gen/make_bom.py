#!/usr/bin/env python3
"""JLCPCB BOM and CPL for the main board, from design.py and the board's positions."""
import csv
import os
import sys
from collections import OrderedDict

sys.path.insert(0, os.path.dirname(__file__))
import design as D  # noqa: E402

FAB = os.path.join(os.path.dirname(__file__), "..", "fab")
HAND = {"J1", "J2", "J4", "J5"}   # through-hole parts you solder yourself

rows = OrderedDict()
hand = OrderedDict()
for ref, p in D.P.items():
    if p["dnp"] or ref.startswith("JP"):   # solder jumpers are copper only
        continue
    fp = p["fp"].split(":")[1]
    key = (p["value"], fp, p["lcsc"])
    tgt = hand if ref in HAND else rows
    tgt.setdefault(key, []).append(ref)

with open(os.path.join(FAB, "touch-key-cap-bom-jlc.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
    for (val, fp, lcsc), refs in rows.items():
        w.writerow([val, ",".join(refs), fp, lcsc])

with open(os.path.join(FAB, "touch-key-cap-hand-solder.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["Part", "Designator", "Footprint", "Qty", "Note"])
    for (val, fp, _), refs in hand.items():
        note = D.P[refs[0]]["note"]
        w.writerow([val, ",".join(refs), fp, len(refs), note])
    w.writerow(["1x3 male header, 2.54 mm, SMD vertical", "J1 on each touch pad board",
                "PinHeader_1x03_P2.54mm_Vertical_SMD_Pin1Left", 2, "One per touch pad board"])

# CPL: KiCad's position file, renamed to JLC's columns; only SMD parts JLC places
src = os.path.join(FAB, "touch-key-cap-pos-raw.csv")
with open(src) as f, open(os.path.join(FAB, "touch-key-cap-cpl-jlc.csv"), "w", newline="") as g:
    w = csv.writer(g)
    w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
    for r in csv.DictReader(f):
        if r["Ref"] in HAND or r["Ref"].startswith(("H", "TP")):
            continue
        w.writerow([r["Ref"], r["PosX"] + "mm", r["PosY"] + "mm", "Top" if r["Side"] == "top" else "Bottom", r["Rot"]])
os.remove(src)
print("BOM rows", len(rows), "hand parts", len(hand))
