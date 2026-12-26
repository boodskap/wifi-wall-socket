"""Everything that concerns 230 V on this board: wide copper, distances and their checks."""
import inspect, json, re
import boardkit as k

LIVE = ("N", "L_IN", "L_OUT", "L_FUSED")
# Ground of the low-voltage side stays inside this shape
LOW = [(12.9, 40.6), (32.6, 40.6), (32.6, 15.5), (30.5, 13.4), (30.5, -4.9), (31.7, -4.9), (31.7, -9), (38, -11), (44, -14.5), (44, -19), (40, -21.5), (40, -40.6), (12.9, -40.6)]
# The router stays out of this shape
KEEP = [(32.8, 42), (32.8, 12.5), (31.0, 11.5), (31.0, -9), (38, -10.8), (46.9, -15), (46.9, -19), (41, -22.5), (41, -42), (57, -42), (57, 42)]
# Copper areas: net, layer, shape
AREAS = [("L_OUT", "F", [(37.1, 6.7), (46.8, 6.7), (52, 11.5), (52, 24.6), (45.5, 24.6), (41, 18.5), (37.3, 9.2), (37.1, 8.5)]),
         ("L_IN", "B", [(40.3, 32.6), (54.9, 32.6), (54.9, 1.3), (36.8, 1.3), (36.8, 5), (40.3, 12)]),
         ("L_IN", "F", [(36.8, 1.6), (51.6, 1.6), (51.6, 4.5), (36.8, 4.5)])]
# Tracks: net, layer, width, points
TRACKS = [("unconnected-(K1-Pad12)", "F", 0.8, [(38, -1.95), (45.5, -1.95)]),
          ("N", "F", 0.8, [(49, 36.75), (54.4, 31.35), (54.4, -25.5), (52, -27.9)]), ("N", "F", 0.8, [(54.4, -8.2), (54.3, -8.3)]),
          ("L_FUSED", "B", 0.8, [(50.35, -2.08), (49.3, -3.13), (49.3, -9), (53.6, -13.3), (53.6, -20.7), (47.8, -26.5), (47.8, -30), (50.7, -32.9), (52, -32.9)])]

RULES = '''(version 1)
(rule "230 V to low voltage, through air" (condition "A.hasNetclass('Mains') && !B.hasNetclass('Mains') && !B.memberOfFootprint('H*')") (constraint clearance (min 5.5mm)))
(rule "230 V to low voltage, along the surface" (condition "A.hasNetclass('Mains') && !B.hasNetclass('Mains') && !B.memberOfFootprint('H*')") (constraint creepage (min 6.4mm)))
(rule "Between two 230 V wires" (condition "A.hasNetclass('Mains') && B.hasNetclass('Mains') && A.NetName != B.NetName") (constraint clearance (min 2.5mm)) (constraint creepage (min 2.5mm)))
'''

