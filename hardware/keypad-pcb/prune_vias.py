#!/usr/bin/env python3
"""Remove ground stitching vias that a ground plane does not reach.

Run with KiCad's Python on a board whose zones KiCad has filled. A stitching
via only helps if both planes arrive at it; where tracks fence it in on one
layer it would dangle. Such vias go, together with the stub tracks that led to
them; the pad then relies on the plane it sits in (the DRC run afterwards
proves that nothing is left unconnected).
"""
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design as D

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), D.PROJECT + ".kicad_pcb")
board = pcbnew.LoadBoard(path)
fills = [z.GetFilledPolysList(layer) for z in board.Zones()
         for layer in (pcbnew.F_Cu, pcbnew.B_Cu) if z.IsOnLayer(layer)]
gnd_pads = [p for fp in board.Footprints() for p in fp.Pads() if p.GetNetname() == "GND"]

removed = 0
for t in list(board.GetTracks()):
    if t.Type() == pcbnew.PCB_VIA_T and t.GetNetname() == "GND":
        if not all(f.Contains(t.GetPosition()) for f in fills):
            board.Remove(t)
            removed += 1

while removed:      # stubs that now end in thin air
    tracks = [t for t in board.GetTracks() if t.GetNetname() == "GND"]
    vias = {(t.GetPosition().x, t.GetPosition().y) for t in tracks if t.Type() == pcbnew.PCB_VIA_T}
    segs = [t for t in tracks if t.Type() != pcbnew.PCB_VIA_T]

    def held(seg, end):
        if (end.x, end.y) in vias or any(p.HitTest(end) for p in gnd_pads):
            return True
        return any(o is not seg and o.m_Uuid != seg.m_Uuid and
                   ((o.GetStart().x, o.GetStart().y) == (end.x, end.y) or
                    (o.GetEnd().x, o.GetEnd().y) == (end.x, end.y)) for o in segs)

    loose = [s for s in segs if not (held(s, s.GetStart()) and held(s, s.GetEnd()))]
    if not loose:
        break
    for s in loose:
        board.Remove(s)
        removed += 1

if removed:
    pcbnew.SaveBoard(path, board)
print("stitching: removed %d unreachable vias/stubs" % removed)
