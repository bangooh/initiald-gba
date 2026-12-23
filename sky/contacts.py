"""Sample GD trees against actual land triangles and the two road directions."""
import struct

import numpy as np
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

from course.mesh import unpack

# Material slots used by the port for tree crowns and support surfaces.
# foliage, cliff, bend marker, warning, regulatory, reflector, architecture
mats = [
    ([104, 105, 107, 108, 109, 110, 20, 21, 22, 127, 128], [147, 88, 86, 103], [64], [65, 67, 85], [63], [40, 39], [76, 77, 78]),
    ([97, 98, 101, 102, 38, 25, 77, 78, 79], [109, 32, 94, 60, 0], [86, 87], [12, 89, 53], [52, 51], [69, 21], [57, 58, 59, 63]),
    ([100, 11, 12, 56, 57, 60, 117, 101, 102, 103, 104, 105, 119], [23, 121, 118, 10, 82, 83, 93], [79, 95], [68, 76, 74], [88, 89], [29], [61, 62, 63, 64]),
    ([161, 163, 162, 160, 142, 168, 24, 25, 21, 22, 23, 165, 166], [209, 46, 54, 147, 158, 32, 33], [83, 84], [119, 121, 124, 123, 122, 120, 130], [92, 90, 93, 89, 87, 88], [60], [48, 49, 50, 51]),
    ([105, 85, 108, 104, 107, 86, 103, 37, 38, 39, 23], [119, 126, 121, 3, 35, 120, 123], [131], [64, 95], [54, 55, 51, 56], [70], [70, 71]),
    ([145, 144, 32, 59, 161, 68, 70, 142, 69, 33, 34, 143], [146, 24, 63, 156, 128, 129, 132], [164], [85, 94, 83], [82, 84], [119], [3, 4, 5, 6]),
    ([130, 49, 102, 53, 104, 103, 52, 84, 88, 89, 90, 91, 92, 101], [57, 5, 61, 51, 19, 41, 122], [], [48], [34], [42], [72, 73, 74, 75, 76, 77, 78, 79]),
    ([133, 137, 135, 136, 134, 115, 66, 67, 68, 69, 92, 93, 94, 95, 96, 97, 98, 99], [61, 104, 121, 123, 130, 131, 132, 15, 16, 45], [31], [50, 48, 55, 53, 57, 56, 51], [19, 52, 40, 49], [110], [9, 10, 11, 12]),
    ([161, 163, 162, 160, 142, 168, 24, 25, 21, 22, 23, 165, 166], [205, 46, 54, 147, 158, 32, 33], [83, 84], [119, 121, 124, 123, 122, 120, 130], [92, 90, 93, 89, 87, 88], [60], [48, 49, 50, 51]),
]
cars = [
    [3, 4, 5, 6, 7, 8, 9, 10, 11, 12],
    [4, 5, 6, 7, 8, 9, 10, 11],
    [0, 1, 2, 3, 4],
    [2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12],
    [7, 8, 9, 10, 11, 12, 13],
    [13, 14, 15, 16, 17, 18, 19],
    [0, 1, 2],
    [0],
    [2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12],
]

land_ids = [
    [86, 87, 54, 112],
    [33, 60, 37, 108, 82, 94, 109, 104],
    [100, 104, 102, 101, 103, 121, 85],
    [142, 146, 46, 174, 75],
    [39, 38, 31, 121, 119, 114, 118, 125],
    [63, 64, 65, 158, 146, 157, 123, 62],
    [130, 49, 51, 55, 4, 123, 54, 115],
    [133, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 121, 123, 130, 131, 132],
    [142, 146, 46, 75],
]


def opaque(host, code, materials):
    root = host / 'model/course' / code
    base = root / (code[2:] + '_tex')
    table = list(struct.iter_unpack('<HHB3xI4x', base.with_suffix('.tbl').read_bytes()))
    tex = unpack(base.with_suffix('.bin.nz'))
    for slot in materials:
        w, h, fmt, offset = table[slot]
        pixels = np.frombuffer(tex, '<u2', w * h, offset=offset)
        if fmt not in (0, 1, 2):
            raise ValueError('Unexpected course texture format')
        if fmt == 1 or (pixels < 32768).mean() < 0.045:
            yield slot


