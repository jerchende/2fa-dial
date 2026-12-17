#!/usr/bin/env python3
"""Download JLCPCB's own footprint data for every part on the board.

JLCPCB places parts with the footprints of its (EasyEDA) library. This script
stores the pads of those footprints in jlc_parts.json so that gen_production.py
can compare them with the board and derive position and rotation for the
placement file. Parts with locating holes also get the outline of their body
("body"): it shows which way round the part sits when its pads do not.
Needs network access; run it when a part number changes.
"""
import json
import os
import sys
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design as D

HERE = os.path.dirname(os.path.abspath(__file__))
API = "https://easyeda.com/api/products/%s/components?version=6.4.19.5"
UNIT = 0.254   # EasyEDA units are 10 mil


def fetch(lcsc):
    req = urllib.request.Request(API % lcsc, headers={"User-Agent": "kicad-footprint-check"})
    with urllib.request.urlopen(req, timeout=60) as r:
        res = json.load(r)["result"]
    head = res["dataStr"]["head"]["c_para"]
    pkg = res["packageDetail"]["dataStr"]
    ox, oy = float(pkg["head"]["x"]), float(pkg["head"]["y"])
    pads, holes, body = [], [], []
    for shape in pkg["shape"]:
        f = shape.split("~")
        if f[0] == "PAD":
            pads.append(dict(n=f[8], x=round((float(f[2]) - ox) * UNIT, 4),
                             y=round((float(f[3]) - oy) * UNIT, 4),
                             w=round(float(f[4]) * UNIT, 3), h=round(float(f[5]) * UNIT, 3),
                             rot=float(f[11] or 0), drill=round(float(f[9] or 0) * 2 * UNIT, 3)))
        elif f[0] == "HOLE":
            holes.append(dict(x=round((float(f[1]) - ox) * UNIT, 4),
                              y=round((float(f[2]) - oy) * UNIT, 4),
                              d=round(float(f[3]) * 2 * UNIT, 3)))
        elif f[0] == "SVGNODE":
            node = json.loads(shape.split("~", 1)[1])
            if node["attrs"].get("c_etype") == "outline3D":
                for line in node["childNodes"]:
                    v = [float(s) for s in line["attrs"]["points"].replace(",", " ").split()]
                    body.append(" ".join("%.2f,%.2f" % ((x - ox) * UNIT, (y - oy) * UNIT)
                                         for x, y in zip(v[::2], v[1::2])))
    pins = {}
    for shape in res["dataStr"]["shape"]:
        if shape.startswith("P~"):
            seg = shape.split("^^")
            pins[seg[4].split("~")[4]] = seg[3].split("~")[4]
    part = dict(mpn=head.get("Manufacturer Part", ""), package=head.get("package", ""),
                part_class=head.get("JLCPCB Part Class", ""), pins=pins, pads=pads, holes=holes)
    if holes:
        part["body"] = body
    return part


if __name__ == "__main__":
    out = {}
    for lcsc in sorted({p["lcsc"] for p in D.PARTS if p["lcsc"]}):
        out[lcsc] = fetch(lcsc)
        print("%-9s %-24s %-44s %s" % (lcsc, out[lcsc]["mpn"], out[lcsc]["package"],
                                       out[lcsc]["part_class"]))
    with open(os.path.join(HERE, "jlc_parts.json"), "w") as f:
        json.dump(out, f, indent=1, sort_keys=True)
        f.write("\n")