def setup(b):
    b.notes.append("Distance from 230 V to low voltage: 5.5 mm through air, 6.4 mm along the surface, checked by wifi_wall_socket.kicad_dru.")
    # KiCad's check wants to know that the two mains wires are fed (ground is fed by U2 here)
    src = inspect.getsource(k.write_schematic); a = 'place("#FLG01", "power:PWR_FLAG", "PWR_FLAG", x, y, in_bom="no", hide_ref=True); tie("GND", x, y, 0, 1)'
    assert a in src; exec(src.replace(a, """for i, n in enumerate(("N", "L_FUSED")): place(f"#FLG0{i + 1}", "power:PWR_FLAG", "PWR_FLAG", x + i * 5.08, y, in_bom="no", hide_ref=True); tie(n, x + i * 5.08, y, 0, 1)"""), k.__dict__)
    old_project, old_schematic = k.write_project, k.write_schematic
    def project(b, folder):
        old_project(b, folder); f = folder / f"{b.name}.kicad_pro"; j = json.loads(f.read_text()); ns = j["net_settings"]
        ns["classes"].append(dict(ns["classes"][1], name="Mains", track_width=0.8, priority=1))
        ns["netclass_patterns"] = [{"netclass": "Mains", "pattern": p} for n in LIVE for p in (n, "/" + n)] + [{"netclass": "Mains", "pattern": "unconnected-(K1*"}] + ns["netclass_patterns"]
        f.write_text(json.dumps(j, indent=2)); (folder / f"{b.name}.kicad_dru").write_text(RULES)
    def schematic(b, folder):
        old_schematic(b, folder); f = folder / f"{b.name}.kicad_sch"; f.write_text(f.read_text().replace("No mains voltage on this board.", "THIS BOARD CARRIES 230 V."))
    k.write_project, k.write_schematic = project, schematic
    # The kit's last step, with our own ground shape and the 230 V copper
    src = inspect.getsource(k.finish_one)
    a = "for x, y in ((min(xs) - 1, min(ys) - 1), (max(xs) + 1, min(ys) - 1), (max(xs) + 1, max(ys) + 1), (min(xs) - 1, max(ys) + 1)):"
    assert a in src; src = src.replace(a, "for x, y in LOW:")
    c = "    pcbnew.ZONE_FILLER(brd).Fill(brd.Zones()); pcbnew.SaveBoard(path, brd)"
    assert c in src; src = src.replace(c, "    copper(brd)\n" + c); c = "    xs = [p[0] for p in b.outline]"; assert c in src; src = src.replace(c, "    join_rest(brd)\n" + c, 1)
    k.__dict__.update(LOW=LOW, copper=copper, join_rest=join_rest); exec(src, k.__dict__)
    s = inspect.getsource(k.stitch); a = "if z.GetIsRuleArea(): continue"; assert a in s; exec(s.replace(a, "if z.GetIsRuleArea() or z.GetNetname() != 'GND': continue"), k.__dict__)
    try: import pcbnew
    except ImportError: return
    # Some of KiCad's footprints, trimmed for this crowded board
    load = pcbnew.FootprintLoad; mm = pcbnew.FromMM
    def trimmed(lib, name):
        f = load(lib, name)
        tight = {"Converter_ACDC_Hi-Link_HLK-PMxx": 0.15, "Relay_SPDT_Omron_G2RL-1-E": 0.1, "RV_Disc_D7mm_W3.8mm_P5mm": 0.1, "Fuse_Littelfuse_395Series": 0.1}.get(name)
        if tight:                       # courtyard = body, silk of the supply and the varistor inside the body
            fab = [g.GetBoundingBox() for g in f.GraphicalItems() if g.GetLayer() == pcbnew.F_Fab and g.GetClass() == "PCB_SHAPE"]
            box = [min(r.GetLeft() for r in fab), min(r.GetTop() for r in fab), max(r.GetRight() for r in fab), max(r.GetBottom() for r in fab)]
            for g in list(f.GraphicalItems()):
                if g.GetClass() == "PCB_SHAPE" and (g.GetLayer() == pcbnew.F_CrtYd or g.GetLayer() == pcbnew.F_SilkS): f.Delete(g)
            for lay, d, w in ((pcbnew.F_CrtYd, tight, .05), (pcbnew.F_SilkS, -0.35, .12))[:1 if name.startswith('RV') else 2]:
                x = pcbnew.PCB_SHAPE(f); x.SetShape(pcbnew.SHAPE_T_RECT); x.SetLayer(lay); x.SetWidth(mm(w)); x.SetStart(pcbnew.VECTOR2I(box[0] - mm(d), box[1] - mm(d))); x.SetEnd(pcbnew.VECTOR2I(box[2] + mm(d), box[3] + mm(d))); f.Add(x)
        if name.startswith("SOT-223"):   # the small triangle would lie on the board's edge
            for g in list(f.GraphicalItems()):
                if g.GetLayer() == pcbnew.F_SilkS and g.GetClass() == "PCB_SHAPE" and g.GetShape() == pcbnew.SHAPE_T_POLY: f.Delete(g)
        if name == "ESP32-C3-WROOM-02":  # 0.3 mm holes under the module, no printing past the board's edge
            for p in list(f.Pads()):
                if p.GetDrillSizeX() and p.GetDrillSizeX() < mm(.3) and round(pcbnew.ToMM(p.GetPosition().x), 2) not in (0.41, 1.51): f.Delete(p)
                elif p.GetDrillSizeX() and p.GetDrillSizeX() < mm(.3): p.SetDrillSize(pcbnew.VECTOR2I(mm(.3), mm(.3)))
            for g in list(f.GraphicalItems()):
                if g.GetLayer() == pcbnew.F_SilkS and g.GetClass() == "PCB_SHAPE" and g.GetBoundingBox().GetTop() < mm(-11): f.Delete(g)
        model = {'Relay_SPDT_Omron_G2RL-1-E': 'relay_16A', 'TerminalBlock_MetzConnect_Type171_RT13703HBWC_1x03_P7.50mm_Horizontal': 'terminal_3x7.5', 'Transformer_Zeming_ZMCT103C': 'current_transformer', 'Fuse_Littelfuse_395Series': 'fuse_TE5'}.get(name)
        if model:
            f.Models().clear(); d = pcbnew.FP_3DMODEL(); d.m_Filename = "${KIPRJMOD}/models3d/" + model + ".step"; f.Models().push_back(d)
        return f
    pcbnew.FootprintLoad = trimmed
    export = pcbnew.ExportSpecctraDSN
    def only_low(brd, path):
        z = pcbnew.ZONE(brd); z.SetIsRuleArea(True); z.SetDoNotAllowTracks(True); z.SetDoNotAllowVias(True); z.SetDoNotAllowCopperPour(True); z.SetDoNotAllowPads(False); z.SetDoNotAllowFootprints(False)
        z.SetLayerSet(pcbnew.LSET.AllCuMask()); outline(z, KEEP); brd.Add(z)
        for f in brd.GetFootprints():      # 230 V pads leave the router's list
            for p in f.Pads():
                if p.GetNetname().strip("/") in LIVE: p.SetNetCode(0)
        ok = export(brd, path); f = __import__("pathlib").Path(path); t = f.read_text()
        for n in LIVE: t = re.sub(r'\(net "?/%s"?\s*(\(pins[^)]*\))?\s*\)' % n, "", t); t = re.sub(r'(?<=\s)"?/%s"?(?=[\s)])' % n, "", t)
        f.write_text(t); return ok
    pcbnew.ExportSpecctraDSN = only_low

