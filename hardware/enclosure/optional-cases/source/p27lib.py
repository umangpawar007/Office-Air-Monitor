"""Shared library for the optional Office Air Monitor cases (FreeCAD 26.3 Python).

Everything is in millimetres. The hardware shapes are read from ../../P27_Pebble_Case.FCStd (the
case in use), so all cases are designed around exactly the same parts.

PANEL FRAME used by every mount and every piece of hardware:
    X = right, Y = up, Z = out of the panel (towards the person looking at that panel).
    Z = 0 is the outer face, material goes from Z = 0 to Z = -t, hardware sits at more negative Z.
"""
import json
import math
import os

import FreeCAD as App
import Part

V = App.Vector
ENC = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))      # hardware/enclosure

# ---------------------------------------------------------------- print / fit rules (from the v7 case)
PILOT = 2.9      # M3 screw threads straight into the plastic
CLEAR = 3.5      # M3 clearance hole
CSK_D = 6.4      # M3 countersunk head
MX_CUT = 14.0    # MX switch cut-out
MX_PLATE = 1.5   # MX clip plate


# ---------------------------------------------------------------- basic shapes
def box(x0, x1, y0, y1, z0, z1):
    x0, x1 = sorted((x0, x1)); y0, y1 = sorted((y0, y1)); z0, z1 = sorted((z0, z1))
    return Part.makeBox(x1 - x0, y1 - y0, z1 - z0, V(x0, y0, z0))


def cyl(x, y, r, z0, z1):
    z0, z1 = sorted((z0, z1))
    return Part.makeCylinder(r, z1 - z0, V(x, y, z0))


def cone(x, y, za, ra, zb, rb):
    if za > zb:
        za, ra, zb, rb = zb, rb, za, ra
    return Part.makeCone(ra, rb, zb - za, V(x, y, za))


def rbox(x0, x1, y0, y1, z0, z1, r):
    """Box with rounded vertical (Z) edges."""
    b = box(x0, x1, y0, y1, z0, z1)
    return b.makeFillet(r, [e for e in b.Edges if abs(e.Vertexes[0].Z - e.Vertexes[1].Z) > 1e-6])


def prism_x(pts, x0, x1):
    """Polygon given as (y, z) points, extruded along X."""
    w = Part.makePolygon([V(x0, p[0], p[1]) for p in pts] + [V(x0, pts[0][0], pts[0][1])])
    return Part.Face(w).extrude(V(x1 - x0, 0, 0))


def prism_z(pts, z0, z1):
    w = Part.makePolygon([V(p[0], p[1], z0) for p in pts] + [V(pts[0][0], pts[0][1], z0)])
    return Part.Face(w).extrude(V(0, 0, z1 - z0))


def prism_y(pts, y0, y1):
    """Polygon given as (x, z) points, extruded along Y."""
    w = Part.makePolygon([V(p[0], y0, p[1]) for p in pts] + [V(pts[0][0], y0, pts[0][1])])
    return Part.Face(w).extrude(V(0, y1 - y0, 0))


def loft(wires):
    """Solid between two polygons with the same number of corners. Flat side faces where possible (exact size,
    clean mesh); always a positive solid, because a reversed one would add material when cut."""
    p, q = [[v.Point for v in w.OrderedVertexes] for w in wires]
    try:
        quads = [Part.Face(Part.makePolygon([p[i - 1], p[i], q[i], q[i - 1], p[i - 1]])) for i in range(len(p))]
        s = Part.makeSolid(Part.makeShell([Part.Face(wires[0]), Part.Face(wires[1])] + quads))
        if not (s.isValid() and s.isClosed()):
            raise ValueError
    except Exception:
        s = Part.makeLoft(wires, True, True)
    return s if s.Volume > 0 else s.reversed()


def union(shapes):
    shapes = [s for s in shapes if s is not None]
    s = shapes[0]
    return s if len(shapes) == 1 else s.multiFuse(shapes[1:])


