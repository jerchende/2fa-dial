"""Small two-layer grid router for the keypad PCB (Python 3.9 compatible).

Works in millimetres, board-relative. Obstacles are pads (rectangles), holes
and vias (circles) and routed tracks (capsules). Routing is Manhattan on a
0.3175 mm grid; corners are chamfered afterwards where an exact clearance
check allows it. KiCad's DRC is the final judge of the result.
"""
import heapq
import math

G = 0.3175          # grid pitch
CLR = 0.2           # copper clearance between different nets
HOLE_CLR = 0.3      # copper to hole edge
MARGIN = 0.05       # extra distance at grid nodes; covers the span between two nodes
EDGE = 0.5          # copper to board edge
VIA_R = 0.3
VIA_DRILL = 0.3
VIA_SPACING = 3      # grid steps (0.95 mm) kept free between via centres
BUCKET = 2.0
F, B = 0, 1

STEP, TURN, VIA_COST = 1.0, 2.0, 25.0
DIRS = ((1, 0), (-1, 0), (0, 1), (0, -1))


def pt_seg(px, py, x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    l2 = dx * dx + dy * dy
    if l2 == 0:
        return math.hypot(px - x1, py - y1)
    t = max(0.0, min(1.0, ((px - x1) * dx + (py - y1) * dy) / l2))
    return math.hypot(px - (x1 + t * dx), py - (y1 + t * dy))


def _ccw(ax, ay, bx, by, cx, cy):
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)


def seg_seg(a, b):
    ax1, ay1, ax2, ay2 = a
    bx1, by1, bx2, by2 = b
    d1 = _ccw(bx1, by1, bx2, by2, ax1, ay1)
    d2 = _ccw(bx1, by1, bx2, by2, ax2, ay2)
    d3 = _ccw(ax1, ay1, ax2, ay2, bx1, by1)
    d4 = _ccw(ax1, ay1, ax2, ay2, bx2, by2)
    if ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0)):
        return 0.0
    return min(pt_seg(ax1, ay1, *b), pt_seg(ax2, ay2, *b), pt_seg(bx1, by1, *a), pt_seg(bx2, by2, *a))


class Obstacle:
    __slots__ = ("kind", "geom", "net", "clr", "smd")

    def __init__(self, kind, geom, net, clr, smd=False):
        self.kind, self.geom, self.net, self.clr, self.smd = kind, geom, net, clr, smd

    def bbox(self):
        g = self.geom
        if self.kind == "rect":
            return g
        if self.kind == "circle":
            return (g[0] - g[2], g[1] - g[2], g[0] + g[2], g[1] + g[2])
        return (min(g[0], g[2]) - g[4], min(g[1], g[3]) - g[4], max(g[0], g[2]) + g[4], max(g[1], g[3]) + g[4])

    def dist_pt(self, x, y):
        g = self.geom
        if self.kind == "rect":
            dx = max(g[0] - x, 0.0, x - g[2])
            dy = max(g[1] - y, 0.0, y - g[3])
            return math.hypot(dx, dy)
        if self.kind == "circle":
            return math.hypot(x - g[0], y - g[1]) - g[2]
        return pt_seg(x, y, g[0], g[1], g[2], g[3]) - g[4]

    def dist_seg(self, s):
        g = self.geom
        if self.kind == "circle":
            return pt_seg(g[0], g[1], *s) - g[2]
        if self.kind == "seg":
            return seg_seg(s, g[:4]) - g[4]
        x1, y1, x2, y2 = g
        for px, py in ((s[0], s[1]), (s[2], s[3])):
            if x1 <= px <= x2 and y1 <= py <= y2:
                return 0.0
        edges = ((x1, y1, x2, y1), (x2, y1, x2, y2), (x2, y2, x1, y2), (x1, y2, x1, y1))
        return min(seg_seg(s, e) for e in edges)


