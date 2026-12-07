#!/usr/bin/env python3
"""Generate keypad_pcb.kicad_pcb from the schematic netlist and design.py.

Run with the Python interpreter bundled with KiCad (it provides pcbnew):
    kicad-python gen_pcb.py <netlist.net>
"""
import math
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design as D
import router as R
from sexpr import parse, find, first

HERE = os.path.dirname(os.path.abspath(__file__))
FPDIR = os.environ.get(
    "KICAD_FOOTPRINT_DIR", "/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints")
OX, OY = D.ORIGIN
SIG_W, PWR_W = 0.25, 0.5
LAYER = {R.F: pcbnew.F_Cu, R.B: pcbnew.B_Cu}


def mm(v):
    return pcbnew.FromMM(float(v))


def pt(x, y):
    return pcbnew.VECTOR2I(mm(x + OX), mm(y + OY))


def rel(v):
    return (pcbnew.ToMM(v.x) - OX, pcbnew.ToMM(v.y) - OY)


def snap(v):
    return round(v / R.G) * R.G


# ---------------------------------------------------------------- netlist ---
def read_netlist(path):
    tree = parse(open(path).read())
    comps = {}
    for c in find(first(tree, "components"), "comp"):
        ref = str(first(c, "ref")[1])
        lcsc = ""
        for p in find(c, "property"):
            if str(first(p, "name")[1]) == "LCSC":
                lcsc = str(first(p, "value")[1])
        fields = {}
        for f in find(first(c, "fields") or [], "field"):
            if len(f) > 2:
                fields[str(first(f, "name")[1])] = str(f[2])
        comps[ref] = dict(value=str(first(c, "value")[1]), footprint=str(first(c, "footprint")[1]),
                          tstamp=str(first(c, "tstamps")[1]), lcsc=lcsc, fields=fields)
    nets, padnet = {}, {}
    for n in find(first(tree, "nets"), "net"):
        name = str(first(n, "name")[1])
        nodes = [(str(first(x, "ref")[1]), str(first(x, "pin")[1])) for x in find(n, "node")]
        nets[name] = nodes
        for node in nodes:
            padnet[node] = name
    return comps, nets, padnet


# -------------------------------------------------------------- placement ---
def load_fp(board, comps, ref):
    lib, name = comps[ref]["footprint"].split(":")
    libdir = os.path.join(HERE, "keypad.pretty") if lib == "keypad" else os.path.join(FPDIR, lib + ".pretty")
    fp = pcbnew.FootprintLoad(libdir, name)
    if fp is None:
        raise SystemExit("footprint not found: " + comps[ref]["footprint"])
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    fp.SetReference(ref)
    fp.SetValue(comps[ref]["value"])
    fp.SetPath(pcbnew.KIID_PATH("/" + comps[ref]["tstamp"]))
    fp.SetSheetname("/")
    fp.SetSheetfile(D.PROJECT + ".kicad_sch")
    for key, value in comps[ref]["fields"].items():   # keep PCB and schematic fields in step
        if key in ("Footprint", "Reference", "Value") or not value:
            continue
        fp.SetField(key, value)
        f = fp.GetField(key)
        if f is not None:
            f.SetVisible(False)
    fp.Reference().SetVisible(False)   # designators would not fit between the pads
    board.Add(fp)
    return fp


def pads_of(fp):
    """pad number -> list of board-relative centres (mm)."""
    out = {}
    for p in fp.Pads():
        out.setdefault(p.GetNumber(), []).append(rel(p.GetPosition()))
    return out


def place(fp, x, y, bottom, ok=None, rots=(0, 90, 180, 270)):
    """Put a footprint at (x, y); try rotations until ok(pads) holds."""
    fp.SetPosition(pt(x, y))
    if bottom:
        fp.Flip(pt(x, y), pcbnew.FLIP_DIRECTION_TOP_BOTTOM)   # mirrors x in top view
    for rot in rots:
        fp.SetOrientationDegrees(rot)
        if ok is None or ok(pads_of(fp)):
            return rot
    raise SystemExit("no valid rotation for " + fp.GetReference())


def near(a, b, tol=0.01):
    return abs(a[0] - b[0]) < tol and abs(a[1] - b[1]) < tol