def build(base, adds=(), cuts=()):
    s = base
    if adds:
        s = s.multiFuse(list(adds))
    if cuts:
        s = s.cut(Part.makeCompound(list(cuts))) if len(cuts) == 1 else s.cut(list(cuts))
    s = s.removeSplitter()
    if s.ShapeType != 'Solid' and len(s.Solids) == 1:
        s = s.Solids[0]
    return s


def moved(shape, pl):
    return shape.transformed(pl.toMatrix(), True)


def located(shape, pl):
    """Same as moved(), but only the placement changes: repeated pieces stay shared and the file stays small."""
    s = Part.Shape(shape)                    # shallow, on purpose
    s.Placement = pl.multiply(s.Placement)
    return s


def mv(shapes, pl):
    return [moved(s, pl) for s in shapes]


def T(x=0, y=0, z=0):
    return App.Placement(V(x, y, z), App.Rotation())


def RZ(deg):
    return App.Placement(V(), App.Rotation(V(0, 0, 1), deg))


# ---------------------------------------------------------------- panel frames
def _frame(o, ex, ey, ez):
    m = App.Matrix(ex.x, ey.x, ez.x, o.x, ex.y, ey.y, ez.y, o.y, ex.z, ey.z, ez.z, o.z, 0, 0, 0, 1)
    return App.Placement(m)


def front_panel(y, z, recline, x=0):
    """Panel facing the user, leaning back by `recline` degrees. (y, z) = where its Y = 0 line sits."""
    a = math.radians(recline)
    return _frame(V(x, y, z), V(1, 0, 0), V(0, math.sin(a), math.cos(a)), V(0, -math.cos(a), math.sin(a)))


def rear_panel(y, z, x=0):
    """Panel facing backwards; its X axis points to -x."""
    return _frame(V(x, y, z), V(-1, 0, 0), V(0, 0, 1), V(0, 1, 0))


def top_panel(y, z, x=0):
    return _frame(V(x, y, z), V(1, 0, 0), V(0, 1, 0), V(0, 0, 1))


# ---------------------------------------------------------------- screws
def csk_cut(x, y, z_face, depth, up=True, extra=6.0):
    """Clearance hole + countersink. Head sits at z_face, the screw runs towards -Z (up=True)."""
    s = -1 if up else 1
    return [cyl(x, y, CLEAR / 2, z_face + 0.01 * -s, z_face + s * depth),
            cone(x, y, z_face + s * 0.25, CSK_D / 2, z_face + s * 1.95, CLEAR / 2),
            cyl(x, y, CSK_D / 2, z_face - s * extra, z_face + s * 0.25)]


def screw(length):
    """M3 countersunk screw, head top at Z = 0, pointing to -Z (thread drawn at 2.8 mm)."""
    head = Part.makeCone(1.4, 2.9, 1.6, V(0, 0, -1.6))
    s = head.fuse(cyl(0, 0, 1.4, -length, -1.6)).removeSplitter()
    return s.cut(Part.makeCylinder(1.0, 1.0, V(0, 0, -0.9)))


# ---------------------------------------------------------------- hardware in its own panel frame
_HW = {}


