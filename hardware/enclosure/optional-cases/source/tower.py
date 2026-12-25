"""Optional case 3: TOWER. An Art Deco skyscraper.

The whole front (screen, camera, light sensor, radar) is one panel that slides in from the top like an elevator.
The roof carries the two keys with the knob between them as the crown. The front leans back 10 degrees.
"""
from p27lib import *

W, D = 82.0, 78.0
WALL = 2.4
Z0, Z1 = 16.0, 139.0        # body (above the plinth, below the roof)
LEAN = 10.0
T_P = 2.4
SLOT = 3.0                  # panel sits 3 mm behind the pillars
PW = 34.2                   # half width of the front panel
OPEN = 31.5                 # half width of the front opening
PANEL_LEN = 124.4
ROOF_T = 3.0
HI = W / 2 - WALL
rad = math.radians
TAN, COS, SIN = math.tan(rad(LEAN)), math.cos(rad(LEAN)), math.sin(rad(LEAN))

yf = lambda z: z * TAN                               # front plane of the pillars
FACE = front_panel(yf(Z0) + SLOT / COS, Z0, LEAN)    # front panel frame (outer face of the panel, Y = 0 at the bottom)
BACK = rear_panel(D, 0)
ROOF_Z = Z1 + ROOF_T
ROOF = top_panel(0, ROOF_Z)

BOARD = (0.0, 56.0)
CAM = (0.0, 56.0 + 38.5)
LIGHT = (-21.0, 56.0 + 46.3)
RADAR = (21.0, 56.0 + 49.0)
KNOB_Y = 40.0
KEYS = [(-24.0, KNOB_Y), (24.0, KNOB_Y)]
SEN_Z = Z0 + 12.95          # the sensor stands on the plinth
CO_Z = 87.5
PILLAR_X = 37.7
ROOF_SCREWS = [(-PILLAR_X, yf(Z1) + 4.4), (PILLAR_X, yf(Z1) + 4.4), (-34.6, D - 6.4), (34.6, D - 6.4)]
BASE_SCREWS = [(-PILLAR_X, yf(Z0) + 4.6), (PILLAR_X, yf(Z0) + 4.6), (-34.6, D - 6.4), (34.6, D - 6.4)]


def slab(d0, d1, x0, x1, z0=Z0 - 1, z1=Z1 + 1):
    """Block between two planes parallel to the front, d measured straight into the case."""
    a, b = d0 / COS, d1 / COS
    return prism_x([(yf(z0) + a, z0), (yf(z0) + b, z0), (yf(z1) + b, z1), (yf(z1) + a, z1)], x0, x1)


