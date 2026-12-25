"""Export (FCStd, STEP, print-ready STL) for one optional case. Needs the FreeCAD window (GUI). Pictures: studio.py."""
import os

import FreeCAD as App
import FreeCADGui as Gui
import Mesh
import Part

import check as CK

ROOT = os.path.dirname(os.path.dirname(CK.L.ENC))                # project folder
OUT = os.path.join(ROOT, 'hardware', 'enclosure', 'optional-cases')
STL = os.path.join(ROOT, 'output', 'print', 'optional-cases')


def export(case, short):
    d, st = os.path.join(OUT, short), os.path.join(STL, short)
    for p in (os.path.join(d, 'step'), os.path.join(d, 'renders'), st):
        os.makedirs(p, exist_ok=True)
    doc = case.document()
    for o in doc.getObject('CASE').Group:
        o.ViewObject.DisplayMode = 'Shaded'
    Gui.getDocument(doc.Name).activeView().viewIsometric()
    Gui.SendMsgToActiveView('ViewFit')
    doc.saveAs(os.path.join(d, '%s_Case.FCStd' % short.capitalize()))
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