def hardware():
    if _HW:
        return _HW
    path = os.path.join(ENC, 'P27_Pebble_Case.FCStd')
    was = [d for d in App.listDocuments().values() if d.FileName and os.path.normcase(d.FileName) == os.path.normcase(path)]
    doc = was[0] if was else App.openDocument(path, True)
    pj = json.load(open(os.path.join(ENC, 'step', 'hardware', 'placements.json')))

    def pl(k):
        return App.Placement(App.Matrix(*[v for r in pj[k] for v in r]))

    def g(name):
        return doc.getObject(name).Shape.copy()

    head = pl('HP').inverse()

    def from_head(name, x0, y0, z0):
        s = moved(g(name), head)
        return s.transformed(App.Matrix(1, 0, 0, -x0, 0, 0, 1, -z0, 0, -1, 0, y0, 0, 0, 0, 1), True)

    b = pl('board').inverse()
    pin = lambda n: 14.81 - (n - 1) * 2.54          # header pin rows, pin 1 at the top
    K, S = (0.1, 0.1, 0.11), (0.72, 0.72, 0.74)
    # board: origin = board origin, glass front at Z = +3.6
    disp = moved(g('HW_Waveshare_display'), b)
    _HW['board'] = [('Waveshare_display', disp, (0.08, 0.09, 0.13)),
                    ('Waveshare_pcb', moved(g('HW_Waveshare_pcb'), b), (0.08, 0.25, 0.45)),
                    ('Waveshare_components', located(doc.getObject('HW_Waveshare_components').Shape, b), (0.62, 0.62, 0.6)),
                    ('Dupont_board', Part.makeCompound(
                        [box(-16.54, -13.94, pin(6) - 1.27, pin(1) + 1.27, -18.4, -6.2),                      # P2: pins 1-6
                         box(13.94, 16.54, pin(4) - 1.27, pin(4) + 1.27, -18.4, -6.2),                        # P1: 4, 6, 7, 13, 14
                         box(13.94, 16.54, pin(7) - 1.27, pin(6) + 1.27, -18.4, -6.2),
                         box(13.94, 16.54, pin(14) - 1.27, pin(13) + 1.27, -18.4, -6.2)]), K)]
    # room for plugs on all 28 header pins: only used by the clash check
    _HW['all_pins'] = [('All_28_pins', moved(g('HW_dupont'), b), K)]
    _HW['usb'] = [('USB_plug', moved(g('HW_usb_plug'), b), K)]
    # radar: origin = board centre, antenna face Z = 0
    _HW['radar'] = [('LD2410C_board', from_head('HW_LD2410C_board_16x22', 22.5, -1.0, 19.0), (0.1, 0.4, 0.22)),
                    ('LD2410C_antennas', from_head('HW_LD2410C_antennas', 22.5, -1.0, 19.0), (0.85, 0.6, 0.2)),
                    ('LD2410C_header', from_head('HW_LD2410C_header', 22.5, -1.0, 19.0), K),
                    ('Dupont_radar', box(-6.4, 6.4, 8.4, 11.0, -17.6, -3.6), K)]
    # light sensor: origin = board centre, component face Z = 0
    _HW['light'] = [('VEML7700_board', from_head('HW_VEML7700_board_16_5', 22.5, -1.6, 43.0), (0.12, 0.12, 0.16)),
                    ('VEML7700_header', from_head('HW_VEML7700_header', 22.5, -1.6, 43.0), K),
                    ('Dupont_light', box(-6.4, 6.4, 5.65, 8.25, -18.2, -4.2), K)]
    # camera: origin = lens axis, front of the camera head Z = 0
    _HW['camera'] = [('OV5640_head', from_head('HW_OV5640_AF_head', 22.5, 1.8, 63.0), K),
                     ('OV5640_lens', from_head('HW_OV5640_lens', 22.5, 1.8, 63.0), (0.02, 0.02, 0.05)),
                     ('OV5640_pcb', from_head('HW_OV5640_pcb', 22.5, 1.8, 63.0), (0.1, 0.3, 0.2)),
                     ('OV5640_heatsink', from_head('HW_OV5640_heatsink__est__depth_', 22.5, 1.8, 63.0), S)]
    # CO sensor: origin = probe axis, probe side of the board Z = 0
    sen_co = App.Matrix(1, 0, 0, -15, 0, 0, 1, -41, 0, 1, 0, -39.6, 0, 0, 0, 1)
    flip = App.Matrix(-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)   # symmetric part, mirror keeps it right-handed

    def co(name):
        s = moved(g(name), head).transformed(sen_co, True)
        return s.transformed(flip, True)

    _HW['co'] = [('CO_board', co('HW_co_board'), (0.15, 0.3, 0.6)),
                 ('CO_probe', co('HW_co_probe'), (0.78, 0.78, 0.8)),
                 ('CO_connector', co('HW_co_conn'), (0.95, 0.95, 0.9))]
    # knob: origin = shaft axis, top of the encoder body Z = 0, header towards +Y
    k = T(-25, 14.5, -15.7)
    _HW['knob'] = [('KY040_encoder', moved(g('HW_KY_040_EC11_encoder__est__'), k), S),
                   ('KY040_pcb', moved(g('HW_KY_040_pcb__est__'), k), (0.1, 0.25, 0.5)),
                   ('KY040_header', moved(g('HW_KY_040_header__est__'), k), K),
                   ('Dupont_knob', box(-6.4, 6.4, 18.6, 32.6, -10.7, -8.1), K)]
    _HW['nut'] = [('KY040_nut', g('HW_EC11_nut_washer').translated(V(-25, 14.5, -18.0)), S)]
    # key: origin = switch axis, top of the plate Z = 0
    _HW['key1'] = [('MX_switch_CLOCK', moved(g('HW_MX_switch_IN__est__'), T(26.5, 12, -18)), K),
                   ('Keycap_CLOCK', moved(g('HW_keycap_1u_IN__est__'), T(26.5, 12, -18)), (0.92, 0.92, 0.9))]
    _HW['key2'] = [('MX_switch_SELECT', moved(g('HW_MX_switch_OUT__est__'), T(7.45, 12, -18)), K),
                   ('Keycap_SELECT', moved(g('HW_keycap_1u_OUT__est__'), T(7.45, 12, -18)), (0.85, 0.38, 0.18))]
    # SEN69C: origin = centre of the vent face, vent face Z = 0 (outlet at X < 0, two inlets at X > 0)
    sn = moved(g('HW_SEN69C'), pl('sen').inverse())
    sn = sn.transformed(App.Matrix(-1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, -21.3, 0, 0, 0, 1), True)
    _HW['sen'] = [('SEN69C', sn, (0.86, 0.86, 0.84)),
                  ('SEN69C_plug', box(-0.4, 9.3, 4.3, 8.2, -24.5, -14.95), (0.95, 0.95, 0.9))]
    _HW['battery'] = [('LiPo_502030_optional', box(-10, 10, -15, 15, -5, 0), S)]
    if not was:
        App.closeDocument(doc.Name)
    return _HW