class Terrain:
    def __init__(self, i, host, c, groups):
        parts = []
        tags = []
        eligible = set(opaque(host, c, land_ids[i]))
        for k, v, f in groups:
            if k not in eligible or k not in land_ids[i]:
                continue
            tri = v[f].astype(float)
            a, b, d = tri.transpose(1, 0, 2)
            normal = np.cross(b - a, d - a)
            area = abs(normal[:, 1])
            valid = (area > 0.08) & (area >= 0.225 * np.linalg.norm(normal, axis=1))
            if valid.any():
                parts.append(tri[valid])
                tags.extend([k] * valid.sum())
        tri = np.vstack(parts)
        tags = np.array(tags)
        # Ignore isolated detail materials. Broad surfaces only.
        a, b, d = tri.transpose(1, 0, 2)
        area = abs(np.cross(b - a, d - a)[:, 1])
        good = np.bincount(tags, weights=area)[tags] > 120
        self.tri = tri[good]
        self.tags = tags[good]
        self.ctr = self.tri.mean(1)[:, ::2]
        self.radius = np.linalg.norm(self.tri[:, :, ::2] - self.ctr[:, None], axis=2).max(1)
    def sample(self, points):
        q = np.asarray(points)
        tree = cKDTree(q[:, ::2])
        groups = tree.query_ball_point(self.ctr, self.radius + 3.01)
        n = np.array(list(map(len, groups)))
        a = np.repeat(np.arange(len(groups)), n)
        b = np.fromiter((j for g in groups for j in g), int)
        A, B, C = self.tri[a].transpose(1, 0, 2)
        P = q[b]
        def cross(x, y):
            return x[:, 0] * y[:, 2] - x[:, 2] * y[:, 0]
        den = cross(B - A, C - A)
        u = cross(P - A, C - A) / den
        v = cross(B - A, P - A) / den
        inside = (u >= -1e-06) & (v >= -1e-06) & (u + v <= 1.000001)
        hit = A + (B - A) * u[:, None] + (C - A) * v[:, None]
        dist = np.where(inside, 0.0, np.inf)
        for x, y in [(A, B),(B, C),(C, A)]:
            d = y - x
            k = (((P - x)[:, ::2] * d[:, ::2]).sum(1) / (d[:, ::2] ** 2).sum(1)).clip(0, 1)
            r = x + k[:, None] * d
            gap = np.linalg.norm((r - P)[:, ::2], axis=1)
            update = gap < dist
            hit[update] = r[update]
            dist[update] = gap[update]
        dy = abs(hit[:, 1] - P[:, 1])
        ok = (dist <= 3) & (dy <= 6)
        # Prefer direct hits. Different levels of a switchback share XZ.
        rank = np.where(dist > 0.0001, 10 + dist * 2, 0) + dy
        order = np.argsort(rank[ok], kind='stable')
        candidates = np.flatnonzero(ok)[order]
        j, ix = np.unique(b[candidates], return_index=True)
        sel = candidates[ix]
        out = np.c_[q, np.full((len(q), 2), -1.0)]
        out[j, :3] = hit[sel]
        out[j, 3] = dist[sel]
        out[j, 4] = self.tags[a[sel]]
        return out


def components(v, ids):
    pts, j = np.unique(np.round(v, 2), axis=0, return_inverse=True)
    j = j.ravel()[ids]
    g = coo_matrix((np.ones(j.size), (j.ravel(), np.roll(j, 1, axis=1).ravel())), shape=(len(pts),) * 2)
    n, L = connected_components(g, directed=False)
    lo = np.full((n, 3), np.inf)
    hi = -lo
    np.minimum.at(lo, L, pts)
    np.maximum.at(hi, L, pts)
    return (lo, hi)


def spectators(host, code):
    # Adjacent billboard meshes alternate the two portrait slots. The artist
    # starts on the other slot for the following course/bank combinations.
    files = [f for f in sorted((host/'path').glob(code[:4]+'_path_*.bin'))
             if f.stem.rsplit('_', 1)[-1].startswith(('gal', 'human', 'hito'))]
    seen = set()
    for file in files:
        # Exclude the two Irohazaka banks with no daytime owner.
        if file.stem in ('s_uh_path_hito14', 's_uh_path_hito24'):
            continue
        raw = file.read_bytes()
        n, dims = struct.unpack_from('<II', raw)
        if dims != 3 or len(raw) != 8 + 12 * n:
            raise ValueError('Invalid spectator bank')
        points = np.frombuffer(raw, '<f4', offset=8).reshape(n, 3).copy()
        if code in ('s_uh', 'h_hd'):
            points[:, 1] -= 0.03
        alt = code == 's_nm' or file.stem.endswith(('h_hd_path_gal26',
                                                      's_uh_path_hito09', 's_uh_path_hito19'))
        for index, p in enumerate(points):
            if tuple(p) not in seen:
                seen.add(tuple(p))
                yield (p.astype(float), 7 if (index + alt) % 2 else 11, 1.77)


