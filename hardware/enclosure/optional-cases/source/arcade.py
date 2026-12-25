"""Optional case: ARCADE. Screen above, controls below, drawn as one flowing S-curve.

A dark ribbon starts under the nose, runs over the control deck, sweeps up and becomes the screen. Two curved cheeks carry it.
World: x = right, y = to the back, z = up. Panel frame FACE: origin at the lower edge of the screen panel, Y up along it.
The body prints lying on its back, the ribbon standing on its side, everything else flat. No supports.
"""
from caselib import *
from caselib import _frame

rad = math.radians
LEAN, SLOPE = 14.0, 10.0            # screen leans back, deck slopes to the user
FACE = front_panel(0, 40, LEAN)
T_P = 2.4                           # ribbon, screen panel, cover
R_COVE, R_NOSE = 16.0, 10.7
HW, V_TOP, R_TOP = 42.0, 96.0, 14.0  # screen panel: half width, height, top corners
SEAT, LEDGE_D, LEDGE_X = T_P + 0.15, 5.2, HW - 2.2
T_B = 43.6                          # body depth; the cover comes behind it
LIP_Y = -31.0                       # end of the ribbon under the nose

BOARD = (0.0, 41.0)
CAM, LIGHT, RADAR = (0.0, 79.5), (-28.5, 79.5), (28.5, 77.0)
FACE_SCREWS = [(-35.5, 13.0), (35.5, 13.0)]
SEN, CO = (0.0, 2.5), (0.0, 80.5)
COVER_SCREWS = [(s * x, v) for s in (-1, 1) for x, v in ((48.5, -22.0), (48.5, 30.0), (47.5, 77.0))]
LIP_SCREWS = [(-36.0, -37.0), (36.0, -37.0)]
KNOB, KEYS = (-24.0, 0.0), [(6.5, 0.0), (27.5, 0.0)]         # on the deck
KNOB_TURN = -90.0                                             # encoder header points to the right

s14, c14, s10, c10 = math.sin(rad(LEAN)), math.cos(rad(LEAN)), math.sin(rad(SLOPE)), math.cos(rad(SLOPE))


def P(v, z=0.0):
    """Side view: point of the FACE frame (Y = v, Z = z) as world (y, z)."""
    q = FACE.multVec(V(0, v, z))
    return q.y, q.z


# ---------------------------------------------------------------- the ribbon line: screen, cove, deck, nose, lip
_t = R_COVE * math.tan(rad(90 - LEAN - SLOPE) / 2)
CORNER = P(-_t)                                               # where screen line and deck line would meet


def deck_z(y, d=0.0):
    return CORNER[1] + (y - CORNER[0]) * s10 / c10 - d / c10


NOSE = (CORNER[0] + (R_NOSE * (1 + 1 / c10) - CORNER[1]) * c10 / s10, R_NOSE)      # centre of the nose arc
DECK_LEN = math.hypot(NOSE[0] - CORNER[0], deck_z(NOSE[0]) - CORNER[1])
_u = DECK_LEN / 2 + 5.0
DECK = _frame(V(0, CORNER[0] - _u * c10, CORNER[1] - _u * s10), V(1, 0, 0), V(0, c10, s10), V(0, -s10, c10))


def line(d, top=0.0, lip=LIP_Y):
    """Edges of the ribbon line moved d into the case, from the screen (Y = top) to the end of the lip. x = 0."""
    q = lambda y, z: V(0, y, z)
    cc = P(0, R_COVE)                                         # centre of the cove, in the air
    r = R_COVE + d
    a0 = q(cc[0] + r * c14, cc[1] - r * s14)
    a1 = q(cc[0] + r * s10, cc[1] - r * c10)
    b = rad(-90 + 0.5 * (-LEAN + SLOPE) + 0.5 * (90 - 0))      # any point between the two ends
    am = V(0, (a0.y + a1.y) / 2 - cc[0], (a0.z + a1.z) / 2 - cc[1]); am.normalize(); am = q(cc[0], cc[1]) + am * r
    n, k = R_NOSE - d, NOSE
    n0, nm, n1 = q(k[0] - n * s10, k[1] + n * c10), q(k[0] - n, k[1]), q(k[0], k[1] - n)
    e = []
    top_pt = q(*P(top, -d))
    if (top_pt - a0).Length > 1e-6:
        e.append(Part.makeLine(top_pt, a0))
    e += [Part.Arc(a0, am, a1).toShape(), Part.makeLine(a1, n0), Part.Arc(n0, nm, n1).toShape(), Part.makeLine(n1, q(lip, d))]
    return e, top_pt, q(lip, d)