class Router:
    def __init__(self, xr, yr, corner_r):
        self.xr, self.yr, self.corner_r = xr, yr, corner_r
        self.obst = {F: [], B: []}
        self.index = {F: {}, B: {}}
        self._free = {}
        self.vias = {}               # (i, j) -> net
        self.i0, self.i1 = int(math.ceil(xr[0] / G)), int(math.floor(xr[1] / G))
        self.j0, self.j1 = int(math.ceil(yr[0] / G)), int(math.floor(yr[1] / G))

    # ---- obstacles -------------------------------------------------------
    def _add(self, layer, ob):
        self.obst[layer].append(ob)
        x1, y1, x2, y2 = ob.bbox()
        r = 1.5
        for bx in range(int(math.floor((x1 - r) / BUCKET)), int(math.floor((x2 + r) / BUCKET)) + 1):
            for by in range(int(math.floor((y1 - r) / BUCKET)), int(math.floor((y2 + r) / BUCKET)) + 1):
                self.index[layer].setdefault((bx, by), []).append(ob)
        self._free.clear()

    def add_rect(self, layers, x1, y1, x2, y2, net, smd=False):
        for l in layers:
            self._add(l, Obstacle("rect", (x1, y1, x2, y2), net, CLR, smd))

    def add_circle(self, layers, x, y, r, net, clr=CLR):
        for l in layers:
            self._add(l, Obstacle("circle", (x, y, r), net, clr))

    def add_seg(self, layer, x1, y1, x2, y2, hw, net):
        self._add(layer, Obstacle("seg", (x1, y1, x2, y2, hw), net, CLR))

    def near(self, layer, x, y):
        return self.index[layer].get((int(math.floor(x / BUCKET)), int(math.floor(y / BUCKET))), ())

    # ---- checks ----------------------------------------------------------
    def inside(self, x, y, r):
        inset = EDGE + r
        if not (self.xr[0] + inset <= x <= self.xr[1] - inset and self.yr[0] + inset <= y <= self.yr[1] - inset):
            return False
        cr = self.corner_r
        cx = min(max(x, self.xr[0] + cr), self.xr[1] - cr)
        cy = min(max(y, self.yr[0] + cr), self.yr[1] - cr)
        if cx != x and cy != y:
            return math.hypot(x - cx, y - cy) <= cr - inset
        return True

    def pt_free(self, x, y, layer, net, r):
        if not self.inside(x, y, r):
            return False
        for ob in self.near(layer, x, y):
            if ob.net is not None and ob.net == net:
                continue
            if ob.dist_pt(x, y) < r + ob.clr + MARGIN:
                return False
        return True

    def free(self, i, j, layer, net, r):
        key = (i, j, layer, net, r)
        v = self._free.get(key)
        if v is None:
            v = self.pt_free(i * G, j * G, layer, net, r)
            self._free[key] = v
        return v

    def add_via(self, i, j, net):
        self.vias[(i, j)] = net
        self.add_circle((F, B), i * G, j * G, VIA_R, net)

    def via_ok(self, i, j, net):
        x, y = i * G, j * G
        for (vi, vj) in self.vias:    # drill-to-drill spacing, also within one net
            if abs(vi - i) <= VIA_SPACING and abs(vj - j) <= VIA_SPACING:
                return False
        for layer in (F, B):
            if not self.free(i, j, layer, net, VIA_R):
                return False
            for ob in self.near(layer, x, y):
                if ob.smd and ob.net == net and ob.dist_pt(x, y) < VIA_R + 0.1:
                    return False      # no via in or touching an SMD pad
        return True

    def seg_free(self, s, layer, net, hw):
        if not (self.inside(s[0], s[1], hw) and self.inside(s[2], s[3], hw)):
            return False
        seen = set()
        n = max(1, int(math.hypot(s[2] - s[0], s[3] - s[1]) / (BUCKET / 2)))
        for k in range(n + 1):
            x = s[0] + (s[2] - s[0]) * k / n
            y = s[1] + (s[3] - s[1]) * k / n
            for ob in self.near(layer, x, y):
                if id(ob) in seen or (ob.net is not None and ob.net == net):
                    continue
                seen.add(id(ob))
                if ob.dist_seg(s) < hw + ob.clr + 0.01:
                    return False
        return True

    # ---- search ----------------------------------------------------------
    def route(self, net, hw, sources, targets=None, target_fn=None, allow_via=True, max_cost=None):
        """Cheapest path from any source node to a target. Nodes are (i, j, layer)."""
        tset = set(targets) if targets else None
        if tset:
            ti0 = min(t[0] for t in tset); ti1 = max(t[0] for t in tset)
            tj0 = min(t[1] for t in tset); tj1 = max(t[1] for t in tset)

            def h(i, j):
                return max(ti0 - i, 0, i - ti1) + max(tj0 - j, 0, j - tj1)
        else:
            def h(i, j):
                return 0
        heap, best, prev = [], {}, {}
        for (i, j, l) in sources:
            if self.free(i, j, l, net, hw):
                st = (i, j, l, 4)
                best[st] = 0.0
                heapq.heappush(heap, (h(i, j), 0.0, st))
        while heap:
            f, c, st = heapq.heappop(heap)
            if best.get(st, 1e18) < c:
                continue
            i, j, l, d = st
            if (tset and (i, j, l) in tset) or (target_fn and target_fn(i, j, l)):
                path = [(i, j, l)]
                while st in prev:
                    st = prev[st]
                    if (st[0], st[1], st[2]) != path[-1]:
                        path.append((st[0], st[1], st[2]))
                return path[::-1]
            if max_cost is not None and c > max_cost:
                continue
            for nd, (di, dj) in enumerate(DIRS):
                ni, nj = i + di, j + dj
                if not (self.i0 <= ni <= self.i1 and self.j0 <= nj <= self.j1):
                    continue
                if not self.free(ni, nj, l, net, hw):
                    continue
                nc = c + STEP + (TURN if d not in (4, nd) else 0.0)
                ns = (ni, nj, l, nd)
                if nc < best.get(ns, 1e18):
                    best[ns] = nc
                    prev[ns] = st
                    heapq.heappush(heap, (nc + h(ni, nj), nc, ns))
            if allow_via and self.via_ok(i, j, net):
                ol = B if l == F else F
                if self.free(i, j, ol, net, hw):
                    nc = c + VIA_COST
                    ns = (i, j, ol, 4)
                    if nc < best.get(ns, 1e18):
                        best[ns] = nc
                        prev[ns] = st
                        heapq.heappush(heap, (nc + h(i, j), nc, ns))
        return None


