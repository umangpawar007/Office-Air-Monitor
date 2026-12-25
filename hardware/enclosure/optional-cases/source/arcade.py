"""Optional case 1: ARCADE. A desk-size arcade cabinet.

x = right, y = to the back, z = up. The body is an open box printed on its back; the control deck, screen
panel and marquee are separate panels printed face down and screwed in through the side walls.
"""
from p27lib import *

W = 96.0            # outside width
SW = 3.0            # side walls
WALL = 2.8          # floor, roof, back
T_P = 2.4           # panels
D = 112.0           # depth
HI = W / 2 - SW     # inside half width = 45
GAP = 0.25          # panel to side wall
PX = HI - GAP

DECK_ANGLE, DECK_LEN = 12.0, 48.0
SCREEN_LEAN, SCREEN_LEN = 15.0, 79.0
MARQ_LEAN, MARQ_LEN = 8.0, 35.5
MARQ_FWD = 9.0      # marquee sticks out in front of the screen

rad = math.radians
B = (0.0, 20.0)                                                                             # top of the kick plate
C = (B[0] + DECK_LEN * math.cos(rad(DECK_ANGLE)), B[1] + DECK_LEN * math.sin(rad(DECK_ANGLE)))      # deck / screen
E = (C[0] + SCREEN_LEN * math.sin(rad(SCREEN_LEAN)), C[1] + SCREEN_LEN * math.cos(rad(SCREEN_LEAN)))  # screen top
M1 = (E[0] - MARQ_FWD, E[1] + 0.4)
M2 = (M1[0] + MARQ_LEN * math.sin(rad(MARQ_LEAN)), M1[1] + MARQ_LEN * math.cos(rad(MARQ_LEAN)))
ROOF_BACK = M2[1] - 9.0

DECK = front_panel(B[0], B[1], 90 - DECK_ANGLE)
SCREEN = front_panel(C[0], C[1], SCREEN_LEAN)
MARQ = front_panel(M1[0], M1[1], MARQ_LEAN)
BACK = rear_panel(D, 0)

S_BOARD = 41.0                          # board origin along the screen panel
CAM = (-32.8, S_BOARD + 13)
LIGHT = (32.0, S_BOARD + 13)
RADAR = (26.0, 16.6)
KNOB = (-25.0, 24.0)
KEYS = [(6.0, 24.0), (26.0, 24.0)]
SEN_Z, CO_X, CO_Z = 30.5, 21.0, 78.0
CO_FRONT = -(WALL + 0.3 + CO_PROBE)     # probe ends just inside the wall, so the board can slide down its rails


def side_outline():
    """Side walls stand 3 mm proud of the panels, like real cabinet sides."""
    k = offset_line((0, 0), B, 3)
    d = offset_line(B, C, 3)
    s = offset_line(C, E, 3)
    m = offset_line(M1, M2, 3)
    r = offset_line(M2, (D, ROOF_BACK), 0)
    p1 = cross_pt(k, d); p2 = cross_pt(d, s)
    soffit = ((0, M1[1] - 3), (1, 0))
    p3 = cross_pt(s, soffit); p4 = cross_pt(m, soffit); p5 = cross_pt(m, r)
    return [(p1[0], 0), p1, p2, p3, p4, p5, (D, ROOF_BACK), (D, 0)]


def blocks(pts, t=T_P, size=8.0, depth=10.0):
    """Screw blocks on both ends of a panel. pts = Y positions. Screws come through the side walls."""
    adds, cuts = [], []
    for y in pts:
        for s in (-1, 1):
            adds.append(box(s * (PX - 7.5), s * PX, y - size / 2, y + size / 2, -t + 0.3, -depth))
            cuts.append(Part.makeCylinder(PILOT / 2, 7.0, V(s * (PX + 0.01), y, -6.4), V(-s, 0, 0)))
    return adds, cuts