def band(d0, d1, half, top=0.0, lip=LIP_Y):
    """Ribbon between two depths, |x| < half."""
    e0, a0, b0 = line(d0, top, lip)
    e1, a1, b1 = line(d1, top, lip)
    w = Part.Wire(Part.__sortEdges__(e0 + e1 + [Part.makeLine(a0, a1), Part.makeLine(b0, b1)]))
    s = Part.Face(w).extrude(V(2 * half, 0, 0))
    s.translate(V(-half, 0, 0))
    return s if s.Volume > 0 else s.reversed()


# ---------------------------------------------------------------- body
SIDE = [(58.5, -75.0), (54.6, -12.0), (56.2, 35.0), (56.6, 62.0), (53.8, 82.0), (46.0, 96.2), (33.0, 103.2), (17.0, 105.8), (0.0, 106.4)]     # half width along FACE Y


def silhouette(inset, z0, z1):
    """Front view of the body, extruded along the screen normal (so these walls stand straight up in the print)."""
    pts = [V(max(x - inset, 0), v - (inset if v > 100 else inset * 0.6 if v > 85 else 0), 0) for x, v in SIDE]
    r = Part.BSplineCurve()
    r.interpolate(pts + [V(-p.x, p.y, 0) for p in reversed(pts[:-1])])
    w = Part.Wire([r.toShape(), Part.makeLine(V(-pts[0].x, pts[0].y, 0), pts[0])])
    s = Part.Face(w).extrude(V(0, 0, z1 - z0))
    s.translate(V(0, 0, z0))
    s = moved(s, FACE)
    return s if s.Volume > 0 else s.reversed()


def outside():
    """Side profile x silhouette, with large rounded edges on everything you can touch from the front."""
    e, top, lip = line(0.0, V_TOP + 1.0, LIP_Y)
    q = lambda v, z: V(0, *P(v, z))
    crest = Part.BezierCurve()
    crest.setPoles([top, q(V_TOP + 26, 0), q(111.0, -27.0), q(101.5, -T_B)])
    zf = (0 - P(0, -T_B)[1]) / c14
    heel = q(zf, -T_B)
    w = Part.Wire(Part.__sortEdges__(e + [crest.toShape(), Part.makeLine(q(101.5, -T_B), heel), Part.makeLine(heel, lip)]))
    s = Part.Face(w).extrude(V(160, 0, 0))
    s.translate(V(-80, 0, 0))
    s = s if s.Volume > 0 else s.reversed()
    s = s.common(silhouette(0, -80, 90))
    s = s.Solids[0]
    inv = FACE.inverse()
    edges = []
    for x in s.Edges:                                         # all but the floor, the back and the smooth joints of the side profile
        pts = x.discretize(9)
        across = min(p.x for p in pts) < -1 < 1 < max(p.x for p in pts) and x.Curve.TypeId.endswith('Line')
        if max(p.z for p in pts) > 0.05 and max(inv.multVec(p).z for p in pts) > -T_B + 0.05 and not across:
            edges.append(x)
    return s, edges


R_SOFT = 9.5
_OUT = {}


def blank():
    if 's' not in _OUT:
        s, edges = outside()
        _OUT['s'] = s.makeFillet(R_SOFT, edges).Solids[0]
    return _OUT['s']


