#!/usr/bin/env python3
"""Write the JLCPCB assembly files (BOM and CPL) from netlist and position file.

Usage: gen_production.py <netlist.net> <kicad-pos.csv> <output-dir>
"""
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexpr import parse, find, first


def main(netlist, pos_csv, outdir):
    tree = parse(open(netlist).read())
    groups = {}
    fitted = set()
    for c in find(first(tree, "components"), "comp"):
        ref = str(first(c, "ref")[1])
        props = {str(first(p, "name")[1]): (str(first(p, "value")[1]) if first(p, "value") else "")
                 for p in find(c, "property")}
        lcsc = props.get("LCSC", "")
        if not lcsc or "dnp" in props:
            continue                      # mounting holes and the unfitted debug header
        fitted.add(ref)
        key = (str(first(c, "value")[1]), str(first(c, "footprint")[1]).split(":")[-1], lcsc)
        groups.setdefault(key, []).append(ref)

    def refkey(r):
        head = r.rstrip("0123456789")
        return (head, int(r[len(head):] or 0))

    with open(os.path.join(outdir, "bom.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
        for (value, fp, lcsc), refs in sorted(groups.items(), key=lambda g: refkey(sorted(g[1], key=refkey)[0])):
            w.writerow([value, ",".join(sorted(refs, key=refkey)), fp, lcsc])

    rows = list(csv.DictReader(open(pos_csv)))
    placed = set()
    with open(os.path.join(outdir, "cpl.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        for r in sorted(rows, key=lambda r: refkey(r["Ref"])):
            if r["Ref"] not in fitted:
                continue
            placed.add(r["Ref"])
            w.writerow([r["Ref"], "%.4fmm" % float(r["PosX"]), "%.4fmm" % float(r["PosY"]),
                        "Bottom" if r["Side"].lower().startswith("b") else "Top",
                        "%g" % float(r["Rot"])])
    if placed != fitted:
        raise SystemExit("BOM and CPL disagree: %s" % sorted(placed ^ fitted))
    print("bom.csv: %d lines, %d parts; cpl.csv: %d placements" % (len(groups), len(fitted), len(placed)))


if __name__ == "__main__":
    main(*sys.argv[1:4])