DECK_B, SCREEN_B, MARQ_B = [9.0, 41.0], [8.0, 71.0], [8.0, 26.0]
MARQ_H = MARQ_LEN - WALL / math.cos(rad(MARQ_LEAN)) - 0.7       # marquee tucks in under the roof


def deck():
    t = T_P
    a = rad(DECK_ANGLE)
    # panel frame of the deck: Y up the slope, Z out. The kick plate hangs from the front edge (Y = 0), vertical in the case.
    base = box(-PX, PX, 0, DECK_LEN - 0.4, -t, 0)
    # kick plate, given in world (y, z) and turned into the panel frame
    kick = prism_x([(0, 3.0), (0, B[1]), (t, B[1]), (t, 3.0)], -PX, PX)
    corner = prism_x([(0, B[1] - 3), (0, B[1]), (6, B[1] + 6 * math.tan(a)), (6, B[1] + 6 * math.tan(a) - t), (t, B[1] - 3)], -PX, PX)
    kick = moved(kick.fuse(corner), DECK.inverse())
    adds, cuts = blocks(DECK_B)
    # coin door: two grooves and two coin slots, just for the look
    door = []
    for s in (-1, 1):
        door += [box(s * 3, s * 21, 5.4, 15.6, 0, 1).cut(box(s * 3.8, s * 20.2, 6.2, 14.8, -1, 2)),
                 box(s * 11.4, s * 12.6, 7.8, 13.2, 0, 1)]
    door = [moved(s.translated(V(0, 0, -0.6)), front_panel(0, 0, 0)) for s in door]
    cuts += [moved(s, DECK.inverse()) for s in door]
    for x, y in KEYS:
        cuts += mv(key_cut(t), T(x, y))
    cuts += mv(knob_cut(t), T(*KNOB))
    return build(base, [kick] + adds, cuts)


def screen():
    base = box(-PX, PX, 0.3, SCREEN_LEN - 0.3, -T_P, 0)
    adds, cuts = blocks(SCREEN_B)
    for (a, c), p in ((board_mount(T_P), T(0, S_BOARD)), (camera_mount(T_P), T(*CAM)), (light_mount(T_P, rails=True), T(*LIGHT))):
        adds += mv(a, p); cuts += mv(c, p)
    return build(base, adds, cuts)


def marquee():
    base = box(-PX, PX, 0, MARQ_H, -T_P, 0)
    # soffit: closes the step between marquee and screen, horizontal in the case
    y_end = E[0] + 6.0
    soffit = moved(prism_x([(M1[0], M1[1]), (y_end, M1[1]), (y_end, M1[1] + T_P), (M1[0], M1[1] + T_P)], -PX, PX), MARQ.inverse())
    soffit = soffit.common(box(-60, 60, -20, 60, -60, 0))
    adds, cuts = blocks(MARQ_B)
    a, c = radar_mount(T_P, rails=True)
    adds += mv(a, T(*RADAR)); cuts += mv(c, T(*RADAR))
    cuts += mv(text('OFFICE AIR', 9.0), T(-13.5, 18.2))
    for y in (9.2, 10.8):
        cuts.append(box(-39.5, 12.5, y - 0.4, y + 0.4, -0.6, 0.1))
    return build(base, [soffit] + adds, cuts)


