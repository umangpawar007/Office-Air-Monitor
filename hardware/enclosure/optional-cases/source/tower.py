"""Optional case: TOWER. A narrow-waisted column with fine ribs that twist as they rise.

A leaning plane slices the front into a petal: that is the face panel with everything that looks at the user.
A flat rear panel carries the air sensors. Both panels print face down and hang in the ribbed body; the crown
(keys and knob) locks them at the top. x = right, y = to the back, z = up, the column axis is x = y = 0.
"""
from caselib import *

rad = math.radians

# ---------------------------------------------------------------- the shape
R_WAIST, R_BASE, R_TOP, Z_WAIST = 41.5, 46.0, 44.5, 104.0
Z_BODY, Z_CROWN, Z_DECK, Z_RIM = 4.0, 162.0, 164.4, 173.0       # body bottom, joint, key deck, top edge
WALL = 3.3                  # from the rib crests to the inside
RIBS, RIB_DEPTH, TWIST = 44, 1.3, 78.0
LEAN = 13.0
T_P = 2.4
FY, FZ = -34.6, 54.0        # one point of the leaning face plane
YB = 31.0                   # rear plane
REAR_Z0 = 15.0              # bottom of the rear panel

TAN, COS = math.tan(rad(LEAN)), math.cos(rad(LEAN))
yf = lambda z: FY + (z - FZ) * TAN
ZB = 96.0                                       # height of the board origin
FACE = front_panel(yf(ZB), ZB, LEAN)            # face frame, origin = board origin
BACK = rear_panel(YB, 0)
DECK = top_panel(0, Z_DECK)

CAM = (0.0, 46.5)
LIGHT = (-22.0, 46.5)
RADAR = (21.6, 48.6)
SEN_Z, CO_Z = 58.0, 120.0
KNOB = (0.0, 11.0)
KEYS = [(-24.2, 9.0), (24.2, 9.0)]
KNOB_TURN = 90.0            # the encoder header points to the left
FRONT_SCREWS = [(-32.7, -2.4), (32.7, -2.4)]    # crown -> face panel
BODY_SCREWS = [(-31.0, 22.5), (31.0, 22.5)]     # crown -> body
REAR_SCREW = (0.0, 24.9)                        # crown -> rear panel
BASE_SCREWS = [(s * 35.5 * math.cos(rad(a)), 35.5 * math.sin(rad(a))) for s in (-1, 1) for a in (-28, 30)]


def smooth(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)


def radius(z):
    if z < Z_WAIST:
        return R_WAIST + (R_BASE - R_WAIST) * ((Z_WAIST - z) / Z_WAIST) ** 2
    return R_WAIST + (R_TOP - R_WAIST) * ((z - Z_WAIST) / (Z_RIM - Z_WAIST)) ** 2


def rib_height(phi, z):
    """Ribs grow out of the smooth front, and calm down at the top and bottom edge."""
    a = abs((math.degrees(phi) + 90 + 180) % 360 - 180)
    return RIB_DEPTH * smooth((a - 42) / 38) * smooth((z - Z_BODY) / 12) * smooth((Z_RIM - z) / 10)


def at_height(surf, z):
    """Row parameter where the surface is at height z (every row of the grid is level, so one number is enough)."""
    u = surf.bounds()[0]
    lo, hi = surf.bounds()[2:]
    if abs(surf.value(u, lo).z - z) < 1e-7:
        return lo
    if abs(surf.value(u, hi).z - z) < 1e-7:
        return hi
    for _ in range(60):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if surf.value(u, mid).z < z else (lo, mid)
    return (lo + hi) / 2


def surface(grid):
    """Spline surface through a grid of points. The spacing is the same for every patch, so neighbours share their edge exactly."""
    def curve(pts, par):
        c = Part.BSplineCurve()
        c.interpolate(Points=pts, Parameters=par)
        return c
    nu, nv = len(grid), len(grid[0])
    pv = [(p.z - grid[0][0].z) / (grid[0][-1].z - grid[0][0].z) for p in grid[0]]
    pu = [i / (nu - 1.0) for i in range(nu)]
    cols = [curve(c, pv) for c in grid]
    rows = [curve([c.getPole(j + 1) for c in cols], pu) for j in range(cols[0].NbPoles)]
    a, b = rows[0], cols[0]
    s = Part.BSplineSurface()
    s.buildFromPolesMultsKnots([[r.getPole(i + 1) for r in rows] for i in range(a.NbPoles)], a.getMultiplicities(), b.getMultiplicities(),
                               a.getKnots(), b.getKnots(), False, False, a.Degree, b.Degree)
    return s