def body():
    q = lambda v, z: P(v, z)
    front, back = -LEDGE_D, -T_B - 1
    sec = lambda x, t: Part.makePolygon([V(x, *q(v, z)) for v, z in
                                         [(-45, front - t), (V_TOP - 2.2, front - t), (101.5, front - t - (101.5 - V_TOP + 2.2)), (101.0, -30.5),
                                          (98.2, back), (-45, back), (-45, front - t)]])
    mid = Part.Face(sec(-LEDGE_X, 0)).extrude(V(2 * LEDGE_X, 0, 0))
    room = [mid] + [loft([sec(s * LEDGE_X, 0), sec(s * 56.0, 56.0 - LEDGE_X)]) for s in (-1, 1)]
    room = union([r if r.Volume > 0 else r.reversed() for r in room]).common(box(-80, 80, LIP_Y + 3, 200, 2.6, 300))
    # under the deck: pointed towards the nose (45 degrees to the print direction), ramp instead of a step in the floor
    y1 = NOSE[0] + 3.0
    zt, a1, a2 = deck_z(y1, LEDGE_D), rad(45 - LEAN), rad(45 + LEAN)
    k = (zt - LEDGE_D) / (math.sin(a1) + math.sin(a2) * math.cos(a1) / math.cos(a2))
    under = [(12, LEDGE_D), (12, deck_z(12, LEDGE_D)), (y1, zt), (y1 - k * math.cos(a1), zt - k * math.sin(a1)), (y1, LEDGE_D)]
    ramp = [(14, 2.6), (14, LEDGE_D + 0.1), (-8.0, LEDGE_D + 0.1), (-4.0, 2.6)]
    y2 = NOSE[0] + 15
    cove = [P(1, -5.0), P(1, -16.0), P(-20, -16.0), (y2, LEDGE_D + 5), (y2, deck_z(y2, 5.0))]
    room = union([room, prism_x(under, -70, 70), prism_x(ramp, -70, 70), prism_x(cove, -LEDGE_X, LEDGE_X)]).common(silhouette(2.8, -80, 90))
    s = blank().cut(room)
    adds, cuts = [], []
    # opening for ribbon and screen panel
    hole = band(-0.5, LEDGE_D + 0.2, LEDGE_X, top=2.0).common(box(-60, 60, -100, 60, LEDGE_D, 200))
    seat = band(-1.0, SEAT, HW + 0.2, top=2.0, lip=LIP_Y + 0.4)
    nose = box(-LEDGE_X, LEDGE_X, -75, NOSE[0] + 16, LEDGE_D, 60)              # free way for the controls when the ribbon slides in
    cuts += [hole, seat, nose, moved(panel_shape(-0.2, 1.0, -SEAT), FACE), moved(panel_shape(2.2, 1.0, -LEDGE_D - 0.3, bottom=-3), FACE)]
    # 45 degree fill under the round corners of the ledge
    r = R_TOP - 2.2
    s0 = LEDGE_X + V_TOP - 2.2 - 2 * r * (1 - math.sqrt(0.5))
    for k in (-1, 1):
        tri = []
        for t in (0.0, 14.0):
            cx, cv, q0 = LEDGE_X + t + 2, V_TOP - 2.2 + t + 2, s0 + t * math.sqrt(2)
            tri.append(Part.makePolygon([FACE.multVec(V(k * x, v, front - t)) for x, v in ((q0 - cv, cv), (cx, cv), (cx, q0 - cx), (q0 - cv, cv))]))
        adds.append(loft(tri).common(silhouette(1.4, -80, 90)).common(blank()))
    # tabs for the screws of the screen panel, 45 degree gussets for printing
    trim = silhouette(1.4, -80, 90)
    for x, v in FACE_SCREWS:
        k = 1 if x > 0 else -1
        z0 = -9.7
        pts = [(k * 31.0, z0), (k * 58.0, z0), (k * 58.0, z0 - 30.0), (k * 31.0, z0 - 3.0)]
        t = moved(prism_y(pts, v - 5.0, v + 5.0), FACE).common(trim)
        adds.append(t)
        cuts += mv([cyl(x, v, CLEAR / 2, 0, z0 - 4), cyl(x, v, 3.4, z0 - 2.8, -T_B - 1), cone(x, v, z0 - 2.81, CSK_D / 2, z0 - 1.1, CLEAR / 2)], FACE)
    for x, v in COVER_SCREWS:
        k = 1 if x > 0 else -1
        post = cyl(x, v, 3.8, -T_B, -T_B + 13).fuse(box(x, x + k * 9, v - 3.8, v + 3.8, -T_B, -T_B + 13))
        adds.append(moved(post, FACE).common(trim).common(box(-80, 80, -80, 200, 1.0, 300)))
        cuts.append(moved(cyl(x, v, PILOT / 2, -T_B - 1, -T_B + 11), FACE))
    for x, y in LIP_SCREWS:                                   # posts in the floor for the ribbon lip
        g = prism_x([(y - 4, 3.0), (y - 4, 11.6), (y + 4, 11.6), (y + 12.6, 3.0)], x - 4, x + 4)
        adds.append(g.common(silhouette(1.4, -80, 90)))
        cuts.append(cyl(x, y, PILOT / 2, 0, 10.4))
    return build(s, adds, cuts)


