"""Write a DRC report for a board: drc.py board.kicad_pcb report.rpt.

Removes any old report first and exits 1 if the new one isn't written, so a
stale clean report can never pass for this board.
"""
import os
import sys

import pcbnew

out = sys.argv[2]
if os.path.exists(out):
    os.remove(out)
b = pcbnew.LoadBoard(sys.argv[1])
ok = pcbnew.WriteDRCReport(b, out, pcbnew.EDA_UNITS_MILLIMETRES, True)
print("drc written", ok)
if not ok or not os.path.exists(out):
    sys.exit("DRC report could not be written")
