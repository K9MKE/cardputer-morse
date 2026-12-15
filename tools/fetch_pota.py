#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Snapshot POTA activators for the app's built-in list.

Reads the live POTA spot list (https://api.pota.app/spot/activator) and
merges it into data/pota/activators.txt ("call|ref|park|state|seen"), the
list the app falls back on before it has been online. Run by CI before
packaging; it never fails the build.

    tools/fetch_pota.py [data/pota/activators.txt]
"""
import json
import os
import re
import sys
import urllib.request

URL = "https://api.pota.app/spot/activator"


def clean(s):
    return re.sub(r"[|\r\n]", " ", s or "").strip()


def sendable(s):
    return re.sub(r"[^A-Z0-9/-]", "", (s or "").upper())


def state_of(loc):
    first = (loc or "").split(",")[0]
    country, _, st = first.partition("-")
    return st if country in ("US", "CA") and len(st) == 2 else ""


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "data/pota/activators.txt")
    known = {}
    if os.path.exists(path):
        for line in open(path, encoding="utf-8"):
            f = line.rstrip("\n").split("|")
            if len(f) >= 5 and f[0] and f[1]:
                known[(f[0], f[1])] = [f[0], f[1], f[2], f[3], int(f[4] or 1)]
    try:
        req = urllib.request.Request(URL, headers={"User-Agent": "cardputer-morse build"})
        spots = json.load(urllib.request.urlopen(req, timeout=30))
    except Exception as e:  # network trouble must not break a build
        print(f"fetch_pota: could not fetch spots: {e}")
        spots = []
    for e in spots:
        call, ref = sendable(e.get("activator")), sendable(e.get("reference"))
        if len(call) < 3 or not ref:
            continue
        key = (call, ref)
        if key in known:
            known[key][4] += 1
        else:
            known[key] = [call, ref, clean(e.get("name") or e.get("parkName")), state_of(e.get("locationDesc")), 1]
    rows = sorted(known.values(), key=lambda r: -r[4])[:500]
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8") as out:
        for r in rows:
            out.write("|".join(str(x) for x in r) + "\n")
    print(f"fetch_pota: {len(spots)} spots, {len(rows)} activators in {path}")


if __name__ == "__main__":
    main()