def place(group, pl, suffix=''):
    return [(n + suffix, (located if n == 'Waveshare_components' else moved)(s, pl), c) for n, s, c in hardware()[group]]


# ---------------------------------------------------------------- cables (drawn to prove the route and the length)
def cable(points, r=2.0):
    parts, n = [], len(points)
    for i in range(n - 1):
        a, b = V(*points[i]), V(*points[i + 1])
        parts.append(Part.makeCylinder(r, (b - a).Length, a, b - a))
        if i:
            parts.append(Part.makeSphere(r, a))
    return union(parts).removeSplitter()


def ribbon(sections, th=0.3):
    """Flat flex. sections = [(centre, width_direction, width)]. Returns (shape, centre-line length)."""
    solids, length = [], 0.0
    for (c0, d0, w0), (c1, d1, w1) in zip(sections, sections[1:]):
        c0, c1, d0, d1 = V(*c0), V(*c1), V(*d0).normalize(), V(*d1).normalize()
        length += (c1 - c0).Length
        n = (c1 - c0).cross(d0)
        n.normalize()
        n = n * (th / 2)
        q0 = [c0 - d0 * (w0 / 2) - n, c0 + d0 * (w0 / 2) - n, c0 + d0 * (w0 / 2) + n, c0 - d0 * (w0 / 2) + n]
        q1 = [c1 - d1 * (w1 / 2) - n, c1 + d1 * (w1 / 2) - n, c1 + d1 * (w1 / 2) + n, c1 - d1 * (w1 / 2) + n]
        solids.append(loft([Part.makePolygon(q0 + [q0[0]]), Part.makePolygon(q1 + [q1[0]])]))
    return Part.makeCompound(solids), length