def polylines(path):
    """Split a node path into per-layer polylines (corner points only) and via points."""
    lines, vias, cur = [], [], []
    for k, (i, j, l) in enumerate(path):
        if cur and cur[0] != l:
            lines.append((cur[0], cur[1]))
            vias.append((i * G, j * G))
            cur = []
        if not cur:
            cur = [l, []]
        pts = cur[1]
        p = (i * G, j * G)
        if len(pts) >= 2:
            (ax, ay), (bx, by) = pts[-2], pts[-1]
            if abs((bx - ax) * (p[1] - by) - (by - ay) * (p[0] - bx)) < 1e-9:
                pts[-1] = p
                continue
        pts.append(p)
    if cur:
        lines.append((cur[0], cur[1]))
    return [(l, pts) for l, pts in lines if len(pts) >= 2], vias


def chamfer(router, layer, pts, net, hw, keep, cut=0.9525):
    """Replace 90 degree corners by 45 degree chamfers where clearance allows.

    keep: set of (x, y) points on this layer that must stay on the track
    (junctions with other branches of the same net).
    """
    if len(pts) < 3:
        return pts
    out = [pts[0]]
    for k in range(1, len(pts) - 1):
        a, b, c = out[-1], pts[k], pts[k + 1]
        l1 = math.hypot(b[0] - a[0], b[1] - a[1])
        l2 = math.hypot(c[0] - b[0], c[1] - b[1])
        t = min(cut, l1 / 2.0, l2 / 2.0)
        if t < 0.3:
            out.append(b)
            continue
        p1 = (b[0] - (b[0] - a[0]) / l1 * t, b[1] - (b[1] - a[1]) / l1 * t)
        p2 = (b[0] + (c[0] - b[0]) / l2 * t, b[1] + (c[1] - b[1]) / l2 * t)
        blocked = any(pt_seg(q[0], q[1], p1[0], p1[1], b[0], b[1]) < 1e-6 and q != p1 or
                      pt_seg(q[0], q[1], b[0], b[1], p2[0], p2[1]) < 1e-6 and q != p2
                      for q in keep)
        if blocked or not router.seg_free((p1[0], p1[1], p2[0], p2[1]), layer, net, hw):
            out.append(b)
            continue
        out.append(p1)
        out.append(p2)
    out.append(pts[-1])
    return out