def body():
    outer = prism_x([(yf(Z0), Z0), (D, Z0), (D, Z1), (yf(Z1), Z1)], -W / 2, W / 2)
    vert = [e for e in outer.Edges if abs(abs(e.CenterOfMass.x) - W / 2) < 0.01 and e.BoundBox.ZLength > 50 and e.CenterOfMass.y > 60]
    outer = outer.makeFillet(5.0, vert)
    hollow = slab(8.6, 300, -HI, HI).common(box(-HI, HI, -10, D - WALL, 0, 200))
    lip_open = slab(-1, 9, -OPEN, OPEN)                                  # front opening, open at the top
    groove = slab(SLOT - 0.15, SLOT + T_P + 0.15, -PW - 0.3, PW + 0.3)     # elevator rail
    blank = outer.cut([hollow, lip_open, groove]).removeSplitter()
    adds, cuts = [], []
    for s in (-1, 1):                                                    # rear corner posts for roof and plinth screws
        adds.append(box(s * 30.6, s * (HI + 0.3), D - 10.6, D - WALL + 0.3, Z0, Z1))
    # SEN69C: slides up from below between two rails, the plinth closes it in
    sy = D - WALL - SEN_BACK
    for s in (-1, 1):
        adds.append(box(s * 27.9, s * 30.9, sy - 2.6, D - WALL + 0.3, Z0, Z0 + 26.4))
        adds.append(box(s * 24.4, s * 30.9, sy - 2.6, sy - 0.15, Z0, Z0 + 26.4))
        # top stop with a 45 degree underside
        adds.append(prism_y([(s * 30.8, Z0 + 23.0), (s * 30.8, Z0 + 29.2), (s * 24.6, Z0 + 29.2)], D - WALL - 7, D - WALL + 0.3))
    cuts += mv(sen_windows(WALL), BACK.multiply(T(0, SEN_Z)))
    # CO sensor: drops into two fins from the top
    fy = D - WALL - 0.3 - CO_PROBE                     # probe side of the board
    zb = CO_Z - 20.5
    for s in (-1, 1):
        x0, x1 = s * 14.7, s * 18.0
        prof = lambda y0: [(D - WALL + 0.3, zb - 1.8 - (D - WALL - y0)), (D - WALL + 0.3, CO_Z + 16.5), (y0, CO_Z + 16.5), (y0, zb - 1.8)]
        fin = prism_x(prof(fy - 1.6 - 2.6), min(x0, x1), max(x0, x1))
        adds.append(fin)
        cuts.append(box(s * 14.0, s * 16.2, fy - 1.6 - 0.25, fy + 0.1, zb, CO_Z + 20))
    r = 10.7
    tear = cyl(0, 0, r, -WALL - 1, 1).fuse(prism_z([(-r * 0.7071, r * 0.7071), (-3.0, r * 1.4142 - 3.0), (3.0, r * 1.4142 - 3.0), (r * 0.7071, r * 0.7071)],
                                                  -WALL - 1, 1))
    cuts.append(moved(tear, BACK.multiply(T(0, CO_Z))))
    # Art Deco flutes: pillars and side walls, 0.8 mm deep
    for s in (-1, 1):
        cuts.append(slab(-1, 0.8, s * 36.25 - 0.9, s * 36.25 + 0.9, Z0 + 6, Z1 - 6))
        for i in range(6):
            y = 34 + i * 7
            cuts.append(rbox(-0.9, 0.9, Z0 + 6, Z1 - 6 - abs(i - 2.5) * 5, -0.8, 1, 0.85).transformed(
                App.Placement(V(s * W / 2, y, 0), App.Rotation(V(0, s, 0), V(0, 0, 1), V(s, 0, 0), 'ZXY')).toMatrix(), True))
    for i in range(5):                                                    # rear windows of the skyscraper = warm air out
        x = -20 + i * 10.0
        cuts.append(moved(box(-1.6, 1.6, 106, 128, -WALL - 1, 1), BACK.multiply(T(x, 0))))
    for x, y in ROOF_SCREWS:
        cuts.append(cyl(x, y, PILOT / 2, Z1 - 9, Z1 + 1))
    for x, y in BASE_SCREWS:
        cuts.append(cyl(x, y, PILOT / 2, Z0 - 1, Z0 + 9))
    return build(blank, adds, cuts)


def front():
    """The elevator: everything that faces the user."""
    base = box(-PW, PW, 0.7, PANEL_LEN, -T_P, 0)
    adds, cuts = [], []
    for (a, c), p in ((board_mount(T_P), T(*BOARD)), (camera_mount(T_P), T(*CAM)), (light_mount(T_P, rails=True), T(*LIGHT)),
                      (radar_mount(T_P, rails=True), T(*RADAR))):
        adds += mv(a, p); cuts += mv(c, p)
    # stepped deco frame round the screen and the street door below it
    for d, y0, y1 in ((19.0, 56 - 25.5, 56 + 23.6), (21.6, 56 - 28.1, 56 + 26.2)):
        cuts.append(box(-d, d, y0, y1, -0.6, 1).cut(box(-d + 0.9, d - 0.9, y0 + 0.9, y1 - 0.9, -2, 2)))
    for h, x in ((20, 0), (17, 5), (13, 10), (9, 15)):
        for s in ((-1, 1) if x else (1,)):
            cuts.append(box(s * x - 0.8, s * x + 0.8, 3.0, 3.0 + h, -0.6, 1))
    return build(base, adds, cuts)