# ---------------------------------------------------------------- mounts. Each returns (adds, cuts)
BOARD_WALL = 1.8            # front wall left at the glass
BOARD_Z = -(BOARD_WALL + 3.6)
FRAME_SCREWS = [(-14.5, 31.7), (14.5, 31.7), (-14.5, -34.7), (14.5, -34.7)]
NUTS = [(-14.5, 19.4), (14.5, 19.4), (-14.5, -22.8), (14.5, -22.8)]


def board_mount(t):
    """Screen window + 4 bosses for the board frame. Works for the 35 x 48 glass and the 37 x 59 touch glass."""
    adds = [cyl(x, y, 3.6, -t + 0.3, -9.5) for x, y in FRAME_SCREWS]
    window = box(-16, 16, -21.3, 20.4, -t - 1, 1)
    bevel = loft([Part.makePolygon([V(-16 - d, -21.3 - d, z), V(16 + d, -21.3 - d, z), V(16 + d, 20.4 + d, z),
                                             V(-16 - d, 20.4 + d, z), V(-16 - d, -21.3 - d, z)])
                           for d, z in ((-0.1, -0.9), (0.9, 0.1))])
    relief = box(-18.9, 18.9, -31.05, 28.05, -t - 0.01, -BOARD_WALL)
    pilots = [cyl(x, y, PILOT / 2, -1.2, -10) for x, y in FRAME_SCREWS]
    return adds, [window, bevel, relief] + pilots


def board_frame():
    """Printed frame that holds the board by its 4 brass nuts. Drawn in board coordinates."""
    z0, z1 = -6.11, -9.61
    adds = [box(s * 17.9, s * 21.0, -25.9, 22.4, z0, z1) for s in (-1, 1)]
    adds += [box(s * 11.6, s * 21.0, -25.9, -19.9, z0, z1) for s in (-1, 1)]
    for s in (-1, 1):
        adds += [box(s * 10.7, s * 18.3, 20, 31.7, z0, z1), cyl(s * 14.5, 31.7, 3.8, z0, z1),
                 box(s * 10.7, s * 18.3, -34.7, -23, z0, z1), cyl(s * 14.5, -34.7, 3.8, z0, z1)]
    adds += [cyl(x, y, 3.1, z0 - 0.5, -4.9) for x, y in NUTS]
    body = box(-21.0, 21.0, 17.0, 22.4, z0, z1)
    cuts = [cyl(x, y, 1.95, z0, 0) for x, y in NUTS]
    cuts += [box(-12.2, 12.2, -30, -15, z0 + 0.001, 0)]
    for x, y in FRAME_SCREWS:
        cuts += [cyl(x, y, CLEAR / 2, 0, -12), cone(x, y, z1 + 0.2, CSK_D / 2, z1 + 1.9, CLEAR / 2),
                 cyl(x, y, CSK_D / 2, z1 - 2, z1 + 0.2)]
    return build(body, adds, cuts)


CAM_WALL = 1.8


def camera_mount(t):
    """Same discreet lens hole as case v7c: 6 mm at the lens, 4 mm at the face."""
    adds = [box(-5.85, 5.85, -5.65, 5.65, -t + 0.3, -6.2)]
    adds += [cyl(s * 8, 0, 2.9, -t + 0.3, -10.3) for s in (-1, 1)]
    cuts = [box(-4.65, 4.65, -4.45, 4.45, -CAM_WALL, -30), cone(0, 0, -CAM_WALL - 0.01, 3.0, 0.01, 2.0)]
    cuts += [cyl(s * 8, 0, PILOT / 2, -1.2, -11) for s in (-1, 1)]
    return adds, cuts


CAM_Z = -CAM_WALL