def place_all(board, comps):
    fps = {ref: load_fp(board, comps, ref) for ref in sorted(comps)}

    # keys: socket on the bottom, pins of the switch at (-3.81,-2.54) and (2.54,-5.08)
    for n in range(1, 10):
        kx, ky = D.key_center(n)
        fp = fps["SW%d" % n]
        want = sorted([(kx - 3.81, ky - 2.54), (kx + 2.54, ky - 5.08), (kx, ky),
                       (kx - 5.08, ky), (kx + 5.08, ky)])

        def holes_match(_pads, fp=fp, want=want):
            holes = sorted(rel(p.GetPosition()) for p in fp.Pads()
                           if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH)
            return all(near(a, b) for a, b in zip(holes, want))

        place(fp, kx - 0.635, ky - 3.81, True, holes_match, rots=(0, 180))

    # MCP23017: long axis along x, GPA pins (21..27) towards the keys
    ux, uy = snap(-12.7), snap(-35.56)
    place(fps["U1"], ux, uy, True, lambda p: abs(p["21"][0][1] - p["27"][0][1]) < 0.01 and p["21"][0][1] > p["1"][0][1])
    up = pads_of(fps["U1"])
    x9, x10, x14 = up["9"][0][0], up["10"][0][0], up["14"][0][0]
    s = 1.0 if x14 > x9 else -1.0
    mid = (x9 + x10) / 2.0
    ry = snap(-43.18)
    place(fps["C3"], mid, ry, True, lambda p: abs(p["1"][0][0] - x9) < abs(p["2"][0][0] - x9),
          rots=(0, 180))
    x12, x13 = up["12"][0][0], up["13"][0][0]
    place(fps["R2"], mid + s * 3.175, ry, True,
          lambda p: abs(p["2"][0][0] - x12) <= abs(p["1"][0][0] - x12), rots=(0, 180))
    place(fps["R1"], mid + s * 6.35, ry, True,
          lambda p: abs(p["2"][0][0] - x13) < abs(p["1"][0][0] - x13), rots=(0, 180))

    # a row of small parts between the sockets and the keys:
    # regulator (input to the right), bulk capacitor, LED level shifter
    row = snap(-30.1625)
    place(fps["C2"], snap(0.0), row, True, rots=(90,))
    place(fps["U2"], snap(3.175), row, True, lambda p: p["3"][0][0] > p["2"][0][0])
    place(fps["C1"], snap(6.35), row, True, rots=(90,))
    place(fps["C14"], snap(8.5725), row, True, rots=(90,))
    place(fps["C13"], snap(10.4775), row, True, rots=(90,))
    # level shifter: output and supply pins towards the keys' side of the chain (left)
    place(fps["U3"], snap(13.335), row, True,
          lambda p: abs(p["1"][0][0] - p["3"][0][0]) < 0.01 and p["4"][0][0] < p["2"][0][0])
    place(fps["R3"], snap(16.51), row, True, rots=(90,))

    # Grove sockets: opening towards the rear edge, pin 1 (GND) on the left in top view
    for ref, x in (("J1", D.GROVE_X["J1"]), ("J3", D.GROVE_X["J3"])):
        place(fps[ref], snap(x), snap(-39.6875), True,
              lambda p: p["MP"][0][1] < p["1"][0][1] and p["1"][0][0] < p["4"][0][0])

    # key LEDs shine up through a cutout at the front of each key; the data
    # runs left to right in rows 1 and 3 and right to left in row 2
    for pos, key in enumerate(D.LED_CHAIN):
        kx, ky = D.key_center(key)
        lx, ly = kx + D.LED_OFFSET[0], ky + D.LED_OFFSET[1]
        nxt = D.key_center(D.LED_CHAIN[pos + 1 if pos + 1 < len(D.LED_CHAIN) else pos - 1])
        flow = (nxt[0] - kx) if pos + 1 < len(D.LED_CHAIN) else (kx - nxt[0])
        if abs(flow) < 0.01:          # end of a row: keep the direction of that row
            prev = D.key_center(D.LED_CHAIN[pos - 1])
            flow = kx - prev[0]
        place(fps["D%d" % key], lx, ly, True,
              lambda p, flow=flow: (p["4"][0][0] - p["2"][0][0]) * flow > 0, rots=(0, 180))
        # decoupling capacitor on the side of the LED's supply pin
        side = 1.0 if pads_of(fps["D%d" % key])["3"][0][0] > lx else -1.0
        place(fps["C%d" % (3 + key)], kx + side * D.LED_CAP_OFFSET[0], ky + D.LED_CAP_OFFSET[1], True,
              rots=(90,))

    # debug header pads, pin 1 on the left
    place(fps["J2"], snap(20.32), snap(-30.48), True,
          lambda p: near(p["5"][0], (snap(20.32) + 10.16, snap(-30.48))))

    for k, (hx, hy) in enumerate(D.MOUNT_HOLES):
        place(fps["H%d" % (k + 1)], hx, hy, False, rots=(0,))

    # small two-pad parts: thermal relief on their ground pad, so that both
    # pads heat up alike in the reflow oven and the part does not stand up
    for ref, fp in fps.items():
        if ref[0] in "CR":
            for p in fp.Pads():
                p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    fps["J2"].SetDNP(True)
    fps["J2"].SetExcludedFromBOM(True)
    fps["J2"].SetExcludedFromPosFiles(True)
    for k in range(4):
        fps["H%d" % (k + 1)].SetExcludedFromBOM(True)
        fps["H%d" % (k + 1)].SetExcludedFromPosFiles(True)
    return fps


