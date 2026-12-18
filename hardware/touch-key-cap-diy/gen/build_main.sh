#!/bin/bash
# Rebuild the main board: place, autoroute with Freerouting, pour, DRC.
set -e
cd "$(dirname "$0")/.."
JAVA=${JAVA:-/usr/lib/jvm/java-25-openjdk-amd64/bin/java}
FR=${FREEROUTING:-/home/user/tools/freerouting-2.6.0-executable.jar}
python3 gen/make_pcb.py place
rm -f main/touch-key-cap-diy.ses
if ! "$JAVA" -jar "$FR" -de main/touch-key-cap-diy.dsn -do main/touch-key-cap-diy.ses -mp 40 --gui.enabled=false > /tmp/fr.log 2>&1 \
   || [ ! -s main/touch-key-cap-diy.ses ]; then
  echo "Freerouting failed (see /tmp/fr.log); the board was left unrouted" >&2
  exit 1
fi
grep -o "incomplete connections: [0-9]*, clearance violations: [0-9]*" /tmp/fr.log | tail -1
python3 gen/make_pcb.py finish
python3 gen/drc.py main/touch-key-cap-diy.kicad_pcb main/drc.rpt
grep -E "^\[" main/drc.rpt | sed 's/\].*/]/' | sort | uniq -c | sort -rn
grep -E "unconnected pads" main/drc.rpt
if ! grep -q "Found 0 unconnected pads" main/drc.rpt || grep -qE "^\[(clearance|copper_edge_clearance|shorting_items|tracks_crossing)\]" main/drc.rpt; then
  echo "DRC: unrouted or clearance errors, see main/drc.rpt" >&2
  exit 1
fi
