#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run DRC on the board and print a summary; exit 1 on any violation."""
import collections, re, sys
import pcbnew
pcb, report = sys.argv[1], sys.argv[2]
b = pcbnew.LoadBoard(pcb)
b.BuildConnectivity()
pcbnew.WriteDRCReport(b, report, pcbnew.EDA_UNITS_MILLIMETRES, True)
txt = open(report).read()
# lib_footprint_issues only says no library table is configured here.
kinds = collections.Counter(k for k in re.findall(r"^\[(\w+)\]", txt, re.M)
                            if k != "lib_footprint_issues")
for line in txt.splitlines():
    if line.startswith("** Found"):
        print(line)
for k, n in kinds.items():
    print(f"  {k}: {n}")
sys.exit(1 if kinds else 0)
