#!/usr/bin/env python3
"""Check the saved board against the design intent (run with KiCad's Python).

Independent of the generator: it only reads keypad_pcb.kicad_pcb.
"""
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design as D

HERE = os.path.dirname(os.path.abspath(__file__))
OX, OY = D.ORIGIN
errors = []


def check(ok, msg):
    if not ok:
        errors.append(msg)


def rel(v):
    return (round(pcbnew.ToMM(v.x) - OX, 3), round(pcbnew.ToMM(v.y) - OY, 3))


board = pcbnew.LoadBoard(os.path.join(HERE, D.PROJECT + ".kicad_pcb"))
fps = {fp.GetReference(): fp for fp in board.Footprints()}


def nets(ref):
    return {p.GetNumber(): p.GetNetname() for p in fps[ref].Pads() if p.GetNumber()}


def pos(ref, num):
    return [rel(p.GetPosition()) for p in fps[ref].Pads() if p.GetNumber() == num][0]


# keys: holes where an MX switch needs them, one pad to its own MCP23017 input
mcp = nets("U1")
key_pin = {1: "21", 2: "22", 3: "23", 4: "24", 5: "25", 6: "26", 7: "27", 8: "1", 9: "2"}
for n in range(1, 10):
    kx, ky = D.key_center(n)
    fp = fps["SW%d" % n]
    check(fp.GetLayer() == pcbnew.B_Cu, "SW%d is not on the bottom side" % n)
    holes = sorted((rel(p.GetPosition()), round(pcbnew.ToMM(p.GetDrillSize().x), 2))
                   for p in fp.Pads() if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH)
    want = sorted([((round(kx - 3.81, 3), round(ky - 2.54, 3)), 3.0),
                   ((round(kx + 2.54, 3), round(ky - 5.08, 3)), 3.0),
                   ((round(kx, 3), round(ky, 3)), 4.0),
                   ((round(kx - 5.08, 3), round(ky, 3)), 1.75),
                   ((round(kx + 5.08, 3), round(ky, 3)), 1.75)])
    check(holes == want, "SW%d holes %r" % (n, holes))
    sw = nets("SW%d" % n)
    check(sorted(sw.values()) == sorted(["/KEY%d" % n, "GND"]), "SW%d nets %r" % (n, sw))
    check(mcp[key_pin[n]] == "/KEY%d" % n, "key %d is not on MCP23017 pin %s" % (n, key_pin[n]))
    # the pad next to each switch pin must be the one KiCad connects to it
    for num in ("1", "2"):
        px, py = pos("SW%d" % n, num)
        check(abs(py - (ky - 5.08)) < 0.01 or abs(py - (ky - 2.54)) < 0.01, "SW%d pad %s y" % (n, num))

check(mcp["28"].startswith("unconnected") and mcp["8"].startswith("unconnected"),
      "GPA7/GPB7 must stay unused (output-only pins)")
for pin, net in (("9", "+3V3"), ("10", "GND"), ("12", "/SCL"), ("13", "/SDA"),
                 ("15", "GND"), ("16", "GND"), ("17", "GND"), ("18", "+3V3")):
    check(mcp[pin] == net, "U1 pin %s is %s, expected %s" % (pin, mcp[pin], net))
check(nets("U2") == {"1": "GND", "2": "+3V3", "3": "+5V"}, "U2 nets %r" % nets("U2"))

# Grove socket: opening at the rear edge; seen from the top GND is the leftmost pin
j1 = nets("J1")
order = sorted(("1", "2", "3", "4"), key=lambda k: pos("J1", k)[0])
check([j1[k] for k in order] == ["GND", "+5V", "/SCL", "/SDA"], "J1 pin order %r" % [j1[k] for k in order])
check(pos("J1", "MP")[1] < pos("J1", "1")[1], "J1 opening does not face the rear edge")
check(fps["J1"].GetLayer() == pcbnew.B_Cu, "J1 is not on the bottom side")

bb = board.GetBoardEdgesBoundingBox()
w, h = pcbnew.ToMM(bb.GetWidth()), pcbnew.ToMM(bb.GetHeight())
check(abs(w - (D.BOARD_X[1] - D.BOARD_X[0])) < 0.2 and abs(h - (D.BOARD_Y[1] - D.BOARD_Y[0])) < 0.2,
      "board size %.2f x %.2f" % (w, h))
board.BuildConnectivity()
check(board.GetConnectivity().GetUnconnectedCount(True) == 0, "board has unconnected pads")
check(all(fp.GetLayer() == pcbnew.B_Cu for r, fp in fps.items() if r[0] in "CRU"),
      "all SMD parts must sit on the bottom side")

if errors:
    print("\n".join("FAIL: " + e for e in errors))
    sys.exit(1)
print("board checks passed: %.2f x %.2f mm, %d footprints, %d tracks/vias" % (
    w, h, len(fps), len(board.GetTracks())))
