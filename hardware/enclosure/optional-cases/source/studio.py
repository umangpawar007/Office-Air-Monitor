"""Studio pictures of a case with VTK (comes with FreeCAD, no window needed). Only draws the final solids, changes nothing."""
import math

import numpy as np
from vtkmodules import all as vtk
from vtkmodules.util.numpy_support import numpy_to_vtk, numpy_to_vtkIdTypeArray, vtk_to_numpy
from scipy.ndimage import gaussian_filter
from PIL import Image, ImageDraw

BG = (0.945, 0.945, 0.94)
_MESH = {}


def tess(shape, quality=0.05):
    """Triangles of a shape. Points are merged per shape, normals are split again at sharp edges."""
    key = (shape.hashCode(), round(shape.BoundBox.Center.x, 3), round(shape.BoundBox.Center.y, 3), round(shape.BoundBox.Center.z, 3), quality)
    if key in _MESH:
        return _MESH[key]
    pts, tris, n = [], [], 0
    for f in shape.Faces:
        p, t = f.tessellate(quality)
        if not t:
            continue
        pts.append(np.array([(q.x, q.y, q.z) for q in p]))
        tris.append(np.array(t, dtype=np.int64) + n)
        n += len(p)
    pd = vtk.vtkPolyData()
    vp = vtk.vtkPoints()
    vp.SetData(numpy_to_vtk(np.vstack(pts).astype(np.float32), deep=1))
    t = np.vstack(tris)
    ca = vtk.vtkCellArray()
    ca.SetCells(len(t), numpy_to_vtkIdTypeArray(np.hstack([np.full((len(t), 1), 3), t]).ravel().astype(np.int64), deep=1))
    pd.SetPoints(vp); pd.SetPolys(ca)
    cl = vtk.vtkCleanPolyData(); cl.SetInputData(pd); cl.ToleranceIsAbsoluteOn(); cl.SetAbsoluteTolerance(1e-3)
    nm = vtk.vtkPolyDataNormals(); nm.SetInputConnection(cl.GetOutputPort()); nm.SetFeatureAngle(32); nm.SplittingOn(); nm.ConsistencyOn(); nm.AutoOrientNormalsOn()
    nm.Update()
    _MESH[key] = nm.GetOutput()
    return _MESH[key]


def actor(pd, colour, alpha=1.0, rough=0.5, metal=0.0, offset=(0, 0, 0)):
    m = vtk.vtkPolyDataMapper(); m.SetInputData(pd); m.ScalarVisibilityOff()
    a = vtk.vtkActor(); a.SetMapper(m); a.SetPosition(*offset)
    p = a.GetProperty()
    p.SetInterpolationToPBR(); p.SetColor(*[c ** 2.0 for c in colour]); p.SetRoughness(rough); p.SetMetallic(metal); p.SetOpacity(alpha)
    return a


def outline(pd, colour, alpha, width, offset=(0, 0, 0)):
    e = vtk.vtkFeatureEdges(); e.SetInputData(pd); e.SetFeatureAngle(38); e.BoundaryEdgesOff(); e.ManifoldEdgesOff(); e.NonManifoldEdgesOff(); e.ColoringOff()
    m = vtk.vtkPolyDataMapper(); m.SetInputConnection(e.GetOutputPort()); m.ScalarVisibilityOff()
    a = vtk.vtkActor(); a.SetMapper(m); a.SetPosition(*offset)
    p = a.GetProperty(); p.SetColor(*colour); p.SetOpacity(alpha); p.SetLineWidth(width); p.LightingOff()
    return a


