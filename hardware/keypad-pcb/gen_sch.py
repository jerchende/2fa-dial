#!/usr/bin/env python3
"""Generate keypad_pcb.kicad_sch from design.py.

Every pin gets a short wire stub that ends in a net label (signals) or a power
symbol (GND, +5V, +3V3). Symbols are copied from the KiCad libraries.
"""
import copy
import math
import os
import sys
import uuid

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design as D
from sexpr import Q, parse, dump, find, first

HERE = os.path.dirname(os.path.abspath(__file__))
SYMDIR = os.environ.get(
    "KICAD_SYMBOL_DIR", "/Applications/KiCad/KiCad.app/Contents/SharedSupport/symbols")
NS = uuid.UUID("6f1d2c1e-7a55-4a3b-9c2e-2fa0d1a1c0de")
STUB = 2.54


def uid(name):
    return Q(str(uuid.uuid5(NS, name)))


ROOT = uid("root")
_libs = {}


def lib_symbol(lib, name):
    """Return a flattened copy of a library symbol named 'lib:name'."""
    if lib not in _libs:
        tree = parse(open(os.path.join(SYMDIR, lib + ".kicad_sym")).read())
        _libs[lib] = {s[1]: s for s in find(tree, "symbol")}
    src = _libs[lib][name]
    ext = first(src, "extends")
    if ext:
        base = copy.deepcopy(_libs[lib][ext[1]])
        own = {p[1]: p for p in find(src, "property")}
        out = []
        for c in base:
            if isinstance(c, list) and c[0] == "property" and c[1] in own:
                out.append(copy.deepcopy(own.pop(c[1])))
            elif isinstance(c, list) and c[0] == "symbol":
                c[1] = Q(name + c[1][len(ext[1]):])
                out.append(c)
            else:
                out.append(c)
        out[2:2] = [copy.deepcopy(p) for p in own.values()]
        sym = out
    else:
        sym = copy.deepcopy(src)
    sym[1] = Q(lib + ":" + name)
    return sym


def pins_of(sym):
    res = []
    for unit in find(sym, "symbol"):
        for p in find(unit, "pin"):
            at = first(p, "at")
            res.append(dict(number=str(first(p, "number")[1]), type=p[1],
                            x=float(at[1]), y=float(at[2]), angle=int(float(at[3]))))
    return res


def rot(x, y, angle):
    """Rotate a library point (y up) counter-clockwise, return sheet offset."""
    a = math.radians(angle)
    rx = x * math.cos(a) - y * math.sin(a)
    ry = x * math.sin(a) + y * math.cos(a)
    return round(rx, 4), round(-ry, 4)


def effects(size=1.27, justify=None, hide=False):
    e = ["effects", ["font", ["size", size, size]]]
    if justify:
        e.append(["justify"] + justify)
    if hide:
        e.append(["hide", "yes"])
    return e


def prop(name, value, x, y, angle=0, hide=False, justify=None):
    p = ["property", Q(name), Q(value), ["at", x, y, angle]]
    if hide:
        p.append(["hide", "yes"])
    p += [["show_name", "no"], ["do_not_autoplace", "no"], effects(justify=justify)]
    return p


def instance(sym, lib_id, ref, value, x, y, angle=0, footprint="", lcsc="",
             in_bom=True, on_board=True, in_pos=True, dnp=False, hide_ref=False):
    yn = lambda b: "yes" if b else "no"
    node = ["symbol", ["lib_id", Q(lib_id)], ["at", x, y, angle], ["unit", 1],
            ["body_style", 1], ["exclude_from_sim", "no"], ["in_bom", yn(in_bom)],
            ["on_board", yn(on_board)], ["in_pos_files", yn(in_pos)], ["dnp", yn(dnp)],
            ["uuid", uid("sym:" + ref)]]
    libprops = {p[1]: p for p in find(sym, "property")}

    def place(name, value, hide=None):
        lp = libprops.get(name)
        px, py, pa = (0.0, 0.0, 0)
        just = None
        hidden = False
        if lp is not None:
            at = first(lp, "at")
            px, py, pa = float(at[1]), float(at[2]), int(float(at[3]))
            eff = first(lp, "effects")
            j = first(eff, "justify") if eff else None
            just = list(j[1:]) if j else None
            hidden = first(lp, "hide") is not None or (eff and first(eff, "hide") is not None)
        dx, dy = rot(px, py, angle)
        if angle in (90, 270):
            pa = 0
        return prop(name, value, round(x + dx, 4), round(y + dy, 4), pa,
                    hidden if hide is None else hide, just)

    node.append(place("Reference", ref, hide=True if hide_ref else None))
    node.append(place("Value", value))
    node.append(place("Footprint", footprint, hide=True))
    node.append(place("Datasheet", libprops["Datasheet"][2] if "Datasheet" in libprops else "",
                      hide=True))
    node.append(place("Description",
                      libprops["Description"][2] if "Description" in libprops else "", hide=True))
    if lcsc:
        node.append(prop("LCSC", lcsc, x, y, 0, hide=True))
    for p in pins_of(sym):
        node.append(["pin", Q(p["number"]), ["uuid", uid("pin:%s:%s" % (ref, p["number"]))]])
    node.append(["instances", ["project", Q(D.PROJECT),
                               ["path", Q("/" + ROOT), ["reference", Q(ref)], ["unit", 1]]]])
    return node


def wire(x1, y1, x2, y2):
    return ["wire", ["pts", ["xy", x1, y1], ["xy", x2, y2]],
            ["stroke", ["width", 0], ["type", "default"]],
            ["uuid", uid("wire:%s,%s,%s,%s" % (x1, y1, x2, y2))]]


