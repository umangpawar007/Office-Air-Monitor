"""Optional case 2: RADIO. A wide 1960s pocket-radio shape with a speaker grille, a tuning dial and keys on top.

Built upright in local coordinates (front at y = 0), then leaned back 12 degrees on two sled feet.
"""
from p27lib import *

W, H, DEPTH = 158.0, 104.0, 50.0
T_F = 2.4            # front, sides, back cover
COVER = 2.4
HX = W / 2
YB = DEPTH - COVER   # shell ends here, cover behind it
R = 9.0              # corner radius
LEAN = 12.0
FOOT_H = 17.0        # height of the front bottom edge above the desk

BOARD = (16.0, 65.0)
CAM = (-17.8, 88.0)
LIGHT = (55.0, 78.0)
KNOB = (55.0, 32.0)
RADAR = (-60.0, 74.0)
CO = (-24.0, 35.0)
SEN = (-60.0, 41.0)
KEYS = [(-60.0, 25.0), (-40.0, 25.0)]
SHELL_SCREWS = [(-74.0, 5.0), (74.0, 5.0), (-74.0, 99.0), (74.0, 99.0), (-2.5, 6.0), (41.0, 98.0)]
RIBS_X = (-46.0, 46.0)
FOOT_SCREWS_Y = (12.0, 38.0)

FRONT = front_panel(0, 0, 0)
BACK = rear_panel(DEPTH, 0)
TOP = top_panel(0, H)
rad = math.radians


def outline(y0, y1, inset=0.0):
    """Rounded rectangle in x-z, extruded along y."""
    s = rbox(-HX + inset, HX - inset, inset, H - inset, -y1, -y0, max(R - inset, 1.0))     # drawn in x-y, then stood up
    return moved(s, App.Placement(V(), App.Rotation(V(1, 0, 0), 90)))


def shell():
    outer = outline(0, YB)
    e = [x for x in outer.Edges if x.BoundBox.YMax < 0.01]
    outer = outer.makeChamfer(1.2, e)
    blank = outer.cut(outline(T_F, YB + 1, T_F))
    adds, cuts = [], []
    # everything on the front
    for (a, c), p in ((board_mount(T_F), T(*BOARD)), (camera_mount(T_F), T(*CAM)), (light_mount(T_F), T(*LIGHT)),
                      (radar_mount(T_F), T(*RADAR)), (co_mount(T_F, -(T_F + 0.8 + CO_PROBE), hole=False), T(*CO))):
        q = FRONT.multiply(p)
        adds += mv(a, q); cuts += mv(c, q)
    cuts += mv(knob_cut(T_F), FRONT.multiply(T(*KNOB)))
    # speaker grille: 3.2 mm holes, 5.2 mm apart
    n = 0
    holes = []
    z = 11.0
    while z < 59:
        x = -73.0 + (2.6 if n % 2 else 0)
        while x <= -7.5:
            holes.append(Part.makeCylinder(1.6, 12, V(x, -6, z), V(0, 1, 0)).common(box(-90, 0, -1, T_F + 0.05, 0, 100)))
            x += 5.2
        z += 4.5; n += 1
    # tuning scale under the screen, 0.6 mm deep
    for i in range(17):
        x = -0.0 + i * 2.0
        h = 7.0 if i % 4 == 0 else 4.0
        cuts.append(box(x - 0.3, x + 0.3, -1, 0.6, 26, 26 + h))
    cuts.append(box(-0.3, 32.3, -1, 0.6, 22.6, 23.4))
    # dial ring marks
    for i in range(11):
        a = rad(-150 + i * 30)
        x, z = KNOB[0] + 21.6 * math.sin(a), KNOB[1] + 21.6 * math.cos(a)
        if z > 8.0:
            cuts.append(Part.makeCylinder(0.7, 1.6, V(x, -1, z), V(0, 1, 0)))
    cuts += mv(text('OFFICE AIR', 5.4), FRONT.multiply(T(-24.5, 66.5)))
    # corner posts for the back cover
    for x, z in SHELL_SCREWS:
        adds.append(Part.makeCylinder(3.7, YB - T_F + 0.3, V(x, T_F - 0.3, z), V(0, 1, 0)))
        cuts.append(Part.makeCylinder(PILOT / 2, 14, V(x, YB - 13.9, z), V(0, 1, 0)))
    for x, z in SHELL_SCREWS[4:]:
        zz = (0.5, z) if z < 50 else (z, H - 0.5)
        adds.append(box(x - 2.2, x + 2.2, T_F - 0.3, YB, *zz))
    # floor ribs that take the feet screws
    for x in RIBS_X:
        adds.append(box(x - 4, x + 4, T_F - 0.3, 43, T_F - 0.3, 9.4))
        for y in FOOT_SCREWS_Y:
            cuts.append(cyl(x, y, PILOT / 2, -1, 8.4))
    for x, y in KEYS:
        cuts += mv(key_cut(T_F), TOP.multiply(T(x, y)))
    s = build(blank, [a.common(outline(0.3, YB, 0.5)) for a in adds], cuts)
    return build(s, (), [Part.makeCompound(holes)])


