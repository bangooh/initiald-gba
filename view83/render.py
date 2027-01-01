"""Build both opponent camera banks directly from the vehicle meshes."""
import os
import sys
import ctypes as c
from pathlib import Path
import subprocess
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from scipy.spatial import cKDTree
here = Path(__file__).resolve().parent
veh = here.parent / 'reimagined/vehicles'
sys.path.insert(0, str(here.parent))
sys.path.insert(0, str(veh / 'garage/render'))
import make as g
import geometry, rear, bumper
from extras.palette import CAR_PALETTE, rgb, rgb565
F = 134.9198761

def palette():
    """Use the same 48 quantized entries as garage.render.make."""
    data = np.frombuffer(rgb565(list(map(rgb, CAR_PALETTE))), '<u2', count=48)
    return np.stack([(data >> s & 31) * 255 // 31 for s in (0, 5, 10)], axis=1).astype('u1')

def initialize(native, scratch):
    global cars, read, lib, lookup
    read, cars = g.source(native)
    assert len(cars) == 35
    colors = palette()
    valid = np.array([i for i in range(1, 48) if i not in (*range(8, 16), 29, 30, 39)], 'u1')
    tree = cKDTree(colors[valid])
    values = np.indices((32, 32, 32)).reshape(3, -1).T * 8 + 4
    lookup = valid[tree.query(values)[1]]
    lib = c.CDLL(str(scratch / 'point.so'))
    p = c.c_void_p
    n = c.c_int
    lib.raster.argtypes = [p, p, n, p, p, n, n, p, p, n]
    lib.raster.restype = None
    lib.reduce.argtypes = [p, p, n, n, n]
    lib.reduce.restype = None
    lib.warp9.argtypes = [p, p, p, p, c.c_double, c.c_double, c.c_double, n]
    lib.warp9.restype = n

def render_rear(m, model):
    """Sample the 9 m texture using the depth of each chase-camera subpixel."""
    g.W, g.H = (128, 80)
    p, runs, tex, plate, digits, wheel = model
    calib = g.fit(p[:, :3], m)
    eye, views = calib
    assert p.dtype == np.float32
    frames = []
    S = 4
    B = 20
    for i in range(53):
        k = i - 26
        a = np.pi * k / 128
        co = np.cos(a)
        si = np.sin(a)
        cx, bottom = views[i]

        def target(v):
            u = g.projection(v, a, eye)
            u[:, 0] = cx + u[:, 0] * g.FOCAL39
            u[:, 1] = -1 + u[:, 1] * g.FOCAL39
            return u
        q = p.copy()
        q[:, 5] = -co * p[:, 5] + si * p[:, 7]
        q[:, 7] = co * p[:, 7] + si * p[:, 5]
        xf, yf, zf = p[:, :3].T
        floor = float(wheel[:, 1].min())
        q[:, 2] = 9 + xf * si + zf * co
        q[:, 0] = 64 + 1.75 * g.FOCAL39 * (256 / 221) * (-xf * co + zf * si) / q[:, 2]
        q[:, 1] = 10 + 1.75 * g.FOCAL39 * (1.68 + floor - yf) / q[:, 2]
        assert q[:, 0].min() > 0 and q[:, 0].max() < 128 and (q[:, 1].min() > 0) and (q[:, 1].max() < 80)

        def raster(b):
            pix = np.zeros((80 * b, 128 * b), 'u1')
            z = np.zeros(pix.shape, 'f4')
            lib.raster(q.ctypes.data, runs.ctypes.data, len(runs), tex.ctypes.data, lookup.ctypes.data, 128 * b, 80 * b, z.ctypes.data, pix.ctypes.data, b)
            return (pix, z)

        def resolve(pix, b):
            out = np.empty((80, 128), 'u1')
            lib.reduce(pix.ctypes.data, out.ctypes.data, 128, 80, b)
            return out
        tex9, z9 = raster(B)
        q[:, :3] = target(p[:, :3])
        shade, z = raster(S)

        def finish():
            out = resolve(shade, S)
            g.contour(out)
            x, y, _ = target(plate[None, :])[0]
            g.add_plate(out, round(x), round(y), digits, k)
            g.add_shadow(out, target, wheel, bottom)
            return out
        base = finish()
        lib.warp9(shade.ctypes.data, z.ctypes.data, tex9.ctypes.data, z9.ctypes.data, cx, eye, floor, B)
        dst = finish()
        assert not np.any((base != 0) != (dst != 0))
        frames.append((base, dst))
    return np.asarray(frames, 'u1')

def render_bumper(m, model, contacts):
    """Use a fixed 0.98 m eye with a 9 m centre distance and 10x supersampling."""
    g.W, g.H = (64, 32)
    p, runs, tex, plate, digits, wheel = model
    B = 10
    gauges = contacts.copy()
    floor = float(wheel[:, 1].min())
    frames = []
    points = []
    stats = []
    gauges[:, 1] += floor
    for k in range(-26, 27):
        co = np.cos(k * np.pi / 128)
        si = np.sin(k * np.pi / 128)

        def project(v):
            x, y, z = v.T
            depth = 9 + x * si + z * co
            assert depth.min() > 0
            return np.column_stack((32 + F * (-x * co + z * si) / depth, 11 + F * (0.98 + floor - y) / depth, depth))
        q = p.copy()
        q[:, :3] = project(p[:, :3])
        shift = float(np.clip(0.0, 1 - q[:, 0].min(), 63 - q[:, 0].max()))
        q[:, 0] += shift
        assert q[:, 0].min() > 0 and q[:, 0].max() < 64 and (q[:, 1].min() > 0) and (q[:, 1].max() < 31), (m, k, q[:, :2].min(0), q[:, :2].max(0))

        def camera(v):
            return project(v) + np.array([shift, 0, 0])
        q[:, 5] = -co * p[:, 5] + si * p[:, 7]
        q[:, 7] = co * p[:, 7] + si * p[:, 5]
        tp = camera(gauges)[:4, :2]
        pair = tp[[3, 2]] if k < 0 else tp[[1, 0]]
        points.append(pair)
        pix = np.zeros((32 * B, 64 * B), 'u1')
        z = np.zeros(pix.shape, 'f4')
        lib.raster(q.ctypes.data, runs.ctypes.data, len(runs), tex.ctypes.data, lookup.ctypes.data, 64 * B, 32 * B, z.ctypes.data, pix.ctypes.data, B)
        out = np.empty((32, 64), 'u1')
        lib.reduce(pix.ctypes.data, out.ctypes.data, 64, 32, B)
        g.contour(out)
        x, y, dep = camera(plate[None, :])[0]
        x = int(round(x))
        y = int(round(y))
        if 4 <= x < 60 and 2 < y < 29:
            chars = ('75557', '26227', '71747', '71717', '55711', '74717', '74757', '71111', '75757', '75717')
            w = 8 if abs(k) < 14 else 7 if abs(k) < 21 else 6
            pat = np.full((4, w), 7, 'u1')
            pat[0] = 6
            for j, d in enumerate(digits):
                for row, r in enumerate([0, 2, 4]):
                    v = int(chars[d][r])
                    x0 = j * (w // 2) + 1
                    if v & 6:
                        pat[row + 1, x0] = 3
                    if v & 1:
                        pat[row + 1, x0 + 1] = 3
            out[y - 2:y + 2, x - w // 2:x - w // 2 + w] = pat
        g.add_shadow(out, camera, wheel, 30)
        iy, ix = np.nonzero(out)
        assert len(ix) > 230 and 0 < iy.min() and (iy.max() < 32)
        stats.append([round(shift, 5), ix.min(), ix.max(), iy.min(), iy.max()])
        frames.append(out)
    return (np.asarray(frames, 'u1'), np.asarray(points), np.asarray(stats))

def draw(task):
    index, scratch = task
    car = cars[index]
    metadata = geometry.assembly(car, read)
    model = g.assemble(read, car)
    np.save(scratch / f'rear_{index}.npy', render_rear(index, model))
    body, anchors, bounds = render_bumper(index, model, metadata[0])
    return (metadata, body, anchors, bounds)

def main(native, work, scratch):
    subprocess.run(['c++', '-O3', '-std=c++17', '-fPIC', '-shared', str(veh / 'garage/render/player.cpp'), str(here / 'point.cc'), '-o', str(scratch / 'point.so')], check=True)
    jobs = min(4, os.cpu_count() or 1)
    with ProcessPoolExecutor(jobs, initializer=initialize, initargs=(native, scratch)) as pool:
        records = list(pool.map(draw, [(i, scratch) for i in range(35)]))
    metadata, frames, points, bounds = zip(*records)
    g.load_dimensions(native)
    import joint84
    joint84.write(metadata, g.RIDE39, scratch)
    geometry.bake(metadata, g.RIDE39, work, scratch)
    rear.pack(work, scratch)
    bumper.anchors(np.asarray(points), np.asarray(bounds), scratch)
    bumper.pack(np.asarray(frames), palette(), scratch)
if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