def bar(spacing, length, h=2.4, w=7.0):
    """Little clamp bar with two countersunk M3 holes. Z = 0 touches the part, screw heads at Z = -h."""
    b = rbox(-length / 2, length / 2, -w / 2, w / 2, -h, 0, 2.4)
    cuts = []
    for s in (-1, 1):
        x = s * spacing / 2
        cuts += [cyl(x, 0, CLEAR / 2, -h - 1, 1), cone(x, 0, -h - 0.01, CSK_D / 2, -h + 1.6, CLEAR / 2)]
    return build(b, (), cuts)


def camera_bar():
    return bar(16, 23)


def sensor_bar():
    return bar(24, 31)


LIGHT_GAP = 4.0


def light_mount(t, rails=False):
    """Light sensor behind a 12 mm light eye."""
    z = -(t + LIGHT_GAP)
    a, c = _pcb_mount(t, 8.25, 8.25, 1.6, z, rails)
    return a, c + [cone(0, 0, 0.01, 6.0, -t - 0.01, 7.0)]


RADAR_SKIN, RADAR_GAP = 1.0, 6.5
RADAR_Z = -(RADAR_SKIN + RADAR_GAP)


def radar_mount(t, rails=False):
    """Radar hidden behind a 1.0 mm skin with 6.5 mm of air in front of the antennas."""
    a, c = _pcb_mount(t, 8.0, 11.0, 1.0, RADAR_Z, rails, root=-RADAR_SKIN + 0.2)
    pocket = box(-6.85, 6.85, -12.4, 12.4, -t - 0.01, -RADAR_SKIN)
    return a, c + [pocket]


def _pcb_mount(t, hx, hy, th, z, rails, root=None):
    """PCB lying on two side ledges with its front at Z = z. rails = slides in from the top, else a clamp bar."""
    root = -t + 0.3 if root is None else root
    root = min(root, -t + 0.3)
    wi, wo, li = hx + 0.15, hx + 1.65, 6.9
    adds, cuts = [], []
    back = z - th
    for s in (-1, 1):
        adds.append(box(s * li, s * wo, -hy - 1.65, hy + 1.65, root, z))
        if rails:
            adds.append(box(s * wi, s * wo, -hy - 1.65, hy, z + 0.1, back - 2.6))
            g = 0.3
            tri = [(s * wi, back - g), (s * wo, back - g), (s * wo, back - 2.6), (s * li, back - 2.6), (s * li, back - g - (wi - li))]
            adds.append(prism_y(tri, -hy - 1.65, hy - 5.8))
            adds.append(box(s * li, s * wo, hy + 0.2, hy + 1.2, z + 0.1, z - 0.5))       # end detent
        else:
            adds.append(box(s * wi, s * wo, -hy - 1.65, hy + 1.65, z + 0.1, back + 0.2))
            adds.append(box(s * li, s * wo, hy + 0.15, hy + 1.65, z + 0.1, back + 0.2))
            adds.append(cyl(s * 12, 0, 3.0, root, back + 0.2))
            cuts.append(cyl(s * 12, 0, PILOT / 2, back - 1, min(-1.2, back + 0.2 + 7.5)))
    adds.append(box(-wo, wo, -hy - 1.65, -hy - 0.15, root, back + 0.2))
    return adds, cuts


CO_PROBE = 16.5


def co_mount(t, front_z, hole=True):
    """CO board slides down between two rails; front_z = Z of the probe side of the board."""
    hx, th = 16.0, 1.6
    y0, y1 = -20.5, 12.5          # rails end 4 mm below the top edge of the board
    wi, wo, li = hx + 0.2, hx + 2.0, 14.7
    back = front_z - th
    adds = []
    for s in (-1, 1):
        adds.append(box(s * li, s * wo, y0 - 1.8, y1, -t + 0.3, front_z))
        adds.append(box(s * wi, s * wo, y0 - 1.8, y1, front_z + 0.1, back - 2.6))
        adds.append(prism_y([(s * wi, back - 0.3), (s * wo, back - 0.3), (s * wo, back - 2.6), (s * li, back - 2.6),
                             (s * li, back - 0.3 - (wi - li))], y0 - 1.8, y1))
        adds.append(box(s * 8, s * wo, y0 - 1.8, y0 - 0.2, -t + 0.3, back + 0.1))
    cuts = [cyl(0, 0, 10.7, -t - 1, 1), cone(0, 0, -1.6, 10.7, 0.01, 12.3)] if hole else []
    return adds, cuts