def body():
    o = side_outline()
    outer = prism_x(o, -W / 2, W / 2)
    # inside: everything in front of the panels is cut away between the side walls
    z_roof = lambda y: M2[1] + (ROOF_BACK - M2[1]) * (y - M2[0]) / (D - M2[0])
    ys = M2[0] - 0.5
    y0 = -20
    inner = prism_x([(T_P + 0.3, WALL), (D - WALL, WALL), (D - WALL, z_roof(D - WALL) - WALL),
                     (ys, z_roof(ys) - WALL), (ys - 1, z_roof(ys) - WALL), (y0, z_roof(ys) - WALL), (y0, 2.6), (T_P + 0.3, 2.6)], -HI, HI)
    front = prism_x([(y0, -1), (y0, 60), (T_P + 0.3, 60), (T_P + 0.3, -1)], -HI, HI)
    adds, cuts = [], []
    a, c = sen_mount(WALL)
    p = BACK.multiply(T(0, SEN_Z))
    adds += mv(a, p); cuts += mv(c, p)
    a, c = co_mount(WALL, CO_FRONT)
    p = BACK.multiply(T(-CO_X, CO_Z))
    adds += mv(a, p); cuts += mv(c, p)
    cuts.append(moved(rbox(-9, 9, 3.4, 13.4, -WALL - 1, 1, 3.0), BACK))                          # USB cable
    for i in range(9):                                                                           # warm air out at the top
        x = -36 + i * 9.0
        cuts.append(moved(rbox(x - 1.5, x + 1.5, 108, 121, -WALL - 1, 1, 1.45), BACK))
    for i in range(4):
        x = 12 + i * 7.0
        cuts.append(moved(rbox(x - 1.5, x + 1.5, 62, 96, -WALL - 1, 1, 1.45), BACK))
    # screws through the side walls, with countersinks
    for P, pts in ((DECK, DECK_B), (SCREEN, SCREEN_B), (MARQ, MARQ_B)):
        for y in pts:
            for s in (-1, 1):
                c0 = P.multVec(V(s * W / 2, y, -6.4))
                n = V(-s, 0, 0)
                cuts += [Part.makeCylinder(CLEAR / 2, SW + 1, c0 - n * 0.5, n), Part.makeCone(CSK_D / 2, CLEAR / 2, 1.7, c0 + n * 0.2, n),
                         Part.makeCylinder(CSK_D / 2, 1.2, c0 - n * 1.0, n)]
    # side art: three diagonal stripes, 0.6 mm deep
    for s in (-1, 1):
        for i in range(3):
            y = 62 + i * 9
            st = prism_x([(y, -1), (y + 5, -1), (y + 5 + 34, 96), (y + 34, 96)], s * W / 2 - 0.6, s * W / 2 + 0.6)
            st = st.common(prism_x([(20, 8), (D - 6, 8), (D - 6, 92), (20, 92)], -W, W))
            cuts.append(st)
    blank = outer.cut([inner, front]).removeSplitter()
    return build(blank, adds, cuts)


def ball_knob():
    """Ball-top knob: turns the page, looks like a joystick. Drawn on the shaft axis, Z = 0 at the deck face."""
    z0, r = 3.2, 13.0
    c = z0 + r * 0.72
    s = Part.makeSphere(r, V(0, 0, c)).common(box(-20, 20, -20, 20, z0, 60))
    s = s.fuse(cyl(0, 0, r * 0.69, z0, z0 + 2))
    grip = [cyl((r + 1.6) * math.cos(rad(i * 30)), (r + 1.6) * math.sin(rad(i * 30)), 2.2, z0 - 1, 40) for i in range(12)]
    top = 20 - T_P + 0.3
    return build(s, (), grip + [d_bore(z0, top)])


