#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Rebuild the board, check it, and write the files a PCB fab needs.
# Needs KiCad 7 (kicad-cli, pcbnew Python module) and kicad-footprints.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
pcb="$here/pcb/key-adapter.kicad_pcb"
fab="$here/pcb/fab"

python3 "$here/tools/make_pcb.py" "$pcb"
python3 "$here/tools/check_pcb.py" "$pcb" "$here/pcb/drc-report.txt"

rm -rf "$fab"
mkdir -p "$fab/gerbers"
kicad-cli pcb export gerbers --no-x2 --subtract-soldermask \
    --layers F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
    -o "$fab/gerbers/" "$pcb" >/dev/null
kicad-cli pcb export drill --format excellon --excellon-separate-th \
    --drill-origin absolute --excellon-units mm -o "$fab/gerbers/" "$pcb" >/dev/null
kicad-cli pcb export pos --format csv --units mm --side both \
    -o "$fab/key-adapter-pos.csv" "$pcb" >/dev/null
(cd "$fab/gerbers" && zip -q -r ../key-adapter-gerbers.zip .)
echo "fab files in $fab"
