"""Plain 3D models of four parts that KiCad's library does not have. Sizes from KiCad's footprints and shop pages.
Run: python3 make_models.py (needs cadquery). x to the right, y up, pin 1 at 0, 0."""
import cadquery as cq
C = cq.Color
def box(x0, x1, y0, y1, z0, z1): return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
def pins(pts, d, down=3.0, up=0.2): return [cq.Workplane("XY").circle(d / 2).extrude(down + up).translate((x, y, -down)) for x, y in pts]
def save(name, bodies, metal):
    a = cq.Assembly(name=name)
    for i, (b, c) in enumerate(bodies): a.add(b, name=f"body{i}", color=C(*c))
    for i, b in enumerate(metal): a.add(b, name=f"pin{i}", color=C(.8, .8, .78))
    a.save(name + ".step")
save("relay_16A", [(box(-2.45, 9.95, -26.45, 2.35, .1, 15.7).edges("|Z").fillet(.4), (.12, .13, .16))], pins([(x, y) for x in (0, 7.5) for y in (0, -15, -20, -25)], 1.0))
b = box(-3.75, 18.75, -5.6, 5.6, 0, 18).edges(">Z and |X").chamfer(1.5)
for x in (0, 7.5, 15):
    b = b.cut(box(x - 2.4, x + 2.4, -6, -1, 2.5, 8)).cut(cq.Workplane("XY").circle(2.4).extrude(9).translate((x, 0, 11)))
save("terminal_3x7.5", [(b, (.12, .45, .25))], pins([(0, 0), (7.5, 0), (15, 0)], 1.1) + [cq.Workplane("XY").circle(2.2).extrude(5).cut(box(-3, 3, -.4, .4, 4, 6)).translate((x, 0, 9)) for x in (0, 7.5, 15)])
c = box(-3.25, 15.05, -5.15, 5.15, .1, 17).edges("|Y").fillet(1.2).cut(cq.Workplane("XZ").circle(2.75).extrude(20, both=True).translate((5.9, 0, 9)))
save("current_transformer", [(c, (.12, .3, .62))], pins([(0, 0), (11.8, 0)], .8))
save("fuse_TE5", [(box(-1.76, 6.84, -2.0, 2.0, .1, 8).edges("|Z").fillet(.6), (.2, .2, .22))], pins([(0, 0), (5.08, 0)], .6))