def make():
    c = Case('P27_Arcade_Case', 'P27 Arcade Case')
    dark, cream, orange = (0.13, 0.15, 0.2), (0.93, 0.89, 0.8), (0.9, 0.36, 0.14)
    c.part('Body', body(), dark, 'back down')
    c.part('Control_Deck', moved(deck(), DECK), cream, 'face down')
    c.part('Screen_Panel', moved(screen(), SCREEN), dark, 'face down')
    c.part('Marquee', moved(marquee(), MARQ), orange, 'face down')
    bp = SCREEN.multiply(T(0, S_BOARD, BOARD_Z))
    c.part('Board_Frame', moved(board_frame(), bp), cream)
    cam, li, rd = SCREEN.multiply(T(*CAM, CAM_Z)), SCREEN.multiply(T(*LIGHT, -(T_P + LIGHT_GAP))), MARQ.multiply(T(*RADAR, RADAR_Z))
    c.part('Camera_Bar', moved(camera_bar(), cam.multiply(T(0, 0, -10))), cream)
    sen = BACK.multiply(T(0, SEN_Z, -WALL))
    cl = [sen.multiply(T(33, 0, -SEN_BACK)), sen.multiply(T(-33, 0, -SEN_BACK)).multiply(RZ(180))]
    c.part('SEN69C_Clamp', [moved(sen_cleat(), p) for p in cl], cream, qty=2)
    kn = DECK.multiply(T(*KNOB))
    c.part('Ball_Knob', moved(ball_knob(), kn), orange)

    c.hardware(place('board', bp) + place('usb', bp) + place('camera', cam) + place('light', li) + place('radar', rd))
    c.hardware(place('knob', kn.multiply(T(0, 0, -T_P))) + place('nut', kn))
    c.hardware(place('key1', DECK.multiply(T(*KEYS[0]))) + place('key2', DECK.multiply(T(*KEYS[1]))))
    c.hardware(place('sen', sen) + place('co', BACK.multiply(T(-CO_X, CO_Z, CO_FRONT))))
    c.hardware(place('battery', top_panel(76, WALL + 5.2, -31).multiply(RZ(0))))
    plug = [tuple(bp.multVec(V(0, y, -4.8))) for y in (-45.4, -50)]
    c.hardware([('USB_cable', cable(plug + [(0, 64, 10.5), (0, 70, 8.4), (0, D + 14, 8.4)]), (0.12, 0.12, 0.13))])
    # camera flex: board connector -> fold -> diagonal behind the board -> camera
    k = lambda p, v: tuple(p.multVec(V(*v)))
    dy = lambda p: tuple(p.Rotation.multVec(V(0, 1, 0)))
    dx = lambda p: tuple(p.Rotation.multVec(V(1, 0, 0)))
    fx, ln = ribbon([(k(bp, (0, -15.6, -4.6)), dx(bp), 12), (k(bp, (0, -18.0, -6.5)), dx(bp), 12), (k(bp, (0, -17.0, -10.4)), dx(bp), 12),
                     (k(bp, (-3, -12, -12.4)), dy(bp), 11), (k(bp, (-22, -9, -13.2)), dy(bp), 9), (k(cam, (0, -14, -13.5)), dx(cam), 8),
                     (k(cam, (0, -8.0, -9)), dx(cam), 8), (k(cam, (0, -4.4, -5.6)), dx(cam), 8)])
    c.hardware([('OV5640_flex', fx, (0.85, 0.6, 0.2))])
    c.notes['flex_length'] = ln
    fr = [bp.multiply(T(x, y, -9.61)).multiply(App.Placement(V(), App.Rotation(V(1, 0, 0), 180))) for x, y in FRAME_SCREWS]
    c.screws(10, fr, 'frame')
    up = App.Placement(V(), App.Rotation(V(1, 0, 0), 180))
    c.screws(8, [cam.multiply(T(s * 8, 0, -12.4)).multiply(up) for s in (-1, 1)], 'camera')
    c.screws(10, [p.multiply(T(0, 0, -3)).multiply(up) for p in cl], 'sen')
    sd = []
    for P, pts in ((DECK, DECK_B), (SCREEN, SCREEN_B), (MARQ, MARQ_B)):
        for y in pts:
            for s in (-1, 1):
                o = P.multVec(V(s * W / 2, y, -6.4))
                sd.append(App.Placement(o, App.Rotation(V(0, 0, 1), V(s, 0, 0))))
    c.screws(8, sd, 'side')
    c.anchor = dict(cam=cam, bp=bp, sen=sen, light=li, radar=rd, base=[(-3, D)], width=W)
    c.print_rot = {'Body': App.Rotation(V(0, 1, 0), V(0, 0, -1)), 'Control_Deck': ('face', DECK), 'Screen_Panel': ('face', SCREEN),
                   'Marquee': ('face', MARQ), 'Board_Frame': ('back', bp), 'Camera_Bar': ('back', cam),
                   'SEN69C_Clamp': ('back', sen), 'Ball_Knob': ('up', kn)}
    return c