SEN_OUT = (-25.9, -3.7, -11.0, 11.0)     # window over the outlet ring
SEN_IN = (16.6, 25.2, -11.0, 11.0)       # window over the two inlets


def sen_windows(t, bevel=1.0):
    cuts = []
    for x0, x1, y0, y1 in (SEN_OUT, SEN_IN):
        cuts.append(rbox(x0, x1, y0, y1, -t - 1, 1, 2.0))
        if bevel:
            b = bevel
            cuts.append(loft([Part.makePolygon([V(x0 + 2 - d, y0 - d, z), V(x1 - 2 + d, y0 - d, z), V(x1 + d, y0 + 2 - d, z),
                        V(x1 + d, y1 - 2 + d, z), V(x1 - 2 + d, y1 + d, z), V(x0 + 2 - d, y1 + d, z), V(x0 - d, y1 - 2 + d, z),
                        V(x0 - d, y0 + 2 - d, z), V(x0 + 2 - d, y0 - d, z)]) for d, z in ((0, -b), (b, 0.01))]))
    return cuts


def sen_mount(t):
    """SEN69C pressed against two windows in the wall: air goes straight in and out, nothing leaks into the case."""
    zi = -t
    ring = box(-29.45, 29.45, -14.65, 14.65, zi + 0.3, zi - 7).cut(box(-27.85, 27.85, -13.05, 13.05, zi, zi - 8))
    adds = [ring] + [cyl(s * 33, 0, 3.6, zi + 0.3, zi - 21.0) for s in (-1, 1)]
    cuts = sen_windows(t) + [cyl(s * 33, 0, PILOT / 2, zi - 10, zi - 22) for s in (-1, 1)]
    return adds, cuts


SEN_BACK = 21.51


def sen_cleat():
    """Clamp for one end of the SEN69C. Z = 0 touches the sensor, X = 0 is the screw, sensor towards -X."""
    b = rbox(-9.5, 4.0, -5, 5, -3, 0, 2.0)
    return build(b, (), [cyl(0, 0, CLEAR / 2, -4, 1), cone(0, 0, -3.01, CSK_D / 2, -1.4, CLEAR / 2)])


def key_cut(t):
    c = [box(-MX_CUT / 2, MX_CUT / 2, -MX_CUT / 2, MX_CUT / 2, -t - 1, 1)]
    if t > MX_PLATE:
        c.append(box(-8.0, 8.0, -8.0, 8.0, -t - 1, -MX_PLATE))
    return c


def knob_cut(t):
    c = [cyl(0, 0, 3.6, -t - 1, 1)]
    return c


def d_bore(z0, top):
    """Bore for the 6 mm D shaft of an encoder in a 2.4 mm panel (Z = 0 = panel face, flat from Z = 8.6 up)."""
    shaft = cyl(0, 0, 3.1, z0 - 0.01, top).cut(box(1.62, 5, -5, 5, 8.8, top + 1))
    bushing = cyl(0, 0, 3.8, z0 - 0.01, 5.1).fuse(cone(0, 0, 5.09, 3.8, 5.8, 3.1))        # M7 thread of the encoder
    return shaft.fuse(bushing).removeSplitter()