# ---------------------------------------------------------------- routing ---
class Net:
    def __init__(self, name, width):
        self.name, self.hw = name, width / 2.0
        self.paths = []          # node paths
        self.nodes = set()       # all nodes on the routed tree


def pad_nodes(pad):
    """Grid nodes inside a pad, per layer."""
    bb = pad.GetBoundingBox()
    x1, y1 = rel(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop()))
    x2, y2 = rel(pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()))
    layers = [l for l, kl in LAYER.items() if pad.IsOnLayer(kl)]
    nodes = []
    for i in range(int(math.ceil((x1 + 0.06) / R.G)), int(math.floor((x2 - 0.06) / R.G)) + 1):
        for j in range(int(math.ceil((y1 + 0.06) / R.G)), int(math.floor((y2 - 0.06) / R.G)) + 1):
            for l in layers:
                nodes.append((i, j, l))
    cx, cy = rel(pad.GetPosition())
    nodes.sort(key=lambda n: abs(n[0] * R.G - cx) + abs(n[1] * R.G - cy))
    return nodes


def build_router(board, fps):
    rt = R.Router(D.BOARD_X, D.BOARD_Y, D.CORNER_R)
    both = (R.F, R.B)
    for fp in fps.values():
        for p in fp.Pads():
            x, y = rel(p.GetPosition())
            net = p.GetNetname() or None
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                rt.add_circle(both, x, y, pcbnew.ToMM(p.GetDrillSize().x) / 2.0, None, R.HOLE_CLR)
                continue
            bb = p.GetBoundingBox()
            x1, y1 = rel(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop()))
            x2, y2 = rel(pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()))
            layers = [l for l, kl in LAYER.items() if p.IsOnLayer(kl)]
            rt.add_rect(layers, x1, y1, x2, y2, net, smd=True)   # no via in or at any pad
    for n in range(1, 10):            # no tracks between the holes of a switch
        kx, ky = D.key_center(n)
        rt.add_rect((R.F,), kx - 6.3, ky - 6.9, kx + 6.3, ky + 2.3, None)
        rt.add_rect((R.B,), kx - 0.635 - 5.0, ky - 3.81 - 2.9, kx - 0.635 + 5.0, ky - 3.81 + 2.9, None)
        rt.add_rect((R.B,), kx - 6.3, ky - 2.3, kx + 6.3, ky + 2.3, None)
        # LED cutout: nothing within reach of the milled edge
        lx, ly = kx + D.LED_OFFSET[0], ky + D.LED_OFFSET[1]
        rt.add_rect(both, lx - 2.05, ly - 1.85, lx + 2.05, ly + 1.85, None)
    for hx, hy in D.MOUNT_HOLES:      # keep tracks out from under the screw heads
        rt.add_circle(both, hx, hy, 3.3, None, R.HOLE_CLR)
    return rt