def roof():
    y0, y1 = yf(Z1) , D
    b = box(-W / 2, W / 2, y0, y1, Z1, ROOF_Z)
    b = b.makeFillet(5.0, [e for e in b.Edges if e.BoundBox.ZLength > 1 and e.CenterOfMass.y > 60])
    b = b.makeChamfer(1.0, [e for e in b.Edges if e.BoundBox.ZMin > ROOF_Z - 0.01])
    cuts = []
    for x, y in KEYS:
        cuts += mv(key_cut(ROOF_T), ROOF.multiply(T(x, y)))
    cuts += mv(knob_cut(ROOF_T), ROOF.multiply(T(0, KNOB_Y)))
    cuts.append(box(-11, 11, KNOB_Y - 9, D - 8, Z1 - 1, Z1 + ROOF_T - 2.4))          # 2.4 mm under the knob so the nut has enough thread
    for x, y in ROOF_SCREWS:
        cuts += csk_cut(x, y, ROOF_Z, ROOF_T + 1)
    for i in range(7):                                                                # warm air out
        x = -18 + i * 6.0
        cuts.append(rbox(x - 1.4, x + 1.4, 60, 71, Z1 - 1, ROOF_Z + 1, 1.35))
    return build(b, (), cuts)


def plinth():
    """Two-step base. Printed upside down; the cable lies in the open underside and leaves at the back."""
    w1, w2 = W / 2 + 7, W / 2 + 3.5
    f1, f2, r1, r2 = -6.0, -2.5, D + 6, D + 2.5
    low = rbox(-w1, w1, f1, r1, 0, 8, 9.0)                        # 45 degree moulding: no ledge in the air when printed upside down
    low = low.makeChamfer(3.5, [e for e in low.Edges if e.BoundBox.ZMin > 7.99])
    s = low.fuse(rbox(-w2, w2, f2, r2, 7.9, Z0, 5.5))
    inner = rbox(-w1 + 3, w1 - 3, f1 + 3, r1 - 3, -1, 8.5, 6.0)
    inner = inner.makeChamfer(3.5, [e for e in inner.Edges if e.BoundBox.ZMin > 8.49])
    inner2 = rbox(-w2 + 3, w2 - 3, f2 + 3, r2 - 3, 4.9, Z0 - 3.0, 2.5)
    hole = box(-29, 29, yf(Z0) + 11, D - WALL - SEN_BACK - 4, Z0 - 4, Z0 + 1)            # cables come down here
    cuts = [inner, inner2, hole, box(-9, 9, D - 8, r1 + 1, -1, 9.0)]
    s = s.cut(cuts[0:2]).removeSplitter()
    adds = [cyl(x, y, 4.6, 5.2, Z0 - 1) for x, y in BASE_SCREWS]
    c2 = cuts[2:]
    for x, y in BASE_SCREWS:
        c2 += [cyl(x, y, CLEAR / 2, 0, Z0 + 1), cone(x, y, Z0 - 4.6 + 0.0, CSK_D / 2, Z0 - 3.0, CLEAR / 2), cyl(x, y, CSK_D / 2, 0, Z0 - 4.59)]
    return build(s, adds, c2)


def crown():
    """Stepped skyscraper crown = the knob. Z = 0 at the roof."""
    tiers = [(12.8, 0.8, 13.0), (10.2, 12.9, 18.0), (7.4, 17.9, 22.0), (4.2, 21.9, 25.5)]
    ts = []
    for r, z0, z1 in tiers:
        t = prism_z([(r * math.cos(rad(22.5 + i * 45)) / math.cos(rad(22.5)), r * math.sin(rad(22.5 + i * 45)) / math.cos(rad(22.5))) for i in range(8)], z0, z1)
        ts.append(t.makeChamfer(0.6, [e for e in t.Edges if e.BoundBox.ZMin > z1 - 0.01]))
    ts.append(cone(0, 0, 25.4, 1.9, 33.0, 0.9))
    cuts = [cyl(0, 0, 7.6, 0, 3.0), cone(0, 0, 2.99, 7.6, 6.8, 3.8), d_bore(3.0, 17.9)]
    for i in range(8):
        a = i * 45
        for k in (-3.2, 0, 3.2):
            cuts.append(moved(box(12.3, 14, k - 0.6, k + 0.6, 2.8, 11.4), RZ(a)))
    return build(ts[0], ts[1:], cuts)