def _environment():
    """Soft studio light: bright top, light horizon, two softboxes."""
    h, w = 256, 512
    v = np.linspace(1, -1, h)[:, None] * np.ones((1, w))
    img = 0.34 + 0.42 * np.clip(v, 0, 1) + 0.10 * np.clip(-v, 0, 1)
    u = np.linspace(0, 1, w)[None, :] * np.ones((h, 1))
    for cu, cv, su, sv, g in ((0.16, 0.45, 0.07, 0.30, 2.2), (0.62, 0.35, 0.05, 0.35, 1.3), (0.88, 0.6, 0.05, 0.2, 0.8)):
        img = img + g * np.exp(-(np.abs((u - cu) / su) ** 4) - np.abs((v - cv) / sv) ** 4)
    img = np.repeat(img[::-1, :, None], 3, axis=2).astype(np.float32)
    im = vtk.vtkImageData(); im.SetDimensions(w, h, 1)
    im.GetPointData().SetScalars(numpy_to_vtk(img.reshape(-1, 3), deep=1))
    t = vtk.vtkTexture(); t.SetColorModeToDirectScalars(); t.SetInputData(im); t.MipmapOn(); t.InterpolateOn()
    return t


def _shadow(ren, pds, z=0.0, strength=0.42, blur=9.0):
    """Soft contact shadow on the desk."""
    P = np.vstack([vtk_to_numpy(pd.GetPoints().GetData()) + np.array(o) for pd, o in pds])
    lo, hi = P[:, :2].min(0) - 70, P[:, :2].max(0) + 70
    s = 3.0
    size = [int((hi[i] - lo[i]) * s) for i in (0, 1)]
    acc = np.zeros((size[1], size[0]))
    for hmax, weight, b in ((9.0, 0.60, 3.0), (400.0, 0.40, blur * 1.6)):
        im = Image.new('L', size, 0); d = ImageDraw.Draw(im)
        for pd, o in pds:
            q = vtk_to_numpy(pd.GetPoints().GetData()) + np.array(o)
            t = vtk_to_numpy(pd.GetPolys().GetConnectivityArray()).reshape(-1, 3)
            t = t[q[t][:, :, 2].min(1) < z + hmax]
            for tri in ((q[t][:, :, :2] - lo) * s):
                d.polygon([tuple(p) for p in tri], fill=255)
        acc += weight * gaussian_filter(np.asarray(im, float) / 255, b * s)
    rgba = np.zeros((size[1], size[0], 4), np.uint8)
    rgba[..., 3] = (np.clip(acc * strength, 0, 1) * 255).astype(np.uint8)
    im = vtk.vtkImageData(); im.SetDimensions(size[0], size[1], 1)
    im.GetPointData().SetScalars(numpy_to_vtk(rgba.reshape(-1, 4), deep=1))
    tx = vtk.vtkTexture(); tx.SetInputData(im); tx.InterpolateOn()
    pl = vtk.vtkPlaneSource(); pl.SetOrigin(lo[0], lo[1], z - 0.3); pl.SetPoint1(hi[0], lo[1], z - 0.3); pl.SetPoint2(lo[0], hi[1], z - 0.3)
    m = vtk.vtkPolyDataMapper(); m.SetInputConnection(pl.GetOutputPort())
    a = vtk.vtkActor(); a.SetMapper(m); a.SetTexture(tx); a.GetProperty().LightingOff(); a.ForceTranslucentOn()
    ren.AddActor(a)


ROUGH = dict(Screw=(0.3, 0.9), Keycap=(0.55, 0.0), Waveshare_display=(0.12, 0.0), OV5640_lens=(0.1, 0.0), CO_probe=(0.3, 0.8), KY040_enc=(0.3, 0.8))


