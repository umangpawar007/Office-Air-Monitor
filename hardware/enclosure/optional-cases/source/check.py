"""Fit and print checks for the optional cases. Nothing is assumed: every number is measured on the final solids."""
import math

import FreeCAD as App
import Mesh
import MeshPart
import Part

import caselib as L

V = App.Vector
# parts of one module that touch or plug into each other on purpose
SAME = [('Waveshare', 'Dupont_board'), ('Waveshare', 'Waveshare'), ('OV5640', 'OV5640'), ('VEML', 'VEML', 'Dupont_light'), ('LD2410C', 'Dupont_radar'),
        ('KY040', 'Dupont_knob'), ('MX_switch', 'Keycap'), ('USB_plug', 'USB_cable'), ('USB_plug', 'Waveshare'), ('SEN69C', 'SEN69C'), ('CO_', 'CO_'),
        ('OV5640_flex', 'Waveshare_components')]


def same_module(a, b):
    return any(any(a.startswith(q) for q in g) and any(b.startswith(q) for q in g) for g in SAME)


def flat(case):
    out = []
    for p in case.parts:
        ss = p['shape'] if isinstance(p['shape'], list) else [p['shape']]
        out += [(p['label'] + ('_%d' % (i + 1) if len(ss) > 1 else ''), s) for i, s in enumerate(ss)]
    return out


def overlap(a, b):
    v = 0.0
    for x in a.Solids:
        for y in b.Solids:
            if x.BoundBox.intersect(y.BoundBox):
                try:
                    v += x.common(y).Volume
                except Exception:
                    v += 999
    return v


def clashes(case, limit=0.05):
    parts, res = flat(case), []
    pins = L.place('all_pins', case.anchor['bp'])[0][1]
    for n, s in parts:
        v = overlap(s, pins)
        if v > limit:
            res.append((n, 'room for plugs on all header pins', round(v, 2)))
    for i, (n, s) in enumerate(parts):
        for m, t in parts[i + 1:]:
            v = overlap(s, t)
            if v > limit:
                res.append((n, m, round(v, 2)))
        for m, t, _ in case.hw:
            v = overlap(s, t)
            if v > limit:
                res.append((n, m, round(v, 2)))
    hw = case.hw
    for i, (n, s, _) in enumerate(hw):
        for m, t, _ in hw[i + 1:]:
            if same_module(n, m):
                continue
            v = overlap(s, t)
            if v > limit:
                res.append((n, m, round(v, 2)))
    return res


def print_pose(case, label, shape):
    r = case.print_rot[label]
    if isinstance(r, App.Rotation):
        s = L.moved(shape, App.Placement(V(), r))
    else:
        kind, pl = r
        s = L.moved(shape, pl.inverse())
        if kind in ('face', 'back'):
            flip = {'face': 180, 'back': 0}[kind]
            s = L.moved(s, App.Placement(V(), App.Rotation(V(1, 0, 0), flip)))
    b = s.optimalBoundingBox(False)
    s.translate(V(-(b.XMin + b.XMax) / 2, -(b.YMin + b.YMax) / 2, -b.ZMin))
    return s


def mesh(shape):
    return MeshPart.meshFromShape(Shape=shape, LinearDeflection=0.05, AngularDeflection=0.25, Relative=False)


def mesh_report(m):
    return dict(solid=m.isSolid(), nonmanifold=m.hasNonManifolds(), selfint=m.hasSelfIntersections(), facets=m.CountFacets)


def overhangs(shape, limit=45.0):
    """Down-facing faces steeper than `limit` that are not on the bed: list of (area, z, bbox, kind)."""
    out = []
    for f in shape.Faces:
        # normals on the triangles of the face, so ring-shaped faces are never skipped (a u/v grid can fall in the hole)
        pts, tris = f.tessellate(0.1)
        worst = 0
        for t in tris:
            n = (pts[t[1]] - pts[t[0]]).cross(pts[t[2]] - pts[t[0]])
            if n.Length > 1e-9:
                worst = min(worst, n.z / n.Length)
        b = f.BoundBox
        if worst < -math.sin(math.radians(limit)) - 0.01 and b.ZMax > 0.05:
            out.append((round(f.Area, 1), round(b.ZMin, 1), (round(b.XLength, 1), round(b.YLength, 1)),
                        'flat' if worst < -0.999 and b.ZLength < 0.01 else 'curved/sloped',
                        tuple(round(q, 1) for q in f.CenterOfMass)))
    return sorted(out, reverse=True)


def vent_open(case):
    """Open area in front of the SEN69C outlet ring and inlets, seen straight through the wall."""
    sen = case.anchor['sen']
    parts = Part.makeCompound([s for _, s in flat(case)])
    local = L.moved(parts, sen.inverse())
    ring = L.cyl(-14.5, 0, 10.6, 0.05, 30).cut(L.cyl(-14.5, 0, 6.3, 0, 31))
    inl = [L.cyl(20.9, 5.4, 3.02, 0.05, 30), L.box(17.4, 24.4, -10, -3, 0.05, 30)]

    return round(_min_area(ring, local), 1), round(sum(_min_area(i, local) for i in inl), 1)