def cover():
    blank = outline(YB, DEPTH)
    e = [x for x in blank.Edges if x.BoundBox.YMin > DEPTH - 0.01]
    blank = blank.makeChamfer(1.2, e)
    adds, cuts = [], []
    lip = outline(YB - 2.0, YB + 0.3, T_F + 0.2).cut(outline(YB - 3, YB + 1, T_F + 1.7))           # centring lip
    keep = [Part.makeCylinder(4.2, 6, V(x, YB - 4, z), V(0, 1, 0)) for x, z in SHELL_SCREWS]
    keep += [box(x - 2.7, x + 2.7, YB - 4, YB, 0, z) if z < 50 else box(x - 2.7, x + 2.7, YB - 4, YB, z, H) for x, z in SHELL_SCREWS[4:]]
    adds.append(lip.cut(keep))
    a, c = sen_mount(COVER)
    p = BACK.multiply(T(-SEN[0], SEN[1])).multiply(RZ(90))          # vents upright: outlet at the bottom, inlets at the top
    adds += mv(a, p); cuts += mv(c, p)
    for x, z in SHELL_SCREWS:
        cuts += mv(csk_cut(0, 0, 0, COVER + 3), BACK.multiply(T(-x, z)))
    cuts.append(moved(rbox(-9, 9, 4.6, 16.6, -COVER - 3, 1, 3.0), BACK.multiply(T(-BOARD[0], 0))))      # USB cable
    for i in range(12):                                                                                 # warm air out
        x = -14 + i * 5.6
        cuts.append(moved(rbox(-1.4, 1.4, 62, 88, -COVER - 1, 1, 1.35), BACK.multiply(T(-x, 0))))
    for i in range(7):                                                                                  # room air in behind the CO sensor
        x = -38 + i * 5.0
        cuts.append(moved(rbox(-1.4, 1.4, 20, 50, -COVER - 1, 1, 1.35), BACK.multiply(T(-x, 0))))
    return build(blank, adds, cuts)


def dial():
    """Large tuning dial, 38 mm, with a finger dimple. Z = 0 at the front face. Prints standing on its back."""
    z0, z1 = 0.8, 12.0
    s = cyl(0, 0, 19, z0, z1)
    s = s.makeChamfer(1.0, [e for e in s.Edges if e.BoundBox.ZMin > z1 - 0.01])
    hub = cyl(0, 0, 8.0, z1 - 1, 19.6)
    hub = hub.makeChamfer(1.0, [e for e in hub.Edges if e.BoundBox.ZMin > 19.5])
    cuts = [cyl(19.6 * math.cos(rad(i * 10)), 19.6 * math.sin(rad(i * 10)), 1.1, 0, 11) for i in range(36)]
    cuts += [cyl(0, 0, 7.6, z0 - 1, 3.0), cone(0, 0, 2.99, 7.6, 6.8, 3.8), d_bore(3.0, 17.9)]       # room for the nut, 45 degree roof
    cuts.append(Part.makeSphere(4.0, V(0, 13.4, z1 + 2.6)))                                      # finger dimple
    return build(s, [hub], cuts)


def foot(x):
    """Sled foot, drawn in desk coordinates. Printed on its side."""
    a = rad(LEAN)
    top = lambda y: FOOT_H - math.tan(a) * y
    y1 = DEPTH * math.cos(a)
    pts = [(3, 0), (76, 0), (78, 2), (78, 3.6), (y1 + 4, 4.0), (y1 - 1.0, top(y1 - 1.0)), (1.5, top(1.5)), (1.5, 1.5)]
    b = prism_x(pts, x - 7, x + 7)
    cuts = []
    for y in FOOT_SCREWS_Y:
        o = WORLD.multVec(V(x, y, 0)); n = WORLD.Rotation.multVec(V(0, 0, -1))
        head = 3.6
        cuts += [Part.makeCylinder(CLEAR / 2, 30, o - n * 1, n), Part.makeCone(CLEAR / 2, CSK_D / 2, 1.6, o + n * (head - 1.6), n),
                 Part.makeCylinder(CSK_D / 2, 30, o + n * head, n)]
    return build(b, (), cuts)


WORLD = App.Placement(V(0, 0, FOOT_H), App.Rotation(V(1, 0, 0), -LEAN))


