#!/bin/sh
# Regenerate schematic, board and checks for the keypad PCB.
# Needs KiCad 10 (kicad-cli on PATH). Usage: ./build.sh
# After changing a part number run fetch_jlc_parts.py first (needs network).
set -e
cd "$(dirname "$0")"
KICAD_APP="${KICAD_APP:-/Applications/KiCad/KiCad.app}"
KIPY="$KICAD_APP/Contents/Frameworks/Python.framework/Versions/Current/bin/python3"
OUT="${OUT:-build}"
mkdir -p "$OUT"

python3 gen_footprints.py
python3 gen_sch.py
kicad-cli sch erc --severity-all --exit-code-violations -o "$OUT/erc.rpt" keypad_pcb.kicad_sch
kicad-cli sch export netlist -o "$OUT/keypad_pcb.net" keypad_pcb.kicad_sch
"$KIPY" gen_pcb.py "$OUT/keypad_pcb.net"
# let KiCad fill the ground planes and save; drop stitching vias the planes do
# not reach, fill once more, then check the saved board again
kicad-cli pcb drc --refill-zones --save-board --severity-all -o "$OUT/drc-fill.rpt" keypad_pcb.kicad_pcb
"$KIPY" prune_vias.py
kicad-cli pcb drc --refill-zones --save-board --severity-all -o "$OUT/drc-fill.rpt" keypad_pcb.kicad_pcb
kicad-cli pcb drc --severity-all --schematic-parity --exit-code-violations -o "$OUT/drc.rpt" keypad_pcb.kicad_pcb
"$KIPY" check_board.py
echo "ERC, DRC and board checks passed"

# fabrication and assembly files
PROD=production
rm -rf "$PROD" && mkdir -p "$PROD/gerber"
kicad-cli pcb export gerbers -o "$PROD/gerber/" \
  -l F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
  --subtract-soldermask --no-x2 keypad_pcb.kicad_pcb
kicad-cli pcb export drill -o "$PROD/gerber/" --format excellon --excellon-units mm \
  --excellon-separate-th --excellon-oval-format alternate keypad_pcb.kicad_pcb
(cd "$PROD/gerber" && zip -q -X ../keypad_pcb-gerber.zip *)
"$KIPY" gen_production.py "$OUT/keypad_pcb.net" "$PROD"
kicad-cli sch export pdf -o "$PROD/keypad_pcb-schematic.pdf" keypad_pcb.kicad_sch
kicad-cli pcb render --side top -w 1400 -h 1500 --background opaque -o "$PROD/board-top.png" keypad_pcb.kicad_pcb
kicad-cli pcb render --side bottom -w 1400 -h 1500 --background opaque -o "$PROD/board-bottom.png" keypad_pcb.kicad_pcb
echo "production files written to $PROD/"