# stub direction -> (label angle, label justify)
LABEL = {(-1, 0): (180, ["right", "bottom"]), (1, 0): (0, ["left", "bottom"]),
         (0, -1): (90, ["left", "bottom"]), (0, 1): (270, ["right", "bottom"])}
# stub direction -> symbol rotation so that the power symbol points away from the pin
ROT_UP_SYMBOL = {(0, -1): 0, (0, 1): 180, (-1, 0): 90, (1, 0): 270}     # +5V, +3V3, PWR_FLAG
ROT_DOWN_SYMBOL = {(0, 1): 0, (0, -1): 180, (-1, 0): 270, (1, 0): 90}   # GND


def build():
    used = {}
    items = []
    pwr_count = [0]

    def use(lib, name):
        key = lib + ":" + name
        if key not in used:
            used[key] = lib_symbol(lib, name)
        return used[key]

    def power(net, x, y, d):
        pwr_count[0] += 1
        sym = use("power", net)
        table = ROT_DOWN_SYMBOL if net == "GND" else ROT_UP_SYMBOL
        items.append(instance(sym, "power:" + net, "#PWR%02d" % pwr_count[0], net, x, y,
                              table[d], in_bom=False, in_pos=False, hide_ref=True))

    def attach(net, ex, ey, d, tag):
        """Draw a stub from a pin end (ex, ey) in direction d and name the net."""
        sx, sy = round(ex + d[0] * STUB, 4), round(ey + d[1] * STUB, 4)
        items.append(wire(ex, ey, sx, sy))
        if net in D.POWER_NETS and d[0] == 0:
            power(net, sx, sy, d)
        elif net in D.POWER_NETS:
            # sideways power connections read better as a global label; KiCad
            # joins it with the power symbols of the same name
            ang = 180 if d[0] < 0 else 0
            items.append(["global_label", Q(net), ["shape", "passive"], ["at", sx, sy, ang],
                          effects(justify=["right"] if d[0] < 0 else ["left"]),
                          ["uuid", uid("glabel:" + tag)]])
        else:
            ang, just = LABEL[d]
            items.append(["label", Q(net), ["at", sx, sy, ang], effects(justify=just),
                          ["uuid", uid("label:" + tag)]])

    for part in D.PARTS:
        sym = use(part["lib"], part["sym"])
        x, y = part["at"]
        fl = part["flags"]
        mech = fl.get("mechanical", False)
        dnp = fl.get("dnp", False)
        items.append(instance(sym, part["lib"] + ":" + part["sym"], part["ref"], part["value"],
                              x, y, 0, part["footprint"], part["lcsc"],
                              in_bom=not (mech or dnp), in_pos=not (mech or dnp), dnp=dnp))
        for p in pins_of(sym):
            ex, ey = round(x + p["x"], 4), round(y - p["y"], 4)
            if p["number"] not in part["pins"]:
                raise SystemExit("%s: pin %s has no net assignment" % (part["ref"], p["number"]))
            net = part["pins"][p["number"]]
            if net is D.NC:
                if p["type"] != "no_connect":
                    items.append(["no_connect", ["at", ex, ey],
                                  ["uuid", uid("nc:%s:%s" % (part["ref"], p["number"]))]])
                continue
            d = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}[p["angle"]]
            attach(net, ex, ey, d, "%s:%s" % (part["ref"], p["number"]))

    for ref, net, (x, y) in D.FLAGS:
        sym = use("power", "PWR_FLAG")
        items.append(instance(sym, "power:PWR_FLAG", ref, "PWR_FLAG", x, y, 0,
                              in_bom=False, in_pos=False, hide_ref=True))
        attach(net, x, y, (0, 1), ref)

    notes = [
        ("Grove socket J1, looking into the opening with the latch on top:\n"
         "left to right GND, +5V, SDA (M5Dial G13), SCL (G15) - the Grove I2C order",
         (30.48, 30.48)),
        ("MCP23017 at address 0x20 (A0..A2 = GND). GPA7/GPB7 are output-only\n"
         "and stay unused: keys 1..7 = GPA0..GPA6, keys 8..9 = GPB0..GPB1.", (132.08, 30.48)),
        ("Keys: Kailh hot-swap sockets for MX switches, each key to its own\n"
         "MCP23017 input against GND (internal pull-ups, no matrix).", (210.82, 30.48)),
        ("Key LEDs: second Grove socket J3 (M5Dial PORT.B), outer contact = data (G1).\n"
         "U3 lifts the 3.3 V data to 5 V; R3 keeps the LEDs dark without a cable.\n"
         "Chain order (LED index 0..8): keys %s." % ", ".join(str(k) for k in D.LED_CHAIN),
         (30.48, 144.78)),
    ]
    for i, (txt, (x, y)) in enumerate(notes):
        items.append(["text", Q(txt), ["exclude_from_sim", "no"], ["at", x, y, 0],
                      effects(justify=["left", "bottom"]), ["uuid", uid("text:%d" % i)]])

    sch = ["kicad_sch", ["version", 20260101], ["generator", Q("eeschema")],
           ["generator_version", Q("10.0")], ["uuid", ROOT], ["paper", Q("A3")],
           ["title_block", ["title", Q(D.TITLE)], ["rev", Q(D.REV)]],
           ["lib_symbols"] + [used[k] for k in sorted(used)]]
    sch += items
    sch += [["sheet_instances", ["path", Q("/"), ["page", Q("1")]]], ["embedded_fonts", "no"]]
    return sch


if __name__ == "__main__":
    out = os.path.join(HERE, D.PROJECT + ".kicad_sch")
    with open(out, "w") as f:
        f.write(dump(build()) + "\n")
    print("wrote", out)