# ---------------------------------------------------------------- screen panel
def panel_shape(inset, z1, z0, bottom=0.0):
    """Arch-topped panel in the FACE frame. inset < 0 = larger."""
    r, w, t = R_TOP - inset, HW - inset, V_TOP - inset
    s = rbox(-w, w, bottom - 40, t, z0, z1, r)
    return s.common(box(-90, 90, bottom, 200, -90, 90))


def screen():
    b = panel_shape(0.0, 0, -T_P, bottom=0.15)
    adds, cuts = [], []
    for (a, c), p in ((board_mount(T_P), T(*BOARD)), (camera_mount(T_P), T(*CAM)), (light_mount(T_P, rails=True), T(*LIGHT)),
                      (radar_mount(T_P, rails=True), T(*RADAR))):
        adds += mv(a, p); cuts += mv(c, p)
    r = 9.0
    y = LIGHT[1]
    cuts.append(rbox(-28.5 - r, 28.5 + r, y - r, y + r, -0.4, 1, r - 0.01).cut(rbox(-28.5 - r + 0.8, 28.5 + r - 0.8, y - r + 0.8, y + r - 0.8, -1, 2, r - 0.81)))
    for x, v in FACE_SCREWS:
        adds.append(cyl(x, v, 3.6, -T_P + 0.3, -9.5))
        cuts.append(cyl(x, v, PILOT / 2, -1.2, -10))
    keep = panel_shape(2.6, 0, -60, bottom=0.15).fuse(panel_shape(0, 0, -T_P, bottom=0.15))
    adds = [a.common(keep) for a in adds]
    y = V_TOP - 2.2
    z0, z1 = -T_P + 0.3, -(LEDGE_D + 0.3)
    for x in (-13.0, 13.0):                                   # hooks behind the top edge, 45 degree underside
        pts = [(y - 5.5, z0), (y - 1.2, z0), (y - 1.2, z1), (y + 1.4, z1 - 2.6), (y + 1.4, z1 - 3.4), (y - 5.5, z1 - 3.4)]
        adds.append(prism_x(pts, x - 3.5, x + 3.5))
    return build(b, adds, cuts)


# ---------------------------------------------------------------- ribbon
def ribbon_part():
    s = band(0.0, T_P, HW, top=0.0)
    adds, cuts = [], []
    for k in (-1, 1):                                         # tongues behind the screen panel: the panel locks the ribbon
        pts = [P(v, -d) for v, d in ((-8, 2.2), (-5, SEAT + 2.2), (5, SEAT + 2.2), (5, SEAT + 0.05), (-0.1, SEAT + 0.05), (-0.1, 1.5), (-8, 1.5))]
        t = prism_x(pts, *sorted((k * 19.0, k * 39.5)))
        for poly, make_ in (([(20, -9), (20, -4), (29, 5.1), (30.5, 5.1), (39.5, -4), (39.5, -9)], prism_z), ([(20, 1), (20, -1.5), (23.6, -5.1), (35.9, -5.1), (39.5, -1.5), (39.5, 1)], prism_y)):
            t = t.common(moved(make_([(k * x, q) for x, q in poly], *((-9, 9) if make_ is prism_z else (-20, 20))), FACE))       # 45 degree ends for printing
        adds.append(t)
    for x, y in KEYS:
        cuts += mv(key_cut(T_P), DECK.multiply(T(x, y)))
    cuts += mv(knob_cut(T_P), DECK.multiply(T(*KNOB)))
    for x, y in LIP_SCREWS:
        cuts += csk_cut(x, y, 0, 6, up=False)
    return build(s, adds, cuts)