def shot(case, path, direction, size=(1600, 1600), ghost=False, solid=(), hide=(), moves=(), floor=True, margin=1.08, light=0):
    """direction = the way the camera looks. ghost = printed parts see-through. moves = [((names), (dx, dy, dz)), ...]."""
    ren = vtk.vtkRenderer(); ren.SetBackground(*BG)
    win = vtk.vtkRenderWindow(); win.SetOffScreenRendering(1); win.SetMultiSamples(0); win.SetSize(*size); win.AddRenderer(ren)
    ren.UseImageBasedLightingOn(); ren.SetEnvironmentTexture(_environment(), False)
    ren.SetEnvironmentUp(0, 0, 1); ren.SetEnvironmentRight(1, 0, 0)
    ren.AutomaticLightCreationOff()
    d = np.array(direction, float); d /= np.linalg.norm(d)
    right = np.cross(d, (0, 0, 1)); right /= np.linalg.norm(right); up = np.cross(right, d)
    for (a, b, c), g in (((-1.0, 1.5, 0.7), 1.5), ((1.4, 0.5, 0.8), 0.55), ((0.2, 0.9, -1.2), 0.5)):
        l = vtk.vtkLight(); l.SetLightTypeToSceneLight(); l.SetPositional(False)
        l.SetPosition(*((right * a + up * b - d * c) * 100)); l.SetFocalPoint(0, 0, 0); l.SetIntensity(g); ren.AddLight(l)

    def off(n):
        for keys, v in moves:
            if any(n.startswith(k) for k in keys):
                return v
        return (0, 0, 0)

    allp, casep = [], []
    for p in case.parts:
        if any(p['label'].startswith(h) for h in hide):
            continue
        ss = p['shape'] if isinstance(p['shape'], list) else [p['shape']]
        see = ghost and not any(p['label'].startswith(k) for k in solid)
        for i, s in enumerate(ss):
            pd, o = tess(s), off(p['label'] + '_%d' % (i + 1) if len(ss) > 1 else p['label'])
            if see:
                a = actor(pd, tuple(0.35 + 0.65 * c for c in p['colour']), 0.13, 0.6, 0.0, o)
                ren.AddActor(a)
                ren.AddActor(outline(pd, (0.16, 0.18, 0.22), 0.34, 1.3, o))
            else:
                ren.AddActor(actor(pd, p['colour'], 1.0, 0.55 if sum(p['colour']) > 0.6 else 0.42, 0.0, o))
            allp.append((pd, o))
    for n, s, col in case.hw:
        if any(n.startswith(h) for h in hide):
            continue
        r, m = next((v for k, v in ROUGH.items() if n.startswith(k)), (0.5, 0.0))
        pd, o = tess(s, 0.1), off(n)
        ren.AddActor(actor(pd, col, 1.0, r, m, o)); allp.append((pd, o))
    if floor:
        _shadow(ren, allp)
    P = np.vstack([vtk_to_numpy(pd.GetPoints().GetData())[::3] + np.array(o) for pd, o in allp])
    x, y, z = P @ right, P @ up, P @ d
    cx, cy = (x.min() + x.max()) / 2, (y.min() + y.max()) / 2
    half = max((y.max() - y.min()) / 2, (x.max() - x.min()) / 2 * size[1] / size[0]) * margin
    ang = 16.0
    dist = half / math.tan(math.radians(ang / 2)) + (z.max() - z.min()) / 2
    f = right * cx + up * cy + d * (z.min() + z.max()) / 2
    cam = ren.GetActiveCamera(); cam.SetFocalPoint(*f); cam.SetPosition(*(f - d * dist)); cam.SetViewUp(*up); cam.SetViewAngle(ang)
    ren.ResetCameraClippingRange()
    if ghost:
        ren.SetUseDepthPeeling(1); ren.SetMaximumNumberOfPeels(24); ren.SetOcclusionRatio(0.0); win.SetAlphaBitPlanes(1)
    else:
        basic = vtk.vtkRenderStepsPass()
        ao = vtk.vtkSSAOPass(); ao.SetRadius(10.0); ao.SetBias(1.2); ao.SetKernelSize(256); ao.BlurOn(); ao.SetDelegatePass(basic)
        ren.SetPass(ao)
    win.Render()
    g = vtk.vtkWindowToImageFilter(); g.SetInput(win); g.SetInputBufferTypeToRGB(); g.ReadFrontBufferOff(); g.Update()
    o = g.GetOutput(); w, h, _ = o.GetDimensions()
    img = vtk_to_numpy(o.GetPointData().GetScalars()).reshape(h, w, 3)[::-1]
    win.Finalize()
    Image.fromarray(img).save(path, optimize=True)


def picture(case, path, direction, size=(1600, 1600), **kw):
    """Drawn at double size and scaled down: smooth edges."""
    shot(case, path, direction, (size[0] * 2, size[1] * 2), **kw)
    Image.open(path).resize(size, Image.LANCZOS).save(path, optimize=True)