def point(x, y):
    import pcbnew
    return pcbnew.VECTOR2I(pcbnew.FromMM(k.OX + x), pcbnew.FromMM(k.OY - y))
def outline(z, pts):
    o = z.Outline(); o.NewOutline()
    for p in pts: v = point(*p); o.Append(v.x, v.y)
ANTENNA = [(12, -11.2), (18.4, -11.2), (18.4, 17.2), (12, 17.2)]     # no copper beside the antenna
def join_rest(brd):
    import join
    join.complete(brd, no_go=[[point(*p) for p in s] for s in (KEEP, ANTENNA)], skip=["/" + n for n in LIVE] + ["unconnected-(K1-Pad12)"])
def copper(brd):
    import pcbnew
    mm = pcbnew.FromMM; layer = {"F": pcbnew.F_Cu, "B": pcbnew.B_Cu}
    for n, l, pts in AREAS:
        z = pcbnew.ZONE(brd); z.SetLayer(layer[l]); z.SetNet(brd.FindNet("/" + n)); z.SetZoneName(f"230 V {n} {l}"); outline(z, pts); z.SetLocalClearance(mm(2.5)); z.SetMinThickness(mm(0.5))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS); z.SetAssignedPriority(5); brd.Add(z)
    for n, l, w, pts in TRACKS:
        for p, q in zip(pts, pts[1:]):
            t = pcbnew.PCB_TRACK(brd); t.SetLayer(layer[l]); t.SetWidth(mm(w)); t.SetNet(brd.FindNet(n if n.startswith("unc") else "/" + n)); t.SetStart(point(*p)); t.SetEnd(point(*q)); t.SetLocked(True); brd.Add(t)
