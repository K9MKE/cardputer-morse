#!/usr/bin/env python3
"""JLCPCB BOM and CPL files for both boards, from design.py and the boards' positions.

Every part is factory-fitted: the SMD parts by machine, and the through-hole
parts (the 2x7 header, the jack and the two sockets) by JLC's hand-soldering
service. The touch pad boards get their SMD plug the same way.
"""
import csv
import os
import sys
from collections import OrderedDict

sys.path.insert(0, os.path.dirname(__file__))
import design as D  # noqa: E402

FAB = os.path.join(os.path.dirname(__file__), "..", "fab")


def write_cpl(raw, out, skip=()):
    """KiCad's position file, renamed to JLC's columns."""
    src = os.path.join(FAB, raw)
    with open(src) as f, open(os.path.join(FAB, out), "w", newline="") as g:
        w = csv.writer(g)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        for r in csv.DictReader(f):
            if r["Ref"].startswith(("H", "TP", "JP")) or r["Ref"] in skip:
                continue
            w.writerow([r["Ref"], r["PosX"] + "mm", r["PosY"] + "mm",
                        "Top" if r["Side"] == "top" else "Bottom", r["Rot"]])
    os.remove(src)


# --- Main board ---
rows = OrderedDict()
for ref, p in D.P.items():
    if p["dnp"] or ref.startswith("JP"):   # solder jumpers are copper only
        continue
    fp = p["fp"].split(":")[1]
    rows.setdefault((p["value"], fp, p["lcsc"]), []).append(ref)
missing = [r for (v, fp, l), refs in rows.items() if not l for r in refs]
assert not missing, f"parts without an LCSC number: {missing}"

with open(os.path.join(FAB, "touch-key-cap-bom-jlc.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
    for (val, fp, lcsc), refs in rows.items():
        w.writerow([val, ",".join(refs), fp, lcsc])
write_cpl("touch-key-cap-pos-raw.csv", "touch-key-cap-cpl-jlc.csv")

# --- Touch pad board ---
with open(os.path.join(FAB, "touch-pad-bom-jlc.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
    w.writerow(["1x3 SMD male", "J1", "PinHeader_1x03_P2.54mm_Vertical_SMD_Pin1Left", D.PAD_HDR_LCSC])
write_cpl("touch-pad-pos-raw.csv", "touch-pad-cpl-jlc.csv")

print("main BOM rows", len(rows), "parts", sum(len(r) for r in rows.values()))