def scenery(host, code, i, groups):
    things = []
    for path in sorted((host/'tree').glob(code[:4]+'_*tree*.bin')):
        for k, x, y, z, scale in struct.iter_unpack('<I3f8xf12x', path.read_bytes()):
            things.append(([x, y, z], 8 if k % 3 != 1 else 1, min(11, max(5, 7.6 * scale))))
    things.extend(spectators(host, code))
    cloud = []
    for k, v, ids in groups:
        kind = next((j for j, group in enumerate(mats[i]) if k in group), -1)
        if k in cars[i]:
            kind = 7
        if kind < 0:
            continue
        if kind == 0:
            for part in (v, (v[ids[:, 0]]+v[ids[:, 1]])*.5):
                cloud.append(np.c_[part, np.full(len(part), int(k not in land_ids[i]))])
        if kind == 1 or (kind == 0 and k in land_ids[i]):
            continue
        lo, hi = components(v, ids)
        for a, b in zip(lo, hi):
            dx, h, dz = b - a
            w = np.hypot(dx, dz)
            p = (a + b) * 0.5
            p[1] = a[1]
            if kind == 0:
                if 2.2 < h < 23 and 1.4 < w < 22:
                    things.append((p, k % 2, min(11, h)))
            elif kind==7:
                if 0.55 < h < 2.6 and 1.35 < w < 6:
                    things.append((p, 10, 1.55))
            elif kind==6:
                if 3 < h < 14 and 4 < w < 30:
                    things.append((p, 2, min(8, h)))
            elif .18<w<3.9 and .12<h<3.6:things.append((p,[0,0,3,5,6,4][kind],h))
    return (np.vstack(cloud), things)


def path(host, route):
    raw = (host / 'path' / (route['code'] + '_path.bin')).read_bytes()
    n, dims = struct.unpack_from('<II', raw)
    if dims != 3 or len(raw) != 8 + n * 12:
        raise ValueError('Unexpected route shape')
    center = np.frombuffer(raw, '<f4', offset=8).reshape(-1, 3).astype(float)
    if route['id'] % 2:
        center = center[::-1]
    stations = route['start'] + np.arange(route['goal'] + 1)
    if route['goal'] > n - 1:
        stations %= n - 1
    p = center[stations]
    u = np.r_[0, np.linalg.norm(np.diff(p[:, ::2], axis=0), axis=1).cumsum()]
    if round(u[-1]) != route['gates'][-1]:
        raise ValueError('End of path does not match the route')
    return (p, u, n - 1)


