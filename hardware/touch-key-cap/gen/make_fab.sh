#!/bin/bash
# Gerbers, drill files, pick-and-place and BOM for JLCPCB, for both boards.
set -e
cd "$(dirname "$0")/.."
for b in main/touch-key-cap pad/touch-pad; do
  name=$(basename $b)
  out=fab/$name
  rm -rf $out; mkdir -p $out
  kicad-cli pcb export gerbers --layers F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
    --subtract-soldermask -o $out/ $b.kicad_pcb >/dev/null
  kicad-cli pcb export drill --format excellon --excellon-separate-th -o $out/ $b.kicad_pcb >/dev/null
  (cd $out && zip -q ../$name-gerbers.zip *)
  rm -rf $out
done
kicad-cli pcb export pos --format csv --units mm --side both -o fab/touch-key-cap-pos-raw.csv main/touch-key-cap.kicad_pcb >/dev/null
kicad-cli pcb export pos --format csv --units mm --side both -o fab/touch-pad-pos-raw.csv pad/touch-pad.kicad_pcb >/dev/null
python3 gen/make_bom.py
