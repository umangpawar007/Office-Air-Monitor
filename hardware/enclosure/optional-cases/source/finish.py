"""Export (FCStd, STEP, print-ready STL) and renders for one optional case. Needs the FreeCAD window (GUI)."""
import os

import FreeCAD as App
import FreeCADGui as Gui
import Mesh
import Part

import check as CK

V = App.Vector
ROOT = os.path.dirname(os.path.dirname(CK.L.ENC))                # project folder
OUT = os.path.join(ROOT, 'hardware', 'enclosure', 'optional-cases')
STL = os.path.join(ROOT, 'output', 'print', 'optional-cases')


def export(case, short):
    d, st = os.path.join(OUT, short), os.path.join(STL, short)
    for p in (os.path.join(d, 'step'), os.path.join(d, 'renders'), st):
        os.makedirs(p, exist_ok=True)
    doc = case.document()
    Gui.getDocument(doc.Name).activeView().viewIsometric()
    Gui.SendMsgToActiveView('ViewFit')
    doc.saveAs(os.path.join(d, 'P27_%s_Case.FCStd' % short.capitalize()))
    files = []
    for p in case.parts:
        s = p['shape'][0] if isinstance(p['shape'], list) else p['shape']
        name = '%s%s' % (p['label'], '_x%d' % p['qty'] if p['qty'] > 1 else '')
        q = CK.print_pose(case, p['label'], s)
        q.exportStep(os.path.join(d, 'step', name + '.step'))
        m = CK.mesh(q)
        f = os.path.join(st, name + '.stl')
        m.write(f)
        r = CK.mesh_report(Mesh.Mesh(f))
        b = Mesh.Mesh(f).BoundBox
        files.append((name, p['qty'], round(s.Volume / 1000, 1), '%.0f x %.0f x %.0f' % (b.XLength, b.YLength, b.ZLength), round(b.ZMin, 3), r))
    return doc, files


def look(view, direction, up=V(0, 0, 1)):
    d = V(*direction).normalize()
    x = d.cross(up).normalize()
    y = x.cross(d)
    m = App.Matrix(x.x, y.x, -d.x, 0, x.y, y.y, -d.y, 0, x.z, y.z, -d.z, 0, 0, 0, 0, 1)
    view.setCameraOrientation(App.Placement(m).Rotation.Q)


def shot(doc, path, direction, size=(1600, 1300), xray=False, hide=(), solid=(), zoom=1.0):
    gd = Gui.getDocument(doc.Name)
    v = gd.activeView()
    v.setCameraType('Orthographic')
    for o in doc.getObject('CASE').Group:
        o.ViewObject.Visibility = not any(o.Name.startswith(h) for h in hide)
        o.ViewObject.Transparency = 82 if xray and not any(o.Name.startswith(k) for k in solid) else 0
        o.ViewObject.DisplayMode = 'Flat Lines'
        o.ViewObject.LineWidth = 1.0
        o.ViewObject.PointSize = 1.0
    for o in doc.getObject('HARDWARE').Group:
        o.ViewObject.Visibility = not any(o.Name.startswith('HW_' + h) for h in hide)
        o.ViewObject.DisplayMode = 'Shaded' if any(k in o.Name for k in ('components', 'SEN69C', 'Screw', 'flex')) else 'Flat Lines'
        o.ViewObject.LineWidth = 1.0
        o.ViewObject.PointSize = 1.0
    look(v, direction)
    v.fitAll()
    Gui.updateGui()
    v.fitAll()
    v.saveImage(path, size[0], size[1], '#F4F5F7')


HOME = {}


def explode(doc, moves):
    """Pull parts apart for a picture. Always call collapse() after it, and do not save in between."""
    for o in doc.Objects:
        if 'Shape' not in o.PropertiesList:
            continue
        home = HOME.setdefault((doc.Name, o.Name), App.Placement(o.Placement))
        n = o.Name[3:] if o.Name.startswith('HW_') else o.Name
        for keys, vec in moves:
            if any(n.startswith(k) for k in keys):
                o.Placement = App.Placement(V(*vec), App.Rotation()).multiply(home)
                break


def collapse(doc):
    for o in doc.Objects:
        if (doc.Name, o.Name) in HOME:
            o.Placement = HOME.pop((doc.Name, o.Name))