def cover():
    n = FACE.Rotation.multVec(V(0, 0, 1))
    cut_plane = moved(Part.makePlane(300, 400, V(-150, -200, -T_B + 0.02)), FACE)
    f = cut_plane.common(blank()).Faces[0]
    s = f.extrude(n * -T_P)
    s.translate(n * -0.02)
    s = moved(s, FACE.inverse())
    s = s if s.Volume > 0 else s.reversed()
    out = [e for e in s.Edges if e.BoundBox.ZMax < -T_B - T_P + 0.05]
    s = s.makeChamfer(1.4, out)
    s = moved(s, FACE).common(box(-80, 80, -80, 200, 0.0, 300))
    s = moved(s, FACE.inverse())
    adds, cuts = [], []
    fr = BACK.inverse()                                       # work in the BACK frame
    s = moved(moved(s, FACE), fr)
    a, c = sen_mount(T_P)
    adds += mv(a, T(*SEN)); cuts += mv(c, T(*SEN))
    a, c = co_mount(T_P, -(T_P + 0.3 + CO_PROBE))
    adds += mv(a, T(*CO)); cuts += mv(c, T(*CO))
    for x, v in COVER_SCREWS:
        cuts += csk_cut(x, v, 0, 4)
    for k in (-1, 1):                                         # warm air out, on both sides of the CO sensor
        for i in range(4):
            x = k * (24.5 + i * 4.6)
            cuts.append(rbox(x - 1.4, x + 1.4, 44.0 + i * 2, 64.0 - i * 2, -T_P - 1, 1, 1.35))
    cuts.append(box(-7.0, 7.0, -60, -22.0, -T_P - 1, 1).fuse(cyl(0, -22.0, 7.0, -T_P - 1, 1)))      # arch for the USB cable
    return build(s, adds, cuts)


BACK = FACE.multiply(App.Placement(V(0, 0, -T_B - T_P), App.Rotation(V(0, 1, 0), 180)))     # rear panel frame, X points to -x


def knob():
    """Soft dome with a finger dish. Z = 0 at the deck."""
    pts = [V(13.2, 0, 0.8), V(12.7, 0, 6.0), V(12.2, 0, 12.0), V(11.5, 0, 17.0), V(8.8, 0, 19.9)]
    b = Part.BSplineCurve(); b.interpolate(pts)
    top = Part.BSplineCurve(); top.interpolate([pts[-1], V(6.6, 0, 20.1), V(3.4, 0, 19.35), V(0, 0, 19.0)])
    w = Part.Wire([b.toShape(), top.toShape(), Part.makeLine(V(0, 0, 19.0), V(0, 0, 0.8)), Part.makeLine(V(0, 0, 0.8), pts[0])])
    s = Part.Face(w).revolve(V(), V(0, 0, 1), 360)
    s = s if s.Volume > 0 else s.reversed()
    return build(s, (), [cyl(0, 0, 7.6, 0, 3.0), cone(0, 0, 2.99, 7.6, 6.8, 3.8), d_bore(3.0, 17.6)])


