"""Measure the mesh and fit rear camera coefficients using the generated tile layout."""
from pathlib import Path
import numpy as np
from scipy.spatial import ConvexHull
import struct, json, re
from generate import read_mesh
D, F, E, L, STEP = (4.599998474, 112.8542099, 1.680000067, 256 / 221, 180 / 128)

def assembly(car, read):
    """Recover four tire contacts, two lamp edges and a convex hull from the mesh."""
    key = car['folder']
    path = 'original_models/' + key + '/appearance_v2/color_00/state_1.'
    mesh = read_mesh(read(car['model'][5:]))
    a = read(path + 'idasasm')
    roles = json.loads(read(path + 'json'))['draws']
    points = []
    wheels = []
    rims = []
    lamps = []
    for p, info in zip(struct.iter_unpack('<I16f', a[16:]), roles, strict=True):
        mat = np.array(p[1:], '<f4').reshape(4, 4)
        slot = info['slot']
        for v, idx, _, _ in mesh[p[0]]:
            if not len(idx):
                continue
            pos = v[:, 1:4] @ mat[:3, :3].T + mat[:3, 3]
            points.append(pos[idx])
            if slot in (52, 60, 61, 62, 63):
                wheels.append(pos)
            if slot == 52:
                rims.append(mat[:3, 3])
            if slot in (2, 4, 193):
                lamps.append(pos[idx])
    raw = np.concatenate(points).astype(float)
    floor = np.concatenate(wheels)[:, 1].min()
    hubs = np.unique(rims, axis=0).astype(float)
    hubs = hubs[np.lexsort((hubs[:, 2], np.sign(hubs[:, 0])))]
    hubs[:, 1] = floor
    assert hubs.shape == (4, 3)
    edges = []
    if lamps:
        f = np.concatenate(lamps).astype(float).reshape(-1, 3, 3)
        f = f[(f[:, :, 2].max(1) < -1.05) & (np.abs(f[:, :, 0]).max(1) > 0.29)]
        for sign in (1, -1):
            a = f[(f[:, :, 0] * sign).max(1) > 0.29]
            if not len(a):
                continue
            v = a.reshape(-1, 3)
            v = v[v[:, 0] * sign > 0.29]
            v = v[v[:, 0] * sign > np.max(v[:, 0] * sign) * 0.65]
            hi, lo = (max(v[:, 1]), min(v[:, 1]))
            if hi - lo < 0.025:
                continue
            for mix in (0.84, 0.16):
                y = lo + mix * (hi - lo)
                u = a.reshape(-1, 3)
                w = np.roll(a, 1, axis=1).reshape(-1, 3)
                use = (u[:, 1] - y) * (w[:, 1] - y) < 0
                u, w = (u[use], w[use])
                if len(u):
                    c = u + (w - u) * ((y - u[:, 1]) / (w[:, 1] - u[:, 1]))[:, None]
                    point = c[(sign * c[:, 0]).argmax()]
                    if point[0] * sign >= 0.23:
                        edges.append(point)
    assert len(edges) == 4
    light = np.array(edges).reshape(2, 2, 3).mean(1)
    gauges = np.vstack([hubs, light])
    hull = raw[ConvexHull(raw).vertices]
    gauges[:, 1] -= floor
    hull[:, 1] -= floor
    return (gauges, hull, float(floor))
STATIONS = ((1.75, 0.0), (4.4, 0.0), (9.4, 0.0), (4.4, 26.565051177), (4.4, -26.565051177))

def project(m, pts, angle, d=0.0, x=0.0, base=False):
    ang = np.radians(angle)
    s, c = (np.sin(ang), np.cos(ang))
    e = E
    if base:
        e = eye[m]
    u, v, w = pts.T
    z = D + d + u * s + w * c
    if np.any(z <= 0):
        raise ValueError('Geometry crosses the camera plane')
    return np.column_stack((F * (L * x - u * c + w * s) / z, F * (e - v) / z))

def source(m, q):
    a = q * STEP
    hull = project(m, hulls[m], a, base=True)
    g = project(m, gauges[m], a, base=True)
    move = np.clip(0.0, -62.0 - hull[:, 0].min(), 62.0 - hull[:, 0].max())
    offset = np.array([64.0 + move, -1.0]) - core[m, q + 26]
    return (g + offset, hull + offset)

