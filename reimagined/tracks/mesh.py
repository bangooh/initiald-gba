"""Project Native geometry onto the centreline and sample collision widths."""


import numpy as np
from scipy.ndimage import binary_closing
from scipy.spatial import cKDTree


from .native import models


def batches(folder, code, materials):
    for mat, v, f in models(folder, code):
        if mat in materials:
            yield v[f]


def steel(folder, code, path, materials):
    segments = list(batches(folder, code, materials))
    arc = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path[:, ::2], axis=0), axis=1))]
    tree = cKDTree(path)
    def project(q):
        _, idx = tree.query(q)
        best = np.full(len(q), np.inf)
        s = np.zeros(len(q))
        x = s.copy()
        for d in (-1, 0):
            j = (idx+d).clip(0, len(path)-2)
            a = q-path[j]
            v = path[j+1]-path[j]
            t = ((a*v).sum(1)/(v*v).sum(1)).clip(0, 1)
            e = ((a-t[:, None]*v)**2).sum(1)
            ok = e<best
            s[ok] = (arc[j]+t*(arc[j+1]-arc[j]))[ok]
            x[ok] = ((a[:, 2]*v[:, 0]-a[:, 0]*v[:, 2])/np.hypot(v[:, 0], v[:, 2]))[ok]
            best[ok] = e[ok]
        return s, x
    out = np.zeros((round(arc[-1])+1, 2), 'u1')
    if segments:
        v, ids = np.unique(np.vstack(segments).reshape(-1, 3), axis=0, return_inverse=True)
        s, x = project(v)
        ids = ids.reshape(-1, 3)
        station = np.rint(s[ids]).astype(int)
        for a, b, d in zip(station.min(1), station.max(1), x[ids].mean(1)):
            if 2<abs(d)<12 and b-a <= 24:
                out[a:b+1, int(d>0)] = 1
    for j in range(2):
        out[:, j] = binary_closing(out[:, j], np.ones(4))
    return out


def widths(folder, code, rev, middle, grid):
    suffix = "" if code in ("k_ez", "s_nm") else f"_{rev}"
    raw = (folder / "data/original_physics" / f"collision_{code}{suffix}.rcl").read_bytes()
    header = np.frombuffer(raw, "<u4", count=12).astype(int)
    if tuple(header[:2]) != (0x52434c31, 1) or max(header[4], header[6]) > 32768:
        raise ValueError("Invalid RCL1 header")
    verts = np.frombuffer(raw, "<f4", offset=header[5], count=header[4]*8).reshape(-1, 8)[:, :3].astype(float)
    tri = np.frombuffer(raw, "<i2", offset=header[7], count=header[6]*8).reshape(-1, 8).astype(int)
    if not np.isfinite(verts).all() or tri[:, :3].min() < 0 or tri[:, :3].max() >= len(verts) or tri[:, 3:6].max() >= len(tri):
        raise ValueError("Invalid collision mesh")
    # Edge j joins vertices j-1 and j. A negative material marks a wall.
    neighbor = tri[:, 3:6]
    exposed = (neighbor < 0) | (tri[neighbor.clip(min=0), 7] < 0)
    i, j = np.nonzero((tri[:, 7:8] >= 0) & exposed)
    a, b = verts[tri[i, (j-1) % 3]], verts[tri[i, j]]
    # Slice across the road at each native cell. Exclude other switchbacks
    # by elevation and use the nearest edge on each side of the centreline.

    meters = np.r_[0., np.linalg.norm(np.diff(middle[:, [0, 2]], axis=0), axis=1).cumsum()]
    forward = np.gradient(middle, axis=0)
    forward[:, 1] = 0.
    forward /= np.linalg.norm(forward, axis=1)[:, None]
    half = np.full((len(middle), 2), np.nan)
    for index, (c, direction) in enumerate(zip(middle, forward)):
        left = a[:, 0]*direction[0]+a[:, 2]*direction[2]-c@direction
        right = b[:, 0]*direction[0]+b[:, 2]*direction[2]-c@direction
        cut = ((left*right <= 0.) & (np.abs(left-right) > 1e-7))
        weights = left[cut]/(left[cut]-right[cut])
        offsets = a[cut]+(b[cut]-a[cut])*weights[:, None]-c
        across = offsets[np.abs(offsets[:, 1]) < 3.] @ [-direction[2], 0., direction[0]]
        for side, sign in enumerate((-1, 1)):
            distances = sign*across
            valid = distances[(distances > 0.) & (distances < 25.)]
            if len(valid):
                half[index, side] = valid.min()

    for line in half.T:
        good = np.isfinite(line)&(line>1.3)
        if good.mean()<.90:
            raise ValueError((code, rev, good.mean()))
        line[:] = np.interp(meters, meters[good], line[good])
    # Local smoothing removes triangle seams while preserving lay-bys.

    kernel = np.exp(-.5*(np.arange(-6, 7)/1.5)**2)
    kernel /= kernel.sum()
    result = np.column_stack([
        np.convolve(np.pad(np.interp(grid, meters, side), 6, mode='edge'), kernel, mode='valid')
        for side in half.T
    ]).clip(2.25, 7.95)
    # Preserve a conservative inward envelope at the few abrupt shoulder
    # transitions where a one-metre step would exceed the wall solver limit.
    ramp = .34*grid[:, None]
    result = np.minimum.accumulate(result-ramp, axis=0)+ramp
    result = np.minimum.accumulate((result+ramp)[::-1], axis=0)[::-1]-ramp
    return result.clip(2.25, 7.95)
