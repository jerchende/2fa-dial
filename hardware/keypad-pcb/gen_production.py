#!/usr/bin/env python3
"""Write the JLCPCB assembly files (BOM and CPL) and check every footprint
against JLCPCB's own library footprint (jlc_parts.json, see fetch_jlc_parts.py).

Run with KiCad's Python:  gen_production.py <netlist.net> <output-dir>

For each fitted part the pads on the board are compared with the pads of
JLCPCB's footprint. That proves the land pattern fits the part JLCPCB will
place (and that bottom-side parts are mirrored correctly), and it yields the
position of JLCPCB's footprint origin and the rotation for the placement file.
"""
import csv
import json
import math
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design as D
from sexpr import parse, find, first

HERE = os.path.dirname(os.path.abspath(__file__))
PAD_TOL = 0.50      # mm: largest accepted distance between a board pad centre and JLCPCB's


def refkey(r):
    head = r.rstrip("0123456789")
    return (head, int(r[len(head):] or 0))


def rot(p, deg, mirror_y):
    """KiCad's transform for a footprint: optional flip (y mirrored), then rotation."""
    x, y = p
    if mirror_y:
        y = -y
    a = math.radians(deg)
    return (x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a))


def fit(board_pads, lib_pads, labelled, mirrors=(True, False)):
    """Find flip/rotation that maps lib_pads onto board_pads (centroids aligned).

    board_pads: (number, x, y, (x1, y1, x2, y2)); lib_pads: (number, x, y).
    Returns (error, mirror_y, degrees, centroid_board, centroid_lib, outside), where
    error is the largest pad-centre distance and outside lists JLCPCB pad centres
    that do not fall on the matching board pad.
    """
    cb = (sum(p[1] for p in board_pads) / len(board_pads), sum(p[2] for p in board_pads) / len(board_pads))
    cl = (sum(p[1] for p in lib_pads) / len(lib_pads), sum(p[2] for p in lib_pads) / len(lib_pads))
    best = None
    for mirror in mirrors:
        for deg in (0, 90, 180, 270):
            err, outside = 0.0, []
            for n, x, y in lib_pads:
                tx, ty = rot((x - cl[0], y - cl[1]), deg, mirror)
                tx, ty = cb[0] + tx, cb[1] + ty
                cand = [b for b in board_pads if b[0] == n] if labelled else board_pads
                d, pad = min(((math.hypot(b[1] - tx, b[2] - ty), b) for b in cand), key=lambda c: c[0])
                err = max(err, d)
                x1, y1, x2, y2 = pad[3]
                if not (x1 <= tx <= x2 and y1 <= ty <= y2):
                    outside.append(n)
            if best is None or err < best[0] - 1e-6:
                best = (err, mirror, deg, cb, cl, outside)
    return best


def main(netlist, outdir):
    jlc = json.load(open(os.path.join(HERE, "jlc_parts.json")))
    board = pcbnew.LoadBoard(os.path.join(HERE, D.PROJECT + ".kicad_pcb"))
    fps = {fp.GetReference(): fp for fp in board.Footprints()}

    tree = parse(open(netlist).read())
    groups, lcsc_of = {}, {}
    for c in find(first(tree, "components"), "comp"):
        ref = str(first(c, "ref")[1])
        props = {str(first(p, "name")[1]): (str(first(p, "value")[1]) if first(p, "value") else "")
                 for p in find(c, "property")}
        lcsc = props.get("LCSC", "")
        if not lcsc or "dnp" in props:
            continue                      # mounting holes and the unfitted debug header
        lcsc_of[ref] = lcsc
        key = (str(first(c, "value")[1]), str(first(c, "footprint")[1]).split(":")[-1], lcsc)
        groups.setdefault(key, []).append(ref)

    with open(os.path.join(outdir, "bom.csv"), "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
        for (value, fpname, lcsc), refs in sorted(groups.items(), key=lambda g: refkey(sorted(g[1], key=refkey)[0])):
            w.writerow([value, ",".join(sorted(refs, key=refkey)), fpname, lcsc])

    rows, problems, seen = [], [], set()
    print("%-5s %-9s %-7s %7s %8s %7s  %s" % ("ref", "lcsc", "side", "kicad°", "jlc°", "padErr", "origin shift (mm)"))
    for ref in sorted(lcsc_of, key=refkey):
        fp, part = fps[ref], jlc[lcsc_of[ref]]
        bottom = fp.GetLayer() == pcbnew.B_Cu
        bpads = []
        for p in fp.Pads():
            if p.GetNumber():
                bb = p.GetBoundingBox()
                bpads.append((p.GetNumber(), pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y),
                              (pcbnew.ToMM(bb.GetLeft()), pcbnew.ToMM(bb.GetTop()),
                               pcbnew.ToMM(bb.GetRight()), pcbnew.ToMM(bb.GetBottom()))))
        lpads = [(p["n"], p["x"], p["y"]) for p in part["pads"]]
        labelled = sorted(b[0] for b in bpads) == sorted(n for n, _, _ in lpads)
        if len(bpads) != len(lpads):
            problems.append("%s: board has %d pads, JLCPCB footprint %d" % (ref, len(bpads), len(lpads)))
            continue
        # parts whose pads look the same mirrored (two pads, symmetric connectors)
        # cannot prove the side; all others must fit only the way they are mounted
        chiral = labelled and len(lpads) > 2
        err, mirror, deg, cb, cl, outside = fit(bpads, lpads, labelled,
                                                (True, False) if chiral else (bottom,))
        if outside or err > PAD_TOL:
            problems.append("%s: JLCPCB pads %s miss the board pads (centres up to %.2f mm apart)" % (
                ref, ",".join(outside) or "-", err))
        if mirror != bottom:
            problems.append("%s: footprint is %smirrored but sits on the %s side" % (
                ref, "" if mirror else "not ", "bottom" if bottom else "top"))
        # where JLCPCB's footprint origin lands on the board
        ox, oy = rot((-cl[0], -cl[1]), deg, mirror)
        ox, oy = cb[0] + ox, cb[1] + oy
        kx, ky = pcbnew.ToMM(fp.GetPosition().x), pcbnew.ToMM(fp.GetPosition().y)
        # JLCPCB counts bottom-side rotation mirrored: 180° minus KiCad's angle
        jrot = (180 - deg) % 360 if bottom else deg % 360
        rows.append([ref, "%.4fmm" % ox, "%.4fmm" % -oy, "Bottom" if bottom else "Top", "%g" % jrot])
        if lcsc_of[ref] not in seen or err > 0.1 or math.hypot(ox - kx, oy - ky) > 0.05:
            print("%-5s %-9s %-7s %7g %8g %7.3f  (%+.3f, %+.3f)%s" % (
                ref, lcsc_of[ref], "bottom" if bottom else "top", fp.GetOrientationDegrees() % 360,
                jrot, err, ox - kx, oy - ky, "" if chiral else "   [symmetric pads: side not provable]"))
        seen.add(lcsc_of[ref])

    with open(os.path.join(outdir, "cpl.csv"), "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        w.writerows(rows)
    if problems:
        raise SystemExit("\n".join("FAIL: " + p for p in problems))
    print("bom.csv: %d lines, %d parts; cpl.csv: %d placements; all footprints match JLCPCB's" % (
        len(groups), len(lcsc_of), len(rows)))


if __name__ == "__main__":
    main(*sys.argv[1:3])
