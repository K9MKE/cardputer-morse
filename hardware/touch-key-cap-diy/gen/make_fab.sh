#!/bin/bash
# Gerbers and drill files for the main board, and the parts list. The touch
# pad boards are the same as the factory-assembled cap's: use
# ../touch-key-cap/fab/touch-pad-gerbers.zip.
set -e
cd "$(dirname "$0")/.."
b=main/touch-key-cap-diy
out=fab/touch-key-cap-diy
rm -rf $out; mkdir -p $out
kicad-cli pcb export gerbers --layers F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
  --subtract-soldermask -o $out/ $b.kicad_pcb >/dev/null
kicad-cli pcb export drill --format excellon --excellon-separate-th -o $out/ $b.kicad_pcb >/dev/null
rm -f fab/touch-key-cap-diy-gerbers.zip
(cd $out && zip -q ../touch-key-cap-diy-gerbers.zip *)
rm -rf $out
python3 gen/make_bom.py