def route_net(rt, net, pads):
    """Connect all pads of a net as a tree; pads are ordered nearest-first."""
    todo = list(pads)
    first_pad = todo.pop(0)
    net.nodes.update(pad_nodes(first_pad))
    pos = lambda p: rel(p.GetPosition())
    while todo:
        done_pts = [(n[0] * R.G, n[1] * R.G) for n in net.nodes]
        todo.sort(key=lambda p: min(abs(pos(p)[0] - q[0]) + abs(pos(p)[1] - q[1]) for q in done_pts))
        pad = todo.pop(0)
        src = pad_nodes(pad)
        path = rt.route(net.name, net.hw, src, targets=net.nodes)
        if path is None:
            raise SystemExit("could not route %s to %s pad %s" % (
                net.name, pad.GetParentFootprint().GetReference(), pad.GetNumber()))
        net.paths.append(path)
        net.nodes.update(path)
        net.nodes.update(src)


def emit(board, rt, net, netinfo):
    """Chamfer, add to the board and register as obstacles."""
    keep = {R.F: set(), R.B: set()}
    for path in net.paths:
        for n in (path[0], path[-1]):
            keep[n[2]].add((n[0] * R.G, n[1] * R.G))
    segs, vias = [], set()
    for path in net.paths:
        lines, vs = R.polylines(path)
        vias.update(vs)
        for v in vs:
            keep[R.F].add(v)
            keep[R.B].add(v)
        for layer, pts in lines:
            pts = R.chamfer(rt, layer, pts, net.name, net.hw, keep[layer])
            for a, b in zip(pts, pts[1:]):
                segs.append((layer, a, b))
    for layer, a, b in segs:
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(pt(*a))
        t.SetEnd(pt(*b))
        t.SetWidth(mm(net.hw * 2))
        t.SetLayer(LAYER[layer])
        t.SetNet(netinfo)
        board.Add(t)
        rt.add_seg(layer, a[0], a[1], b[0], b[1], net.hw, net.name)
    for v in vias:
        add_via(board, rt, v, net.name, netinfo)
    return len(segs), len(vias)


def add_via(board, rt, v, name, netinfo):
    via = pcbnew.PCB_VIA(board)
    via.SetViaType(pcbnew.VIATYPE_THROUGH)
    via.SetPosition(pt(*v))
    via.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
    try:
        via.SetWidth(pcbnew.F_Cu, mm(R.VIA_R * 2))
    except TypeError:
        via.SetWidth(mm(R.VIA_R * 2))
    via.SetDrill(mm(R.VIA_DRILL))
    via.SetNet(netinfo)
    board.Add(via)
    rt.add_via(int(round(v[0] / R.G)), int(round(v[1] / R.G)), name)


STITCHED = set()   # (ref, pad number) that already have their ground via


