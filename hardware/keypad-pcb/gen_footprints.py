#!/usr/bin/env python3
"""Generate the two project footprints in keypad.pretty/.

Dimensions:
- Kailh CPG151101S11 hot-swap socket: JLCPCB/EasyEDA library footprint of
  C5184526 (pads 2.9 x 2.5 mm at +-6.725/+-1.27, 3.0 mm holes at +-3.175/+-1.27),
  origin at the socket centre so that the pick-and-place position matches.
  The MX switch holes are part of the same footprint. The footprint is meant
  to be placed on the bottom side; the switch then sits on the top side.
- ZX-HY2.0-4PWT (Grove compatible, C7429571): land pattern from the
  manufacturer drawing (signal pads 1.5 x 3.0, pitch 2.0; mounting pads
  1.5 x 3.4; 4.5 mm between the pad rows).
"""
import os
import uuid

from sexpr import Q, dump

HERE = os.path.dirname(os.path.abspath(__file__))
NS = uuid.UUID("6f1d2c1e-7a55-4a3b-9c2e-2fa0d1a1c0de")


class FP:
    def __init__(self, name, descr, ref_at, val_at):
        self.name = name
        self.n = 0
        self.node = ["footprint", Q(name), ["version", 20260206], ["generator", Q("gen_footprints")],
                     ["layer", Q("F.Cu")], ["descr", Q(descr)],
                     self.prop("Reference", "REF**", ref_at, "F.SilkS"),
                     self.prop("Value", name, val_at, "F.Fab"),
                     ["attr", "smd"]]

    def uid(self):
        self.n += 1
        return ["uuid", Q(str(uuid.uuid5(NS, "%s:%d" % (self.name, self.n))))]

    def prop(self, key, value, at, layer):
        return ["property", Q(key), Q(value), ["at", at[0], at[1], 0], ["layer", Q(layer)], self.uid(),
                ["effects", ["font", ["size", 1, 1], ["thickness", 0.15]]]]

    def line(self, x1, y1, x2, y2, layer, width):
        self.node.append(["fp_line", ["start", x1, y1], ["end", x2, y2],
                          ["stroke", ["width", width], ["type", "solid"]], ["layer", Q(layer)], self.uid()])

    def rect(self, x1, y1, x2, y2, layer, width):
        self.node.append(["fp_rect", ["start", x1, y1], ["end", x2, y2],
                          ["stroke", ["width", width], ["type", "solid"]], ["fill", "no"],
                          ["layer", Q(layer)], self.uid()])

    def circle(self, x, y, r, layer, width):
        self.node.append(["fp_circle", ["center", x, y], ["end", x + r, y],
                          ["stroke", ["width", width], ["type", "solid"]], ["fill", "no"],
                          ["layer", Q(layer)], self.uid()])

    def smd(self, num, x, y, w, h):
        self.node.append(["pad", Q(num), "smd", "rect", ["at", x, y], ["size", w, h],
                          ["layers", Q("F.Cu"), Q("F.Mask"), Q("F.Paste")], self.uid()])

    def npth(self, x, y, d):
        self.node.append(["pad", Q(""), "np_thru_hole", "circle", ["at", x, y], ["size", d, d],
                          ["drill", d], ["layers", Q("*.Cu"), Q("*.Mask")], self.uid()])

    def save(self):
        self.node.append(["embedded_fonts", "no"])
        d = os.path.join(HERE, "keypad.pretty")
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, self.name + ".kicad_mod"), "w") as f:
            f.write(dump(self.node) + "\n")


def hotswap():
    f = FP("SW_Kailh_HotSwap_MX",
           "Kailh CPG151101S11 hot-swap socket for MX switches (LCSC C5184526). Origin at the "
           "socket centre. Place on the bottom side; the switch plugs in from the top.",
           (0, -4.4), (0, 9.5))
    sx, sy = -0.635, 3.81           # switch centre relative to the socket centre
    f.smd("1", -6.725, -1.27, 2.9, 2.5)
    f.smd("2", 6.725, 1.27, 2.9, 2.5)
    f.npth(-3.175, -1.27, 3.0)      # socket barrels = switch pins
    f.npth(3.175, 1.27, 3.0)
    f.npth(sx, sy, 4.0)             # switch centre post
    f.npth(sx - 5.08, sy, 1.75)     # PCB-mount legs of 5-pin switches
    f.npth(sx + 5.08, sy, 1.75)
    f.rect(-5.45, -2.95, 5.45, 2.95, "F.Fab", 0.1)
    f.line(-5.6, -3.1, 5.6, -3.1, "F.SilkS", 0.12)
    f.rect(-8.45, -3.3, 8.45, 3.3, "F.CrtYd", 0.05)
    # the switch itself sits on the opposite side
    f.rect(sx - 7.0, sy - 7.0, sx + 7.0, sy + 7.0, "B.Fab", 0.1)
    f.rect(sx - 7.0, sy - 7.0, sx + 7.0, sy + 7.0, "B.SilkS", 0.12)
    f.rect(sx - 7.25, sy - 7.25, sx + 7.25, sy + 7.25, "B.CrtYd", 0.05)
    f.save()


def grove():
    f = FP("HY2.0-4P_SMD_Horizontal",
           "HY2.0 4-pin right-angle SMD socket, Grove compatible, ZX-HY2.0-4PWT (LCSC C7429571). "
           "The mating opening points to +Y.", (0, -6.6), (0, 7.3))
    for i in range(4):
        f.smd(str(i + 1), -3.0 + 2.0 * i, -3.85, 1.5, 3.0)
    f.smd("MP", -5.2, 3.85, 1.5, 3.4)
    f.smd("MP", 5.2, 3.85, 1.5, 3.4)
    f.rect(-6.0, -3.52, 6.0, 5.68, "F.Fab", 0.1)
    f.line(-6.1, -3.6, -6.1, 1.8, "F.SilkS", 0.12)
    f.line(6.1, -3.6, 6.1, 1.8, "F.SilkS", 0.12)
    f.line(-6.1, -3.6, -4.1, -3.6, "F.SilkS", 0.12)
    f.line(4.1, -3.6, 6.1, -3.6, "F.SilkS", 0.12)
    f.line(-4.1, 5.8, 4.1, 5.8, "F.SilkS", 0.12)
    f.circle(-4.6, -5.0, 0.2, "F.SilkS", 0.2)   # pin 1 marker
    f.rect(-6.5, -5.6, 6.5, 6.2, "F.CrtYd", 0.05)
    f.save()


if __name__ == "__main__":
    hotswap()
    grove()
    print("wrote keypad.pretty")