def _slice_area(shape, z):
    return shape.common(L.box(-60, 60, -60, 60, z, z + 0.02)).Volume / 0.02


def _min_area(col, local):
    left = col.cut(local)
    return min(_slice_area(left, 0.3 + i * 0.8) for i in range(12))


def camera_view(case, half=24.0, reach=200):
    """Volume of case + hardware inside the camera's view cone in front of the lens hole."""
    cam = case.anchor['cam']
    c = Part.makeCone(2.0, 2.0 + reach * math.tan(math.radians(half)), reach, V(0, 0, 1.85))
    c = L.moved(c, cam)
    v = sum(overlap(s, c) for _, s in flat(case))
    v += sum(overlap(s, c) for n, s, _ in case.hw if not n.startswith('OV5640'))
    return round(v, 2)


WEIGHT = {'Waveshare_display': 14, 'Waveshare_pcb': 6, 'Waveshare_components': 8, 'SEN69C': 20, 'CO_probe': 9, 'CO_board': 5,
          'KY040_encoder': 7, 'KY040_pcb': 3, 'MX_switch_CLOCK': 5, 'MX_switch_SELECT': 5, 'LD2410C_board': 2, 'VEML7700_board': 2,
          'USB_plug': 5}


def balance(case, world=None):
    """Centre of gravity with ~55 % effective PLA/PETG density (walls + infill) and rough module weights."""
    m = 0; g = V()
    items = [(s.Volume * 1.27e-3 * 0.85, s.CenterOfMass if hasattr(s, 'CenterOfMass') else s.Solids[0].CenterOfMass) for _, s in flat(case)]
    for n, s, _ in case.hw:
        if n in WEIGHT:
            b = s.BoundBox
            items.append((WEIGHT[n], b.Center))
    for w, c in items:
        m += w; g += c * w
    g = g * (1 / m)
    if world:
        g = world.multVec(g)
    return round(m), tuple(round(q, 1) for q in g)


def slide_in(case, moving, direction, distance, steps, ignore=()):
    """Move a sub-assembly out along `direction` in steps and look for collisions with everything that stays."""
    out = []
    hit = lambda n: any(n.startswith(m) for m in moving)
    skip = lambda n: any(n.startswith(m) for m in ignore)
    alls = flat(case) + [(n, s) for n, s, _ in case.hw]
    mov = [(n, s) for n, s in alls if hit(n)]
    fix = [(n, s) for n, s in alls if not hit(n) and not skip(n)]
    d = V(*direction).normalize()
    for i in range(1, steps + 1):
        off = d * (distance * i / steps)
        for n, s in mov:
            t = s.copy(); t.translate(off)
            for m, f in fix:
                if t.BoundBox.intersect(f.BoundBox):
                    v = overlap(t, f)
                    if v > 0.05:
                        out.append((round(distance * i / steps, 1), n, m, round(v, 2)))
    return out


def swing_in(case, moving, pivot, angles, ignore=()):
    """Tilt a hooked panel out around the x axis through pivot (y, z), in degrees, and look for collisions."""
    hit = lambda n: any(n.startswith(m) for m in moving)
    alls = flat(case) + [(n, s) for n, s, _ in case.hw]
    mov = [(n, s) for n, s in alls if hit(n)]
    fix = [(n, s) for n, s in alls if not hit(n) and not any(n.startswith(m) for m in ignore)]
    out = []
    for a in angles:
        pl = App.Placement(V(), App.Rotation(V(1, 0, 0), a), V(0, *pivot))
        for n, s in mov:
            t = L.moved(s, pl)
            for m, f in fix:
                if t.BoundBox.intersect(f.BoundBox):
                    v = overlap(t, f)
                    if v > 0.05:
                        out.append((a, n, m, round(v, 2)))
    return out


def non_touch_board(case):
    """Same check with the board 1.5 mm further forward: the plain 35 x 48 glass version."""
    n = case.anchor['bp'].Rotation.multVec(V(0, 0, 1.5))
    names = ('Waveshare_pcb', 'Waveshare_components', 'Dupont_board', 'USB_plug')
    mov = [(m, s.translated(n)) for m, s, _ in case.hw if m in names]
    mov += [(m, s.translated(n)) for m, s in flat(case) if m == 'Board_Frame']
    lcd = L.moved(L.box(-17.3, 17.3, -25.8, 22.2, -1.6, 2.1), case.anchor['bp']).translated(n)
    mov.append(('LCD_35x48', lcd))
    res = []
    for m, s in mov:
        for k, t in flat(case):
            if k != 'Board_Frame':
                v = overlap(s, t)
                if v > 0.05:
                    res.append((m, k, round(v, 2)))
    return res
