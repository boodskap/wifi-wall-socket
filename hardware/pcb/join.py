"""Joins what the router left open: a small maze search on a 0.1 mm grid over both sides, low-voltage side only.
Tracks of other nets in the way are lifted, at a price, and laid again. Pads never move and are never crossed."""
import heapq, math
import pcbnew
mm = pcbnew.FromMM; V = pcbnew.VECTOR2I
LAYERS = (pcbnew.F_Cu, pcbnew.B_Cu); G = 0.1; W, VIA, DRILL, CLEAR = 0.25, 0.6, 0.3, 0.205

def complete(brd, no_go=(), skip=(), say=print, rounds=150):
    brd.BuildConnectivity()
    bb = brd.GetBoardEdgesBoundingBox(); x0, y0 = pcbnew.ToMM(bb.GetLeft()), pcbnew.ToMM(bb.GetTop()); nx, ny = int(pcbnew.ToMM(bb.GetWidth()) / G) + 1, int(pcbnew.ToMM(bb.GetHeight()) / G) + 1
    at = lambda i, j: V(mm(x0 + i * G), mm(y0 + j * G))
    edge = pcbnew.SHAPE_POLY_SET(); brd.GetBoardPolygonOutlines(edge)
    for shape in no_go:
        o = pcbnew.SHAPE_POLY_SET(); o.NewOutline()
        for v in shape: o.Append(v.x, v.y)
        edge.BooleanSubtract(o)
    def room(d):
        e = edge.CloneDropTriangulation(); e.Inflate(-mm(d), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, mm(0.01)); return {(i, j) for i in range(nx) for j in range(ny) if e.Contains(at(i, j))}
    in_track, in_via = room(0.5 + W / 2), room(0.5 + VIA / 2)
    def cells(shape, r):
        b = shape.BBox(); k = pcbnew.ToMM(1) and r
        a = [int((pcbnew.ToMM(v) - o - s * k) / G) for v, o, s in ((b.GetLeft(), x0, 1), (b.GetTop(), y0, 1))]; z = [int((pcbnew.ToMM(v) - o + k) / G) + 1 for v, o in ((b.GetRight(), x0), (b.GetBottom(), y0))]
        return [(i, j) for i in range(max(0, a[0]), min(nx, z[0] + 1)) for j in range(max(0, a[1]), min(ny, z[1] + 1)) if shape.Collide(at(i, j), mm(r))]
    tr = [dict() for _ in LAYERS]; vi = {}; info = {}; past = {}      # cell -> set of ids whose clearance reaches there
    def put(it, hard):
        k = it.m_Uuid.AsString(); net = it.GetNetname(); pad = it.GetClass() == "PAD"; hole = it.GetClass() == "PCB_VIA" or (pad and it.GetDrillSizeX() > 0); mine = [[], [], []]; mv = set(); own = [[], [], []]
        for n, l in enumerate(LAYERS):
            if not (it.IsOnLayer(l) or (it.GetClass() == "PCB_VIA")): continue
            s = it.GetEffectiveShape(l); mine[n] = cells(s, W / 2 + CLEAR); mv |= set(cells(s, VIA / 2 + CLEAR)); own[n] = cells(s, 0.001)
        samenet = set()
        if hole:
            c = it.GetPosition(); d = (max(it.GetDrillSizeX(), it.GetDrillSizeY()) if pad else it.GetDrillValue()) / 1e6; r = d / 2 + DRILL / 2 + 0.5; cx, cy = pcbnew.ToMM(c.x), pcbnew.ToMM(c.y)
            for i in range(int((cx - r - x0) / G), int((cx + r - x0) / G) + 2):
                for j in range(int((cy - r - y0) / G), int((cy + r - y0) / G) + 2):
                    if math.hypot(x0 + i * G - cx, y0 + j * G - cy) < r: samenet.add((i, j))
        elif pad: samenet = set(cells(it.GetEffectiveShape(it.GetPrincipalLayer()), VIA / 2 + 0.05))   # no via in a solder pad
        info[k] = (it, net, hard, mine, mv, samenet, own)
        for n in range(2):
            for c in mine[n]: tr[n].setdefault(c, set()).add(k)
        for c in mv | samenet: vi.setdefault(c, set()).add(k)
    def take(k):
        it, net, hard, mine, mv, sn, own = info.pop(k)
        for n in range(2):
            for c in mine[n]: tr[n][c].discard(k)
        for c in mv | sn: vi[c].discard(k)
        brd.Delete(it)
    for f in brd.GetFootprints():
        for p in f.Pads(): put(p, True)
    for t in list(brd.GetTracks()): put(t, False)
    def groups(net):
        ks = [k for k in info if info[k][1] == net]; up = {k: k for k in ks}; where = {}
        def top(k):
            while up[k] != k: k = up[k]
            return k
        for k in ks:
            for n in range(2):
                for c in info[k][6][n]:
                    o = where.setdefault((n, c), k)
                    if top(o) != top(k): up[top(k)] = top(o)
        out = {}
        for k in ks: out.setdefault(top(k), []).append(k)
        return list(out.values())
    def down(g): return any(info[k][0].GetClass() == "PCB_VIA" or (info[k][0].GetClass() == "PAD" and info[k][0].GetDrillSizeX() > 0) for k in g)
    def search(net, start, goal):
        """goal None: any place for a via will do (ground)"""
        def price(ks, same_ok):
            c = 0
            for k in ks:
                it, n, hard = info[k][:3]
                if n == net and same_ok: continue
                if hard or n == "GND" and it.GetClass() != "PCB_TRACK" and n == net: return None
                c += 6 + 6 * past.get(k, 0)
            return c
        dist = {s: 0 for s in start}; came = {}; heap = [(0, s) for s in start]; heapq.heapify(heap); seen = set()
        while heap:
            d, s = heapq.heappop(heap)
            if s in seen: continue
            seen.add(s); n, i, j = s
            if goal is not None and s in goal: break
            if n == 9: break
            for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                c = (i + di, j + dj); t = (n,) + c
                if c not in in_track or t in seen: continue
                p = price(tr[n].get(c, ()), True)
                if p is None: continue
                e = d + math.hypot(di, dj) + p + 0
                if e < dist.get(t, 1e9): dist[t] = e; came[t] = s; heapq.heappush(heap, (e, t))
            if (i, j) in in_via:
                p = price([k for k in vi.get((i, j), ()) if info[k][1] != net], True)
                if any((i, j) in info[k][5] for k in vi.get((i, j), ())if info[k][1] == net): p = None
                if p is not None:
                    for t in ([(9, i, j)] if goal is None else [(m, i, j) for m in range(2) if m != n]):
                        e = d + 12 + p
                        if e < dist.get(t, 1e9): dist[t] = e; came[t] = s; heapq.heappush(heap, (e, t))
        else: return None
        way = [s]
        while way[-1] in came: way.append(came[way[-1]])
        return way[::-1]
    def lay(net, way):
        code = brd.FindNet(net); new = []; hit = set()
        pts = [way[0]]
        for a, b, c in zip(way, way[1:], way[2:]):
            if a[0] != b[0] or b[0] != c[0] or (b[1] - a[1], b[2] - a[2]) != (c[1] - b[1], c[2] - b[2]): pts.append(b)
        pts.append(way[-1])
        for s, t in zip(way, way[1:]):
            if s[0] == t[0]: hit |= {k for k in tr[t[0]].get(t[1:], ()) if info[k][1] != net}
            else: hit |= {k for k in vi.get(t[1:], ()) if info[k][1] != net}
        for k in sorted(hit): past[k] = past.get(k, 0) + 1
        for a, b in zip(pts, pts[1:]):
            if a == b: continue
            if a[0] != b[0]: t = pcbnew.PCB_VIA(brd); t.SetPosition(at(*a[1:])); t.SetWidth(mm(VIA)); t.SetDrill(mm(DRILL))
            else: t = pcbnew.PCB_TRACK(brd); t.SetLayer(LAYERS[a[0]]); t.SetWidth(mm(W)); t.SetStart(at(*a[1:])); t.SetEnd(at(*b[1:]))
            t.SetNet(code); brd.Add(t); new.append(t)
        # The grid point and the middle of the track it meets are a little apart: a short piece makes the joint full width
        for m, i, j in (way[0], way[-1]):
            if m == 9: continue
            for k, v in info.items():
                if v[1] != net or v[0].GetClass() != "PCB_TRACK" or (i, j) not in v[6][m] or k in hit: continue
                p, a, c = at(i, j), v[0].GetStart(), v[0].GetEnd(); dx, dy = c.x - a.x, c.y - a.y; u = min(1, max(0, ((p.x - a.x) * dx + (p.y - a.y) * dy) / max(1, dx * dx + dy * dy))); q = V(int(a.x + u * dx), int(a.y + u * dy))
                if math.hypot(q.x - p.x, q.y - p.y) > mm(0.005): t = pcbnew.PCB_TRACK(brd); t.SetLayer(LAYERS[m]); t.SetWidth(mm(W)); t.SetStart(p); t.SetEnd(q); t.SetNet(code); brd.Add(t); new.append(t)
                break
        lost = {info[k][1] for k in hit}; worn = {info[k][1]: max(past.get(k, 0) for k in hit) for k in hit}
        for k in hit: take(k)
        for t in new: put(t, False); past[t.m_Uuid.AsString()] = wear.get(net, 0)
        for n in lost: wear[n] = wear.get(n, 0) + 1
        return lost
    wear = {}; todo = sorted({v[1] for v in info.values()} - {""} - set(skip)); n = 0; bad = []
    while todo and n < rounds:
        net = todo.pop(0); gs = groups(net); n += 1
        if net == "GND": gs = [g for g in gs if not down(g) and any(info[k][0].GetClass() == "PAD" for k in g)]; need = len(gs)
        else:
            for g in [g for g in gs if not any(info[k][0].GetClass() == "PAD" for k in g)]:
                for k in g: take(k)
                gs.remove(g)
            need = len(gs) - 1
        if need < 1: continue
        g = min(gs, key=len); spot = lambda ks: {(m,) + c for k in ks for m in range(2) for c in info[k][6][m]}
        others = None if net == "GND" else spot([k for h in gs if h is not g for k in h])
        way = search(net, spot(g), others)
        if way is None: bad.append(net); continue
        lost = lay(net, way); todo = [net] + [t for t in todo if t != net] + [t for t in lost if t not in todo and t != net]
    def open_ends(): brd.BuildConnectivity(); return brd.GetConnectivity().GetUnconnectedCount(False)
    base = open_ends(); again = True          # whatever can go without opening a connection goes: loose ends and double ways
    while again:
        again = False
        for t in sorted((t for t in brd.GetTracks() if t.GetNetname() != "GND"), key=lambda t: (t.GetClass() != "PCB_TRACK", t.GetLength())):
            if t.GetClass() == "PCB_TRACK" and t.GetLength() < mm(0.6) and not brd.GetConnectivity().TestTrackEndpointDangling(t, False): continue   # a short corner piece keeps the full width
            brd.Remove(t)
            if open_ends() > base: brd.Add(t); open_ends()
            else: again = True
    open_ends()
    def foot(p, t):
        a, c = t.GetStart(), t.GetEnd(); dx, dy = c.x - a.x, c.y - a.y; u = min(1, max(0, ((p.x - a.x) * dx + (p.y - a.y) * dy) / max(1, dx * dx + dy * dy))); return V(int(a.x + u * dx), int(a.y + u * dy))
    far = lambda p, q: math.hypot(p.x - q.x, p.y - q.y)
    def bits(l, net, p, q):
        if far(p, q) > mm(0.005): t = pcbnew.PCB_TRACK(brd); t.SetLayer(l); t.SetWidth(mm(W)); t.SetStart(p); t.SetEnd(q); t.SetNet(net); brd.Add(t)
    for v in [t for t in brd.GetTracks() if t.GetClass() == "PCB_VIA" and t.GetNetname() != "GND"]:      # a via that joins tracks of one side only becomes tracks
        c = v.GetPosition(); near = [t for t in brd.GetTracks() if t.GetClass() == "PCB_TRACK" and t.GetNetCode() == v.GetNetCode() and t.GetEffectiveShape().Collide(c, mm(VIA / 2))]
        if len({t.GetLayer() for t in near}) == 1:
            brd.Remove(v)
            for t in near: bits(t.GetLayer(), v.GetNet(), c, foot(c, t))
            if open_ends() > base: say("JOIN: a via was needed after all"); brd.Add(v); open_ends()
    for t in [t for t in brd.GetTracks() if t.GetClass() == "PCB_TRACK" and t.GetNetname() != "GND"]:     # an end that runs past its joint is cut back to it
        if not brd.GetConnectivity().TestTrackEndpointDangling(t, False): continue
        l = t.GetLayer(); joints = []
        for o in brd.GetTracks():
            if o.GetNetCode() != t.GetNetCode() or o.m_Uuid.AsString() == t.m_Uuid.AsString() or not o.IsOnLayer(l) or not o.GetEffectiveShape(l).Collide(t.GetEffectiveShape(l), 0): continue
            joints += [(foot(p, t), p) for p in ((o.GetPosition(),) if o.GetClass() == "PCB_VIA" else (o.GetStart(), o.GetEnd())) if far(foot(p, t), p) < mm(0.35)]
        joints += [(foot(p.GetPosition(), t),) * 2 for f in brd.GetFootprints() for p in f.Pads() if p.GetNetCode() == t.GetNetCode() and p.IsOnLayer(l) and p.GetEffectiveShape(l).Collide(t.GetEffectiveShape(l), 0)]
        if not joints: continue
        a, c = t.GetStart(), t.GetEnd(); first = min(joints, key=lambda j: far(j[0], a)); last = min(joints, key=lambda j: far(j[0], c))
        t.SetStart(first[0]); t.SetEnd(last[0])
        for j in (first, last): bits(l, t.GetNet(), j[0], j[1])
        if open_ends() > base: t.SetStart(a); t.SetEnd(c); open_ends()
    if todo or bad: say("JOIN: still open:", ", ".join(todo + bad))
    say(f"JOIN: {n} steps")