def stitch_ground(board, rt, fps, netinfo, only=None):
    """Tie every GND SMD pad to both planes with a short track and a via.

    With only=<reference prefixes> just those parts are done (and no via grid);
    used to give the LED ground pads their via before the tracks crowd them.
    """
    count = 0
    for ref in sorted(fps):
        if only and not ref.startswith(only):
            continue
        for p in fps[ref].Pads():
            if p.GetNetname() != "GND" or p.GetAttribute() != pcbnew.PAD_ATTRIB_SMD:
                continue
            if (ref, p.GetNumber(), p.GetPosition().x) in STITCHED:
                continue
            STITCHED.add((ref, p.GetNumber(), p.GetPosition().x))
            net = Net("GND", PWR_W)
            src = pad_nodes(p)
            path = rt.route("GND", net.hw, src,
                            target_fn=lambda i, j, l: rt.vias.get((i, j)) == "GND" or rt.via_ok(i, j, "GND"),
                            allow_via=False, max_cost=120)
            if path is None:
                # hemmed in: run a proper track (vias allowed) to the nearest ground via
                targets = {(i, j, l) for (i, j), n in rt.vias.items() if n == "GND" for l in (R.F, R.B)}
                path = rt.route("GND", net.hw, src, targets=targets)
                if path is None:
                    raise SystemExit("no ground connection for %s pad %s" % (ref, p.GetNumber()))
                net.paths.append(path)
                nseg, nvia = emit(board, rt, net, netinfo)
                count += nvia
                print("  ground: routed %s pad %s to a via (%d segments)" % (ref, p.GetNumber(), nseg))
                continue
            if len(path) > 1:
                net.paths.append(path)
                emit(board, rt, net, netinfo)
            end = path[-1]
            if (end[0], end[1]) not in rt.vias:
                add_via(board, rt, (end[0] * R.G, end[1] * R.G), "GND", netinfo)
                count += 1
    if only:
        return count
    # a coarse grid of extra vias keeps the two planes tied together everywhere
    step = int(round(7.62 / R.G))
    for i in range(rt.i0 - rt.i0 % step, rt.i1, step):
        for j in range(rt.j0 - rt.j0 % step, rt.j1, step):
            if rt.via_ok(i, j, "GND"):
                add_via(board, rt, (i * R.G, j * R.G), "GND", netinfo)
                count += 1
    # the tracks in the electronics strip cut the bottom plane into pockets;
    # a finer grid there gives every pocket its own way to the top plane
    fine = int(round(1.905 / R.G))
    j_end = int(round((-D.KEY_PITCH - 9.0) / R.G))
    for i in range(rt.i0 - rt.i0 % fine, rt.i1, fine):
        for j in range(rt.j0 - rt.j0 % fine, j_end, fine):
            if (i % step or j % step) and rt.via_ok(i, j, "GND"):
                add_via(board, rt, (i * R.G, j * R.G), "GND", netinfo)
                count += 1
    return count


# ----------------------------------------------------------------- extras ---
def outline(board):
    (x1, x2), (y1, y2), r = D.BOARD_X, D.BOARD_Y, D.CORNER_R
    k = r * (1 - math.sqrt(0.5))

    def shape():
        s = pcbnew.PCB_SHAPE(board)
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        board.Add(s)
        return s

    for a, b in (((x1 + r, y1), (x2 - r, y1)), ((x2, y1 + r), (x2, y2 - r)),
                 ((x2 - r, y2), (x1 + r, y2)), ((x1, y2 - r), (x1, y1 + r))):
        s = shape()
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(pt(*a))
        s.SetEnd(pt(*b))
    for a, m, b in (((x1, y1 + r), (x1 + k, y1 + k), (x1 + r, y1)),
                    ((x2 - r, y1), (x2 - k, y1 + k), (x2, y1 + r)),
                    ((x2, y2 - r), (x2 - k, y2 - k), (x2 - r, y2)),
                    ((x1 + r, y2), (x1 + k, y2 - k), (x1, y2 - r))):
        s = shape()
        s.SetShape(pcbnew.SHAPE_T_ARC)
        s.SetArcGeometry(pt(*a), pt(*m), pt(*b))


def text(board, s, x, y, layer, size=1.0, angle=0):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(s)
    t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(max(0.15, size * 0.15)))   # JLCPCB prints lines from 0.15 mm
    t.SetPosition(pt(x, y))
    t.SetTextAngleDegrees(angle)
    if layer == pcbnew.B_SilkS:
        t.SetMirrored(True)
    board.Add(t)


def zones(board, netinfo):
    (x1, x2), (y1, y2) = D.BOARD_X, D.BOARD_Y
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(netinfo)
        z.SetZoneName("GND")
        o = z.Outline()
        o.NewOutline()
        for x, y in ((x1, y1), (x2, y1), (x2, y2), (x1, y2)):
            o.Append(mm(x + OX), mm(y + OY))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
        z.SetLocalClearance(mm(0.3))
        z.SetMinThickness(mm(0.25))
        z.SetThermalReliefGap(mm(0.3))
        z.SetThermalReliefSpokeWidth(mm(0.4))
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        board.Add(z)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())