def make():
    c = Case('Arcade_Case', 'Arcade Case')
    sage, black, coral = (0.50, 0.66, 0.66), (0.07, 0.07, 0.08), (0.93, 0.45, 0.30)
    c.part('Body', body(), sage)
    c.part('Ribbon', ribbon_part(), black)
    c.part('Screen_Panel', moved(screen(), FACE), black)
    c.part('Back_Cover', moved(cover(), BACK), sage)
    bp = FACE.multiply(T(*BOARD, BOARD_Z))
    cam, li, rd = FACE.multiply(T(*CAM, CAM_Z)), FACE.multiply(T(*LIGHT, -(T_P + LIGHT_GAP))), FACE.multiply(T(*RADAR, RADAR_Z))
    c.part('Board_Frame', moved(board_frame(), bp), black)
    c.part('Camera_Bar', moved(camera_bar(), cam.multiply(T(0, 0, -10))), black)
    sen = BACK.multiply(T(*SEN, -T_P))
    cl = [sen.multiply(T(33, 0, -SEN_BACK)), sen.multiply(T(-33, 0, -SEN_BACK)).multiply(RZ(180))]
    c.part('SEN69C_Clamp', [moved(sen_cleat(), p) for p in cl], black, qty=2)
    kn = DECK.multiply(T(*KNOB))
    enc = kn.multiply(RZ(KNOB_TURN))
    c.part('Dome_Knob', moved(knob(), enc), coral)
    c.hardware(place('board', bp) + place('usb', bp) + place('camera', cam) + place('light', li) + place('radar', rd))
    c.hardware(place('knob', enc.multiply(T(0, 0, -T_P))) + place('nut', enc))
    c.hardware(place('key1', DECK.multiply(T(*KEYS[0]))) + place('key2', DECK.multiply(T(*KEYS[1]))))
    c.hardware(place('sen', sen) + place('co', BACK.multiply(T(*CO, -T_P - 0.3 - CO_PROBE))))
    k = lambda p, v: tuple(p.multVec(V(*v)))
    exit_ = k(BACK, (0, -23.5, 0))
    c.hardware([('USB_cable', cable([k(bp, (0, -45.4, -4.8)), k(bp, (0, -55, -6.5)), k(BACK, (0, -23.0, -26)), (0, exit_[1], exit_[2]), (0, exit_[1] + 25, exit_[2] - 1.0)]),
                 (0.12, 0.12, 0.13))])
    d = (1, 0, 0)
    fx, ln = ribbon([(k(bp, (0, -15.6, -4.6)), d, 12), (k(bp, (0, -18.0, -6.5)), d, 12), (k(bp, (0, -17.0, -10.2)), d, 12),
                     (k(bp, (0, 14, -11.2)), d, 11), (k(bp, (0, 25, -11.2)), d, 8), (k(cam, (0, -7.0, -9)), d, 8), (k(cam, (0, -4.4, -5.6)), d, 8)])
    c.hardware([('OV5640_flex', fx, (0.85, 0.6, 0.2))])
    c.notes['flex_length'] = ln
    up = App.Placement(V(), App.Rotation(V(1, 0, 0), 180))
    c.screws(10, [bp.multiply(T(x, y, -9.61)).multiply(up) for x, y in FRAME_SCREWS], 'frame')
    c.screws(8, [cam.multiply(T(s * 8, 0, -12.4)).multiply(up) for s in (-1, 1)], 'camera')
    c.screws(10, [p.multiply(T(0, 0, -3)).multiply(up) for p in cl], 'sen')
    c.screws(10, [FACE.multiply(T(x, v, -12.5)).multiply(up) for x, v in FACE_SCREWS], 'screen')
    c.screws(10, [BACK.multiply(T(x, v, 0)) for x, v in COVER_SCREWS], 'cover')
    c.screws(10, [T(x, y, 0).multiply(up) for x, y in LIP_SCREWS], 'lip')
    c.anchor = dict(bp=bp, cam=cam, sen=sen, base=[(NOSE[0], P(-30, -T_B)[0])], width=112)
    c.print_rot = {'Body': ('back', FACE), 'Ribbon': App.Rotation(V(0, 1, 0), 90), 'Screen_Panel': ('face', FACE), 'Back_Cover': ('face', BACK),
                   'Board_Frame': ('back', bp), 'Camera_Bar': ('back', cam), 'SEN69C_Clamp': ('back', sen), 'Dome_Knob': ('up', kn)}
    return c