def nominal(m, d):
    if d <= 7:
        return (D + d) / D
    return (1 - (d - 7) / 8) * (D + d) / D + (d - 7) / 8 * np.ptp(project(m, hulls[m], 0)[:, 1]) / np.ptp(project(m, hulls[m], 0, d)[:, 1])

def target(m, q, d, bearing):
    x = np.tan(np.deg2rad(bearing)) * (D + d)
    a = q * STEP + bearing
    return (project(m, gauges[m], a, d, x), project(m, hulls[m], a, d, x))

def solve(m, n, d, bearing):
    src, hull = source(m, -n)
    dst, shape = target(m, -n, d, bearing)
    zoom = nominal(m, d)
    width, height = np.ptp(hull, axis=0)
    targetW, targetH = np.ptp(shape, axis=0) * zoom
    ax = src[2, 0] - src[3, 0]
    tx = (dst[2, 0] - dst[3, 0]) * zoom
    wr = width / targetW
    toward = np.clip((n - 7) / 19, 0, 1)
    weight = 0.62 * toward
    pa = wr + weight * (np.clip(ax / max(tx, 0.1), wr * 0.84, wr * 1.16) - wr)
    pa = np.clip(pa, 0.7, 1.52)
    pd = np.clip(height / targetH, 0.78, 1.93)
    pa = 0.82 * wr + 0.18 * pa
    pa = np.clip(pa, 0.84, 1.44)
    bound = min(1.5, pa * 1.43)
    pd = np.clip(pd, 0.94, bound)
    pc = end = 0.0
    if n > 0:
        edge = np.ceil(16 / (pa * zoom)) * zoom
        dx = src[5, 0] - src[4, 0]
        dy = src[5, 1] - src[4, 1]
        pitch = (dst[5, 1] - dst[4, 1]) / max(1.0, dst[5, 0] - dst[4, 0])
        ratio = (dst[2, 1] - dst[3, 1]) * zoom
        panel = np.clip(dy * pa / max(1.0, dx) - pd * pitch, -0.18, 0.18)
        side = (src[2, 1] - src[3, 1] - pd * ratio) * pa / max(1.0, ax)
        side = np.clip(side, -0.12, 0.18)
        strength = np.clip(n / 19, 0, 1)
        centre = panel * (1 - 0.61 * strength) + side * 0.61 * strength
        limit = min(0.14, 0.017 * n)
        pc = np.clip(centre, -limit, limit)
        end = pc + np.clip(panel - pc, -0.075 * strength, 0.075 * strength)
        end = np.clip(end, -limit, limit)
        x = hull[:, 0] / pa
        height_after = np.ptp(hull[:, 1] - pc * x - (end - pc) * np.maximum(x - edge, 0))
        pd = np.clip(height_after / targetH, 0.96, bound)
    return np.rint([(pa - 1) * 128, (pd - 1) * 128, pc * 256, end * 256]).astype(int)

def bake(metadata, heights, work, scratch):
    """The original object centre is the first rectangle plus (48, 32) pixels."""
    global gauges, hulls, eye, core
    gauges, hulls, floors = zip(*metadata)
    eye = 1.700000067 - np.asarray(heights, float) - np.array(floors)
    layout = (work / 'share46/layout46.h').read_text()
    entries = layout.split('layout46[35][53]={', 1)[1].split('};', 1)[0]
    parts = layout.split('parts46[]={', 1)[1].split('};', 1)[0]
    groups = np.array(list(map(int, re.findall('[0-9]+', entries)))).reshape(35, 53, 5)[:, :, 4]
    rectangles = np.array([[int(i) for i in re.findall('[0-9]+', line)[1:3]] for line in parts.splitlines() if '{' in line])
    core = rectangles[groups] * 8 + [48, 32]
    table = np.array([[[solve(m, n, d, b) for d, b in STATIONS] for n in range(27)] for m in range(35)])
    assert table.min() >= -128 and table.max() < 128
    with (scratch / 'wheel7.h').open('w') as f:
        print('// Generated by bake7.py. Relative PA,PD Q7 and inverse vertical shears Q8.', file=f)
        print('static const signed char wheel7[945][5][4] __attribute__((aligned(4)))={', file=f)
        for row in table.reshape(-1, 5, 4):
            print('  {' + ','.join(('{' + ','.join(map(str, t)) + '}' for t in row)) + '},', file=f)
        print('};', file=f)
    return table