# ---------------------------------------------------------------- text
def text(string, size, font=r'C:\Windows\Fonts\bahnschrift.ttf', depth=0.6, tracking=0.0, center=True):
    chars = Part.makeWireString(string, os.path.dirname(font) + os.sep, os.path.basename(font), size, tracking)
    faces = []
    for wires in chars:
        fs = []
        for w in wires:                      # letters are flattened to short straight lines: always valid, prints the same
            pts = w.discretize(Deflection=0.02)
            if (pts[0] - pts[-1]).Length > 1e-6:
                pts.append(pts[0])
            fs.append(Part.Face(Part.makePolygon(pts)))
        fs.sort(key=lambda f: -f.Area)
        done = []
        for f in fs:                         # inside another stroke = a hole (O, A, R). Overlapping strokes (E, F) are joined.
            host = next((i for i, d in enumerate(done) if d.common(f).Area > 0.98 * f.Area), None)
            if host is None:
                done.append(f)
            else:
                done[host] = done[host].cut(f)
        if not done:                         # a space
            continue
        glyph = done[0].multiFuse(done[1:]).removeSplitter() if len(done) > 1 else done[0]
        faces += glyph.Faces
    c = Part.makeCompound(faces)
    b = c.BoundBox
    if center:
        c.translate(V(-(b.XMin + b.XMax) / 2, -(b.YMin + b.YMax) / 2, 0))
    c.translate(V(0, 0, -depth))
    out = []
    for f in c.Faces:
        e = f.extrude(V(0, 0, depth + 0.2))
        out.append(e if e.Volume > 0 else e.reversed())
    return out


# ---------------------------------------------------------------- 2D helper
def offset_line(p, q, d):
    """Line p->q moved by d to its left. Returned as (point, direction)."""
    dx, dy = q[0] - p[0], q[1] - p[1]
    n = math.hypot(dx, dy)
    return (p[0] - dy / n * d, p[1] + dx / n * d), (dx / n, dy / n)


def cross_pt(l1, l2):
    (x1, y1), (a1, b1) = l1
    (x2, y2), (a2, b2) = l2
    det = a1 * -b2 + a2 * b1
    t = ((x2 - x1) * -b2 + a2 * (y2 - y1)) / det
    return (x1 + a1 * t, y1 + b1 * t)


# ---------------------------------------------------------------- document helper
class Case:
    def __init__(self, name, title):
        self.name, self.title = name, title
        self.parts = []      # (label, shape_in_assembly, colour, print_rotation, qty, note)
        self.hw = []         # (label, shape, colour)
        self.notes = {}

    def part(self, label, shape, colour, print_pl=None, qty=1, note=''):
        self.parts.append(dict(label=label, shape=shape, colour=colour, print_pl=print_pl, qty=qty, note=note))

    def hardware(self, items):
        self.hw += items

    def screws(self, length, pls, tag=''):
        base = screw(length)
        for i, p in enumerate(pls):
            self.hw.append(('Screw_M3x%d_%s%d' % (length, tag, i + 1), moved(base, p), (0.75, 0.75, 0.78)))

    def document(self, world=None):
        if self.name in App.listDocuments():
            App.closeDocument(self.name)
        doc = App.newDocument(self.name)
        doc.Label = self.title
        g1 = doc.addObject('App::DocumentObjectGroup', 'CASE'); g1.Label = 'CASE (printed)'
        g2 = doc.addObject('App::DocumentObjectGroup', 'HARDWARE')
        for p in self.parts:
            shapes = p['shape'] if isinstance(p['shape'], list) else [p['shape']]
            for i, s in enumerate(shapes):
                o = doc.addObject('Part::Feature', p['label'] + ('_%d' % (i + 1) if len(shapes) > 1 else ''))
                o.Shape = s
                if world:
                    o.Placement = world.multiply(o.Placement)
                if App.GuiUp:
                    o.ViewObject.ShapeColor = p['colour']
                g1.addObject(o)
        for n, s, c in self.hw:
            o = doc.addObject('Part::Feature', 'HW_' + n)
            o.Shape = s
            if world:
                o.Placement = world.multiply(o.Placement)
            if App.GuiUp:
                o.ViewObject.ShapeColor = c
            g2.addObject(o)
        doc.recompute()
        return doc