def main(netlist):
    comps, nets, padnet = read_netlist(netlist)
    out = os.path.join(HERE, D.PROJECT + ".kicad_pcb")
    if os.path.exists(out):
        os.remove(out)
    board = pcbnew.NewBoard(out)
    ds = board.GetDesignSettings()
    print("project rules: edge clearance %.2f mm, min clearance %.2f mm" % (
        pcbnew.ToMM(ds.m_CopperEdgeClearance), pcbnew.ToMM(ds.m_MinClearance)))

    netinfo = {}
    for name in sorted(nets):
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        netinfo[name] = ni

    fps = place_all(board, comps)
    for ref, fp in fps.items():
        for p in fp.Pads():
            name = padnet.get((ref, p.GetNumber()))
            if name:
                p.SetNet(netinfo[name])
    rt = build_router(board, fps)
    order = [("+3V3", PWR_W), ("+5V", PWR_W), ("/SDA", SIG_W), ("/SCL", SIG_W), ("/LED_IN", SIG_W)]
    order += [("/LED_D%d" % n, SIG_W) for n in range(1, len(D.LED_CHAIN) + 1)]
    order += [("/KEY%d" % n, SIG_W) for n in (8, 9, 1, 2, 3, 4, 5, 6, 7)]
    # the decoupling capacitor's ground goes straight to the chip's ground pin,
    # before the supply tracks can wall that pin off from the ground plane
    link = Net("GND", PWR_W)
    route_net(rt, link, [p for p in fps["U1"].Pads() if p.GetNumber() == "10"] +
              [p for p in fps["C3"].Pads() if p.GetNetname() == "GND"])
    emit(board, rt, link, netinfo["GND"])
    led_vias = stitch_ground(board, rt, fps, netinfo["GND"], only="D")
    for name, width in order:
        pads = [p for ref in sorted(fps) for p in fps[ref].Pads() if p.GetNetname() == name]
        net = Net(name, width)
        route_net(rt, net, pads)
        nseg, nvia = emit(board, rt, net, netinfo[name])
        print("  routed %-6s %2d pads, %3d segments, %d vias" % (name, len(pads), nseg, nvia))
    print("  ground: %d stitching vias" % (led_vias + stitch_ground(board, rt, fps, netinfo["GND"])))

    outline(board)
    for n in range(1, 10):
        kx, ky = D.key_center(n)
        text(board, str(n), kx, ky + 8.35, pcbnew.F_SilkS, 1.2)
    text(board, "%s  rev %s" % (D.TITLE, D.REV), 0, D.BOARD_Y[0] + 2.2, pcbnew.F_SilkS, 1.2)
    jp = pads_of(fps["J2"])
    for num, label in (("1", "5V"), ("2", "3V3"), ("3", "GND"), ("4", "SDA"), ("5", "SCL")):
        x, y = jp[num][0]
        text(board, label, x, y + 2.0, pcbnew.B_SilkS, 0.8)
        text(board, label, x, y + 2.0, pcbnew.F_SilkS, 0.8)
    for ref, labels, name in (("J1", ("GND", "5V", "SDA", "SCL"), "PORT A  I2C"),
                              ("J3", ("GND", "5V", "", "LED"), "PORT B  LED")):
        gp = pads_of(fps[ref])
        for num, label in zip("1234", labels):
            x, y = gp[num][0]
            if label:
                text(board, label, x, y + 2.85, pcbnew.B_SilkS, 0.8, 90)
        cx = (gp["1"][0][0] + gp["4"][0][0]) / 2.0
        text(board, name, cx, gp["1"][0][1] - 2.6, pcbnew.F_SilkS, 1.0)
    # bottom side: which Dial port each socket belongs to, next to the socket
    ax = pads_of(fps["J1"])["MP"][0][0]
    ax = min(q[0] for q in pads_of(fps["J1"])["MP"]) - 1.9
    text(board, "PORT A", ax, -40.0, pcbnew.B_SilkS, 1.0, 90)
    text(board, "I2C", ax - 1.5, -40.0, pcbnew.B_SilkS, 1.0, 90)
    text(board, "PORT B", 30.0, -36.8, pcbnew.B_SilkS, 1.0)
    text(board, "LED", 30.0, -35.2, pcbnew.B_SilkS, 1.0)

    zones(board, netinfo["GND"])
    board.BuildConnectivity()
    print("unconnected:", board.GetConnectivity().GetUnconnectedCount(True))
    pcbnew.SaveBoard(out, board)
    print("wrote", out)


if __name__ == "__main__":
    main(sys.argv[1])