def make():
    c = Case('P27_Tower_Case', 'P27 Tower Case')
    stone, bronze, dark = (0.86, 0.82, 0.73), (0.72, 0.5, 0.25), (0.16, 0.2, 0.22)
    c.part('Tower_Body', body(), dark)
    c.part('Front_Panel', moved(front(), FACE), stone)
    c.part('Roof', roof(), stone)
    c.part('Plinth', plinth(), stone)
    bp = FACE.multiply(T(*BOARD, BOARD_Z))
    cam, li, rd = FACE.multiply(T(*CAM, CAM_Z)), FACE.multiply(T(*LIGHT, -(T_P + LIGHT_GAP))), FACE.multiply(T(*RADAR, RADAR_Z))
    c.part('Board_Frame', moved(board_frame(), bp), stone)
    c.part('Camera_Bar', moved(camera_bar(), cam.multiply(T(0, 0, -10))), stone)
    kn = ROOF.multiply(T(0, KNOB_Y))
    c.part('Crown_Knob', moved(crown(), kn), bronze)

    sen = BACK.multiply(T(0, SEN_Z, -WALL))
    c.hardware(place('board', bp) + place('usb', bp) + place('camera', cam) + place('light', li) + place('radar', rd))
    c.hardware(place('knob', kn.multiply(T(0, 0, -2.4))) + place('nut', kn))
    c.hardware(place('key1', ROOF.multiply(T(*KEYS[0]))) + place('key2', ROOF.multiply(T(*KEYS[1]))))
    c.hardware(place('sen', sen) + place('co', BACK.multiply(T(0, CO_Z, -WALL - 0.3 - CO_PROBE))))
    c.hardware(place('battery', _frame_x(-HI + 0.2, 50, 65)))
    tip = lambda y: tuple(bp.multVec(V(0, y, -4.8)))
    x, y, z = tip(-53)
    c.hardware([('USB_cable', cable([tip(-45.4), (x, y, z), (0, y + 5, 8.5), (0, y + 12, 4.6), (0, D + 18, 4.6)]), (0.12, 0.12, 0.13))])
    k = lambda p, v: tuple(p.multVec(V(*v)))
    d = (1, 0, 0)
    fx, ln = ribbon([(k(bp, (0, -15.6, -4.6)), d, 12), (k(bp, (0, -18.0, -6.5)), d, 12), (k(bp, (0, -17.0, -10.2)), d, 12),
                     (k(bp, (0, 14, -11.2)), d, 11), (k(bp, (0, 25, -11.2)), d, 8), (k(cam, (0, -7.0, -9)), d, 8), (k(cam, (0, -4.4, -5.6)), d, 8)])
    c.hardware([('OV5640_flex', fx, (0.85, 0.6, 0.2))])
    c.notes['flex_length'] = ln
    up = App.Placement(V(), App.Rotation(V(1, 0, 0), 180))
    c.screws(10, [bp.multiply(T(x, y, -9.61)).multiply(up) for x, y in FRAME_SCREWS], 'frame')
    c.screws(8, [cam.multiply(T(s * 8, 0, -12.4)).multiply(up) for s in (-1, 1)], 'camera')
    c.screws(10, [T(x, y, ROOF_Z) for x, y in ROOF_SCREWS], 'roof')
    c.screws(10, [T(x, y, Z0 - 4.6).multiply(up) for x, y in BASE_SCREWS], 'base')
    c.anchor = dict(bp=bp, cam=cam, sen=sen, base=[(-6, D + 6)], width=W + 14)
    c.print_rot = {'Tower_Body': App.Rotation(), 'Front_Panel': ('face', FACE), 'Roof': App.Rotation(V(1, 0, 0), 180), 'Plinth': App.Rotation(V(1, 0, 0), 180),
                   'Board_Frame': ('back', bp), 'Camera_Bar': ('back', cam), 'Crown_Knob': ('up', kn)}
    return c


def _frame_x(x, y, z):
    """Panel frame on the inside of the left wall."""
    m = App.Matrix(0, 0, -1, x, 0, 1, 0, y, 1, 0, 0, z, 0, 0, 0, 1)
    return App.Placement(m).multiply(RZ(90))