def reeds(n, zs, twist, point, z0, z1, k=6):
    """Closed solid of n reeds, one spline face each, trimmed exactly at z0 and z1. point(phi, z, s): s = 0..1 across a reed."""
    faces = []
    for i in range(n):
        grid = []
        for j in range(k + 1):
            col = []
            for z in zs:
                phi = (i + j / k) * 2 * math.pi / n + rad(twist) * (z - zs[0]) / (zs[-1] - zs[0])
                r = point(phi, z, math.sin(math.pi * j / k) if 0 < j < k else 0.0)
                col.append(V(r * math.cos(phi), r * math.sin(phi), z))
            grid.append(col)
        s = surface(grid)
        u0, u1, _, _ = s.bounds()
        s.segment(u0, u1, at_height(s, z0), at_height(s, z1))
        faces.append(s.toShape())
    sh = Part.makeShell(faces)
    sh.sewShape()
    rims = [Part.Wire(Part.__sortEdges__([e for e in sh.Edges if e.BoundBox.ZMax < z0 + 0.01])),
            Part.Wire(Part.__sortEdges__([e for e in sh.Edges if e.BoundBox.ZMin > z1 - 0.01]))]
    sh = Part.makeShell(sh.Faces + [Part.Face(w) for w in rims])
    sh.sewShape()
    s = Part.makeSolid(sh)
    return s if s.Volume > 0 else s.reversed()


def ribbed(z0, z1):
    """The outside of the column between two heights."""
    zs = [Z_BODY, 7, 10, 14, 20, 30, 42, 56, 70, 84, 98, 112, 126, 140, 152, Z_CROWN, 165, 168, 170.5, Z_RIM]
    return reeds(RIBS, zs, TWIST, lambda phi, z, s: radius(z) - rib_height(phi, z) * (1 - s), z0, z1)


def bore(d, z0, z1):
    """Smooth solid of revolution, d inside the rib crests."""
    zs = [z0 + (z1 - z0) * i / 14.0 for i in range(15)]
    b = Part.BSplineCurve()
    b.interpolate([V(radius(z) - d, 0, z) for z in zs])
    w = Part.Wire([b.toShape(), Part.makeLine(V(radius(z1) - d, 0, z1), V(0, 0, z1)), Part.makeLine(V(0, 0, z1), V(0, 0, z0)),
                   Part.makeLine(V(0, 0, z0), V(radius(z0) - d, 0, z0))])
    return Part.Face(w).revolve(V(), V(0, 0, 1), 360)


def _plate(half, z_low, z_high, to_y, inset, n=26):
    """Outline (panel frame) of a panel whose half width at height z is half(z); inset > 0 makes it smaller."""
    zs = [z_low + (z_high - z_low) * (1 - math.cos(math.pi / 2 * i / n)) for i in range(n + 1)]
    pts = [(half(z) - inset, to_y(z)) for z in zs]
    return [(max(x, 0.0), y) for x, y in pts]


def _face_half(z, d=WALL):
    q = (radius(z) - d) ** 2 - yf(z) ** 2
    return math.sqrt(q) if q > 0 else 0.0


Z_TIP = 8.0
while _face_half(Z_TIP) <= 0:
    Z_TIP += 0.02
face_y = lambda z: (z - ZB) / COS