def make():
    c = Case('P27_Radio_Case', 'P27 Radio Case')
    white, grey, orange, dark = (0.94, 0.93, 0.89), (0.8, 0.8, 0.77), (0.93, 0.42, 0.1), (0.2, 0.2, 0.21)
    loc = []                                                    # local parts, moved into the leaning position at the end

    def part(n, s, col, qty=1):
        s = s if isinstance(s, list) else [s]
        s = mv(s, WORLD)
        c.part(n, s if len(s) > 1 else s[0], col, qty=qty)

    part('Front_Shell', shell(), white)
    part('Back_Cover', cover(), grey)
    F = FRONT
    bp = F.multiply(T(*BOARD, BOARD_Z))
    cam, li, rd = F.multiply(T(*CAM, CAM_Z)), F.multiply(T(*LIGHT, -(T_F + LIGHT_GAP))), F.multiply(T(*RADAR, RADAR_Z))
    part('Board_Frame', moved(board_frame(), bp), grey)
    part('Camera_Bar', moved(camera_bar(), cam.multiply(T(0, 0, -10))), grey)
    part('Sensor_Bar', [moved(sensor_bar(), li.multiply(T(0, 0, -1.6))), moved(sensor_bar(), rd.multiply(T(0, 0, -1.0)))], grey, 2)
    sen = BACK.multiply(T(-SEN[0], SEN[1], -COVER)).multiply(RZ(90))
    cl = [sen.multiply(T(33, 0, -SEN_BACK)), sen.multiply(T(-33, 0, -SEN_BACK)).multiply(RZ(180))]
    part('SEN69C_Clamp', [moved(sen_cleat(), p) for p in cl], grey, 2)
    kn = F.multiply(T(*KNOB))
    part('Tuning_Dial', moved(dial(), kn), orange)
    c.part('Sled_Foot', [foot(x) for x in RIBS_X], dark, qty=2)

    hw = place('board', bp) + place('usb', bp) + place('camera', cam) + place('light', li) + place('radar', rd)
    hw += place('knob', kn.multiply(T(0, 0, -T_F))) + place('nut', kn)
    hw += place('key1', TOP.multiply(T(*KEYS[0]))) + place('key2', TOP.multiply(T(*KEYS[1])))
    hw += place('sen', sen) + place('co', F.multiply(T(*CO, -(T_F + 0.8 + CO_PROBE))))
    hw += place('battery', top_panel(33, 97.5, 12).multiply(RZ(90)))
    x = BOARD[0]
    hw.append(('USB_cable', cable([(x, 0, 0)] and [tuple(bp.multVec(V(0, -45.4, -4.8))), (x, 11.5, 15.5), (x, 17, 10.4), (x, 26, 9.6), (x, DEPTH + 16, 9.6)]),
               (0.12, 0.12, 0.13)))
    k = lambda p, v: tuple(p.multVec(V(*v)))
    d = (1, 0, 0)
    e = tuple(F.Rotation.multVec(V(0, 1, 0)))
    fx, ln = ribbon([(k(bp, (0, -15.6, -4.6)), d, 12), (k(bp, (0, -18.0, -6.5)), d, 12), (k(bp, (0, -17.0, -10.4)), d, 12),
                     (k(bp, (-3, -12, -12.4)), e, 11), (k(bp, (-21, -8, -13.2)), e, 9), (k(cam, (0, -14, -13.5)), d, 8),
                     (k(cam, (0, -8.0, -9)), d, 8), (k(cam, (0, -4.4, -5.6)), d, 8)])
    hw.append(('OV5640_flex', fx, (0.85, 0.6, 0.2)))
    c.notes['flex_length'] = ln
    c.hardware([(n, (located if n == 'Waveshare_components' else moved)(s, WORLD), col) for n, s, col in hw])
    up = App.Placement(V(), App.Rotation(V(1, 0, 0), 180))
    w = lambda ps: [WORLD.multiply(p) for p in ps]
    c.screws(10, w([bp.multiply(T(x, y, -9.61)).multiply(up) for x, y in FRAME_SCREWS]), 'frame')
    c.screws(8, w([cam.multiply(T(s * 8, 0, -12.4)).multiply(up) for s in (-1, 1)] + [li.multiply(T(s * 12, 0, -4.0)).multiply(up) for s in (-1, 1)]
                  + [rd.multiply(T(s * 12, 0, -3.4)).multiply(up) for s in (-1, 1)]), 'bars')
    c.screws(10, w([p.multiply(T(0, 0, -3)).multiply(up) for p in cl]), 'sen')
    c.screws(10, w([BACK.multiply(T(-x, z)) for x, z in SHELL_SCREWS]), 'cover')
    c.screws(10, w([T(x, y, -3.6).multiply(up) for x in RIBS_X for y in FOOT_SCREWS_Y]), 'feet')
    c.anchor = dict(bp=WORLD.multiply(bp), cam=WORLD.multiply(cam), sen=WORLD.multiply(sen), base=[(3, 78)], width=106)
    c.print_rot = {'Front_Shell': ('face', WORLD.multiply(F)), 'Back_Cover': ('face', WORLD.multiply(BACK)), 'Board_Frame': ('back', WORLD.multiply(bp)),
                   'Camera_Bar': ('back', WORLD.multiply(cam)), 'Sensor_Bar': ('back', WORLD.multiply(li)), 'SEN69C_Clamp': ('back', WORLD.multiply(sen)),
                   'Tuning_Dial': ('up', WORLD.multiply(kn)), 'Sled_Foot': App.Rotation(V(0, 1, 0), 90)}
    return c