def contacts(host, output, r, objs, land):
    i = r['id']
    pos, u, period = path(host, r)
    loop = r['goal'] > period
    end = r['gates'][-1]
    t = cKDTree(pos[:period] if loop else pos)
    key = i if i < 16 else i - 10
    edges = np.fromfile(output / f'build/space43/path{key}p2.bin', '<i2').reshape(-1, 2)
    xyz = np.array([p for p, k, h in objs])
    dist, idx = t.query(xyz)
    rows = []
    origins = {}
    for (p, k, h), j, radius in zip(objs, idx, dist):
        if radius > 26:
            continue
        dx, _, dz = pos[min(j + 1, len(pos) - 1)] - pos[max(0, j - 1)]
        x, y, z = p - pos[j]
        d = np.hypot(dx, dz)
        side = (dx * z - dz * x) / d
        m = round(u[j] + (dx * x + dz * z) / d)
        if not 0 <= m <= end:
            continue
        rim = edges[m, int(side > 0)] / 4096
        if abs(side) < rim - 0.45 or abs(side) > 24 or y > 11 or (y < -6):
            continue
        if k in [0, 1, 8]:
            if abs(side) > 17 or y > 6:
                continue
        if k in [3, 4, 5, 6]:
            if y < -0.7 or y > 5.5:
                continue
            h = np.clip(y + h, 0.8, 3.8)
            y = 0
        if k == 2 and abs(side) < rim + 1:
            continue
        sign = 1 if side > 0 else -1
        # Ground supports. Do not float billboards above the road's visible verge.
        offset = sign * round(42 + 10 * max(0, abs(side) - rim))
        while m<=end:
            record = (m, offset, k, round(h * 10), round(y * 10))
            rows.append(record)
            if k in (0, 1, 8):
                origins.setdefault(record, p)
            if not loop:
                break
            m += round(u[period])
    keep = []
    last = {}
    for m, s, k, h, y in sorted(rows, key=lambda o:(o[0], abs(o[1]))):
        tag = (s > 0, 0 if k in (1, 8) else k)
        if m - last.get(tag, -100) < [5, 5, 13, 2, 3, 2, 2, 1, 5, 1, 3, 1][k]:
            continue
        last[tag] = m
        keep.append((m, s, k, h, y))
    # Intersect the unrounded source XZ, never the quantised GBA offset.
    ids = [j for j, row in enumerate(keep) if row in origins]
    pts = np.asarray([origins[keep[j]] for j in ids])
    hits = land.sample(pts)
    # True holes or vertical cliff faces have no ground at the source
    # footprint. Move only the unsupported root to a sampled shoulder point.
    m0 = np.array(keep)[ids, 0]
    pathpoint = np.stack([np.interp(m0, u, col) for col in pos.T], 1)
    missing = np.flatnonzero(hits[:, 3] < 0)
    if len(missing):
        v = pathpoint[missing] - pts[missing]
        v /= np.linalg.norm(v[:, ::2], axis=1)[:, None]
        samples = pts[missing, None, :] + v[:, None, :] * np.arange(0.5, 8.01, 0.5)[None, :, None]
        alt = land.sample(samples.reshape(-1, 3)).reshape(len(missing), -1, 5)
        for j, candidates in zip(missing, alt):
            for q in candidates:
                if q[3] == 0 and np.linalg.norm((q[:3] - pathpoint[j])[::2]) >= edges[m0[j], int(keep[ids[j]][1] > 0)] / 4096 + 0.15:
                    hits[j] = q
                    hits[j, 3] = np.linalg.norm((q[:3] - pts[j])[::2])
                    break
    # Re-project adjusted support XZ into the race direction. Preserve lap.
    for j in np.flatnonzero(hits[:, 3]>0):
        ix = ids[j]
        m, s, k, h, y = keep[ix]
        step = np.array([np.interp(m + 1, u, col) - np.interp(m - 1, u, col) for col in pos.T])[::2]
        step /= np.linalg.norm(step)
        delta = (hits[j, :3] - pts[j])[::2]
        m = int(np.clip(m + round(step @ delta), 0, end))
        shift = round(10 * (step[0] * delta[1] - step[1] * delta[0]))
        keep[ix] = (m, max(42, s + shift) if s > 0 else min(-42, s + shift), k, h, y)
    unsupported = {ids[j] for j in np.flatnonzero(hits[:, 3] < 0)}
    order = sorted((j for j in range(len(keep)) if j not in unsupported), key=lambda j: keep[j][0])
    records = np.asarray([keep[j] for j in order])
    lookup = {idx: k for k, idx in enumerate(ids)}
    order = [lookup[j] for j in order if j in lookup]
    heights = np.asarray(keep)[ids, 3][order]
    # R75 used seven decimal places between the contact and skyline passes.
    roots = np.round(hits[order, :3], 7)
    crowns = roots.copy()
    crowns[:, 1] += heights * 0.1
    # R36 grouped separate panel surfaces sharing the same support in
    # Akina. Count one placement per stack, keeping low A-frames separate.
    stations = []
    signposts = set()
    for m, side, kind, height, _ in records:
        if r['code'] == 'k_df' and kind in (3, 5, 6):
            key = (m, side > 0, kind == 5 and height < 20)
            if key in signposts:
                continue
            signposts.add(key)
        stations.append(m)
    index = np.searchsorted(stations, np.arange(0, end + 112, 8)).astype('<u2')
    return (roots, crowns, index.tobytes())