def petal(inset, d0, d1, top=Z_CROWN):
    """Petal prism in the face frame, from depth d0 to d1 (positive = into the case)."""
    zs = [Z_TIP + (top - Z_TIP) * (i / 24.0) ** 2 for i in range(25)]
    pts = [V(_face_half(z), face_y(z), 0) for z in zs]
    right = Part.BSplineCurve()
    right.interpolate([V(-p.x, p.y, 0) for p in reversed(pts[1:])] + pts)          # one smooth curve round the tip
    e = right.toShape()
    closed = Part.Wire([e, Part.makeLine(pts[-1], V(-pts[-1].x, pts[-1].y, 0))])
    f = Part.Face(closed)
    if abs(inset) > 1e-6:
        big = _long_petal()
        f = Part.Face(big.makeOffset2D(-inset, 0, False, False, False).Wires[0]) if inset else f
        y1 = face_y(top)
        f = f.common(Part.makePlane(200, 300, V(-100, y1 - 300, 0)))
        f = f.Faces[0]
    s = f.extrude(V(0, 0, -(d1 - d0)))
    s.translate(V(0, 0, -d0))
    return s


def _long_petal():
    """The petal carried 12 mm past the joint, so offsets stay clean at the top edge."""
    top = Z_CROWN + 12
    zs = [Z_TIP + (top - Z_TIP) * (i / 24.0) ** 2 for i in range(25)]
    pts = [V(_face_half(z), face_y(z), 0) for z in zs]
    c = Part.BSplineCurve()
    c.interpolate([V(-p.x, p.y, 0) for p in reversed(pts[1:])] + pts)
    return Part.Face(Part.Wire([c.toShape(), Part.makeLine(pts[-1], V(-pts[-1].x, pts[-1].y, 0))]))


def spine(inset, d0, d1, top=Z_CROWN, bottom=REAR_Z0):
    """Rear panel outline (hourglass) as a prism in the BACK frame."""
    half = lambda z: math.sqrt((radius(z) - WALL) ** 2 - YB ** 2) - inset
    z0 = bottom + inset
    zs = [z0 + (top - z0) * i / 16.0 for i in range(17)]
    a, b = Part.BSplineCurve(), Part.BSplineCurve()
    a.interpolate([V(half(z), z, 0) for z in zs])
    b.interpolate([V(-half(z), z, 0) for z in zs])
    w = Part.Wire(Part.__sortEdges__([a.toShape(), b.toShape(), Part.makeLine(V(half(z0), z0, 0), V(-half(z0), z0, 0)),
                                      Part.makeLine(V(half(top), top, 0), V(-half(top), top, 0))]))
    s = Part.Face(w).extrude(V(0, 0, -(d1 - d0)))
    s = s.makeFillet(max(6.0 - inset, 2.0), [e for e in s.Edges if e.BoundBox.ZLength > 0.5 and e.BoundBox.YMax < z0 + 0.1])
    s.translate(V(0, 0, -d0))
    return s


LEDGE = 2.6                 # thickness of the ledge behind the panels
FRAME_D = T_P + 0.15 + LEDGE


def half_space(pl, d0, d1):
    return moved(box(-90, 90, -150, 250, -d1, -d0), pl)


def body():
    outer = ribbed(Z_BODY, Z_CROWN)
    front_cut, back_cut = half_space(FACE, -90, 0), half_space(BACK, -90, 0)
    blank = outer.cut([front_cut, back_cut])
    hollow = blank.cut(bore(WALL, Z_BODY - 1, Z_CROWN + 1))
    # frames round the two openings, with the ledge the panels rest on
    fr = blank.common(half_space(FACE, 0, FRAME_D))
    rr = blank.common(half_space(BACK, 0, FRAME_D))
    s = hollow.multiFuse([fr, rr])
    adds, cuts = [], []
    cuts += [moved(petal(-0.2, -1, T_P + 0.15, Z_CROWN + 9), FACE), moved(petal(2.2, 0, 30, Z_CROWN + 9), FACE)]
    cuts += [moved(spine(-0.2, -1, T_P + 0.15), BACK), moved(spine(2.2, 0, 20), BACK)]
    inside = bore(WALL - 0.6, Z_BODY - 1, Z_CROWN)
    for x, y in BODY_SCREWS:                                    # posts for the crown, growing out of the wall at 45 degrees
        a = math.atan2(y, x)
        post = cyl(x, y, 3.8, Z_CROWN - 11, Z_CROWN).fuse(moved(box(0, 8, -3.8, 3.8, Z_CROWN - 11, Z_CROWN), T(x, y).multiply(RZ(math.degrees(a)))))
        low = moved(prism_y([(-3.8, Z_CROWN - 11), (8, Z_CROWN - 11), (8, Z_CROWN - 22.8)], -3.8, 3.8), T(x, y).multiply(RZ(math.degrees(a))))
        adds += [post.common(inside), low.common(inside)]
        cuts.append(cyl(x, y, PILOT / 2, Z_CROWN - 9.5, Z_CROWN + 1))
    base_in = bore(WALL - 0.6, Z_BODY, Z_BODY + 14)
    for x, y in BASE_SCREWS:
        a = math.degrees(math.atan2(y, x))
        adds.append(cyl(x, y, 3.8, Z_BODY, Z_BODY + 9).fuse(moved(box(0, 9, -3.8, 3.8, Z_BODY, Z_BODY + 9), T(x, y).multiply(RZ(a)))).common(base_in))
        cuts.append(cyl(x, y, PILOT / 2, Z_BODY - 1, Z_BODY + 8))
    cuts.append(box(-7.5, 7.5, 20, 60, Z_BODY - 1, Z_BODY + 1.6).fuse(           # arch for the USB cable
        Part.makeCylinder(7.5, 40, V(0, 20, Z_BODY + 1.5), V(0, 1, 0))))
    s = s.removeSplitter()
    return build(s, adds, cuts)


def _hook(x, y, w):
    """Hook at the lower edge of a panel (panel frame): reaches 2.4 mm behind the ledge, 45 degree underside for printing."""
    z0, z1 = -T_P + 0.3, -(FRAME_D + 0.25)
    pts = [(y + 6.5, z0), (y + 2.5, z0), (y + 2.5, z1 + 0.0), (y - 0.2, z1 - 2.7), (y - 0.2, z1 - 3.4), (y + 6.5, z1 - 3.4)]
    return prism_x(pts, x - w / 2, x + w / 2)


def _screw_block(pl, x, y, w=8.5, h=11.0, d=9.0):
    """Block on the back of a panel that takes a vertical crown screw. Returns (add, cut) in the panel frame."""
    add = moved(box(x - w / 2, x + w / 2, y - d, y + d, Z_CROWN - h, Z_CROWN - 0.15), pl.inverse())
    cut = moved(cyl(x, y, PILOT / 2, Z_CROWN - 9.5, Z_CROWN + 1), pl.inverse())
    return add, cut


def face():
    """The petal: screen, camera, light sensor and radar."""
    base = petal(0.0, 0, T_P)
    base = base.common(box(-90, 90, -150, face_y(Z_CROWN) - 0.15, -9, 9))
    adds, cuts = [], []
    for (a, c), p in ((board_mount(T_P), T()), (camera_mount(T_P), T(*CAM)), (light_mount(T_P, rails=True), T(*LIGHT)),
                      (radar_mount(T_P, rails=True), T(*RADAR))):
        adds += mv(a, p); cuts += mv(c, p)
    x1, y1, r = -LIGHT[0], LIGHT[1], 9.0                                # fine capsule line round light eye, camera and hidden radar
    line = rbox(-x1 - r, x1 + r, y1 - r, y1 + r, -0.4, 1, r - 0.01).cut(rbox(-x1 - r + 0.8, x1 + r - 0.8, y1 - r + 0.8, y1 + r - 0.8, -1, 2, r - 0.81))
    cuts.append(line)
    keep = petal(2.6, T_P - 0.3, 40)                                    # nothing may touch the ledge
    adds = [a.common(keep.fuse(box(-90, 90, -150, 90, -T_P, 0))) for a in adds]
    adds.append(_hook(0, face_y(Z_TIP) + 2.2 + 2.0, 7.0).common(petal(0.0, 0, 30)))
    for x, y in FRONT_SCREWS:
        a, c = _screw_block(FACE, x, y, w=16.0, h=8.0)
        a = a.cut(box(-29.9, 29.9, -90, 90, -90, 9))                            # room for the radar and light boards
        a = a.common(moved(box(-90, 90, -60, 1.0, 0, 200), FACE.inverse()))     # stays clear of the keys
        a = a.common(box(-90, 90, -90, 90, -17.5, -T_P + 0.3)).common(keep)                # inside the opening, so the face can tilt out
        a = a.common(moved(bore(WALL + 0.35, Z_TIP, Z_CROWN), FACE.inverse()))
        adds.append(a); cuts.append(c)
    return build(base, adds, cuts)


def rear():
    """Hourglass panel with the SEN69C (upright, inlets on top) and the CO sensor."""
    base = spine(0.0, 0, T_P)
    base = base.common(box(-90, 90, 0, Z_CROWN - 0.15, -9, 9))
    adds, cuts = [], []
    a, c = sen_mount(T_P)
    p = T(0, SEN_Z).multiply(RZ(90))
    adds += mv(a, p); cuts += mv(c, p)
    a, c = co_mount(T_P, -(T_P + 0.3 + CO_PROBE))
    adds += mv(a, T(0, CO_Z)); cuts += mv(c, T(0, CO_Z))
    keep = spine(2.6, T_P - 0.3, 45, top=Z_CROWN).fuse(box(-90, 90, -9, 190, -T_P, 0))
    adds = [x.common(keep) for x in adds]
    adds.append(_hook(-15, REAR_Z0 + 2.2, 7.0)); adds.append(_hook(15, REAR_Z0 + 2.2, 7.0))
    a, c = _screw_block(BACK, *REAR_SCREW, w=9.0, d=3.9)
    adds.append(a.common(box(-90, 90, 0, 190, -12, -T_P + 0.3))); cuts.append(c)
    for i in range(5):                                                  # warm air out
        x = (i - 2) * 6.5
        cuts.append(rbox(x - 1.4, x + 1.4, 141.5, 149.0, -T_P - 1, 1, 1.35))
    return build(base, adds, cuts)


def crown():
    """Sunken key deck inside a raised rim. The ribs run through the joint into the rim."""
    outer = ribbed(Z_CROWN, Z_RIM).cut([half_space(FACE, -90, 0), half_space(BACK, -90, 0)])
    well = bore(WALL - 0.2, Z_DECK, Z_RIM + 0.0).cut([half_space(FACE, -90, 3.1), half_space(BACK, -90, 3.1)])
    well = well.fuse(well.translated(V(0, 0, 2.0)))
    cuts = [well]
    for x, y in KEYS:
        cuts += mv(key_cut(Z_DECK - Z_CROWN), DECK.multiply(T(x, y)))
    cuts += mv(knob_cut(Z_DECK - Z_CROWN), DECK.multiply(T(*KNOB)))
    for x, y in FRONT_SCREWS + BODY_SCREWS + [REAR_SCREW]:
        cuts += csk_cut(x, y, Z_DECK, 4, extra=9)
    return build(outer, (), cuts)


def base():
    """Solid foot, a little smaller than the body, so the column floats on a shadow line."""
    r = R_BASE - 3.5
    s = cyl(0, 0, r, 0, Z_BODY).common(box(-60, 60, -60, YB - 3.5, -1, 9))
    s = s.makeChamfer(1.0, [e for e in s.Edges if e.BoundBox.ZMax < 0.01])
    cuts = []
    for x, y in BASE_SCREWS:
        cuts += csk_cut(x, y, 0, Z_BODY + 1, up=False)
    return build(s, (), cuts)


def knob():
    """The knob repeats the column: a small twisted, waisted cylinder. Z = 0 at the deck."""
    z0, z1, n, twist = 0.8, 20.0, 22, 60.0
    rk = lambda z: 11.2 + 1.1 * ((z - 11.0) / 9.0) ** 2
    zs = [z0 + (z1 - z0) * i / 9.0 for i in range(10)]
    s = reeds(n, zs, twist, lambda phi, z, q: rk(z) - 0.75 * smooth((z1 - z) / 3.0) * (1 - q), z0, z1, k=4)
    r = 30.0
    dish = Part.makeSphere(r, V(0, 0, z1 + r - 1.3))
    cuts = [dish, cyl(0, 0, 7.6, z0 - 1, 3.0), cone(0, 0, 2.99, 7.6, 6.8, 3.8), d_bore(3.0, 17.6)]
    return build(s, (), cuts)


def make():
    c = Case('Tower_Case', 'Tower Case')
    bone, black, copper = (0.90, 0.87, 0.81), (0.07, 0.07, 0.08), (0.80, 0.42, 0.22)
    c.part('Tower_Body', body(), bone)
    c.part('Petal_Face', moved(face(), FACE), black)
    c.part('Rear_Panel', moved(rear(), BACK), black)
    c.part('Crown', crown(), bone)
    c.part('Foot', base(), black)
    bp = FACE.multiply(T(0, 0, BOARD_Z))
    cam, li, rd = FACE.multiply(T(*CAM, CAM_Z)), FACE.multiply(T(*LIGHT, -(T_P + LIGHT_GAP))), FACE.multiply(T(*RADAR, RADAR_Z))
    c.part('Board_Frame', moved(board_frame(), bp), black)
    c.part('Camera_Bar', moved(camera_bar(), cam.multiply(T(0, 0, -10))), black)
    sen = BACK.multiply(T(0, SEN_Z, -T_P)).multiply(RZ(90))
    cl = [sen.multiply(T(33, 0, -SEN_BACK)), sen.multiply(T(-33, 0, -SEN_BACK)).multiply(RZ(180))]
    c.part('SEN69C_Clamp', [moved(sen_cleat(), p) for p in cl], black, qty=2)
    kn = DECK.multiply(T(*KNOB))
    c.part('Twist_Knob', moved(knob(), kn.multiply(RZ(KNOB_TURN))), copper)

    enc = kn.multiply(RZ(KNOB_TURN))
    c.hardware(place('board', bp) + place('usb', bp) + place('camera', cam) + place('light', li) + place('radar', rd))
    c.hardware(place('knob', enc.multiply(T(0, 0, -2.4))) + place('nut', enc))
    c.hardware(place('key1', DECK.multiply(T(*KEYS[0]))) + place('key2', DECK.multiply(T(*KEYS[1]))))
    c.hardware(place('sen', sen) + place('co', BACK.multiply(T(0, CO_Z, -T_P - 0.3 - CO_PROBE))))
    tip = lambda y: tuple(bp.multVec(V(0, y, -4.8)))
    x, y, z = tip(-53)
    c.hardware([('USB_cable', cable([tip(-45.4), (x, y, z), (0, -16, 9.5), (0, -8, 8.2), (0, 70, 8.2)]), (0.12, 0.12, 0.13))])
    k = lambda p, v: tuple(p.multVec(V(*v)))
    d = (1, 0, 0)
    fx, ln = ribbon([(k(bp, (0, -15.6, -4.6)), d, 12), (k(bp, (0, -18.0, -6.5)), d, 12), (k(bp, (0, -17.0, -10.2)), d, 12),
                     (k(bp, (0, 14, -11.2)), d, 11), (k(bp, (0, 25, -11.2)), d, 8), (k(cam, (0, -7.0, -9)), d, 8), (k(cam, (0, -4.4, -5.6)), d, 8)])
    c.hardware([('OV5640_flex', fx, (0.85, 0.6, 0.2))])
    c.notes['flex_length'] = ln
    up = App.Placement(V(), App.Rotation(V(1, 0, 0), 180))
    c.screws(10, [bp.multiply(T(x, y, -9.61)).multiply(up) for x, y in FRAME_SCREWS], 'frame')
    c.screws(8, [cam.multiply(T(s * 8, 0, -12.4)).multiply(up) for s in (-1, 1)], 'camera')
    c.screws(10, [p.multiply(T(0, 0, -3)).multiply(up) for p in cl], 'sen')
    c.screws(10, [T(x, y, Z_DECK) for x, y in FRONT_SCREWS + BODY_SCREWS + [REAR_SCREW]], 'crown')
    c.screws(10, [T(x, y, 0).multiply(up) for x, y in BASE_SCREWS], 'foot')
    c.anchor = dict(bp=bp, cam=cam, sen=sen, base=[(-42.5, 27.5)], width=85)
    c.print_rot = {'Tower_Body': App.Rotation(), 'Petal_Face': ('face', FACE), 'Rear_Panel': ('face', BACK), 'Crown': App.Rotation(),
                   'Foot': App.Rotation(), 'Board_Frame': ('back', bp), 'Camera_Bar': ('back', cam), 'SEN69C_Clamp': ('back', sen), 'Twist_Knob': ('up', kn)}
    return c
