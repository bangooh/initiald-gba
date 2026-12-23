"""Intersect roadside geometry with the path planes at one-metre intervals."""
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

from sky.contacts import path
from sky.mesh import models

from sky.ridge import walls as WALLS, ground as GROUND

FENCES = {0:118, 2:117}


def islands(vertices, faces):
    """Weld coincident UV seams without connecting separate objects."""
    pts = vertices[faces]
    _, ids = np.unique(np.rint(vertices*1000).astype('i4'), axis=0, return_inverse=True)
    index = ids.ravel()[faces]
    size = int(index.max()) + 1
    net = coo_matrix((np.ones(len(faces)*2, 'u1'),
                      (index[:, :2].ravel(), index[:, 1:].ravel())), shape=(size, size))
    _, labels = connected_components(net, directed=False)
    hit = labels[index[:, 0]]
    order = hit.argsort()
    for sub in np.split(order, np.flatnonzero(np.diff(hit[order])) + 1):
        points = pts[sub].reshape(-1, 3)
        span = np.ptp(points, axis=0)
        yield sub, span[1], np.linalg.norm(span[::2])


def collect(host, code, i):
    chunks = []
    stems = []
    for mat, vertices, faces in models(host, code):
        if mat not in WALLS[i] and mat not in GROUND[i]:
            continue
        # Remove isolated tree trunks and poles from the continuous banks.
        if (i, mat) in ((1, 104), (5, 146), (6, 5)):
            retain = np.ones(len(faces), bool)
            for sub, h, width in islands(vertices, faces):
                if i == 6 and 10.7 < h < 10.9 and width < .60 and 2 <= len(sub) <= 12:
                    stems.append(vertices[faces[sub]].reshape(-1,3).astype(float))
                    retain[sub] = False
                elif (i == 1 and len(sub) in (6, 7, 9) and width < 3.6 or
                      i == 5 and len(sub) in (3, 7, 12, 18, 25) and width < 4.5):
                    retain[sub] = False
            faces = faces[retain]
        if not len(faces):
            continue
        tri = vertices[faces].astype(float)
        a, b, c = tri.transpose(1, 0, 2)
        normal = np.cross(b-a, c-a)
        lengths = np.linalg.norm(normal, axis=1)
        keep = lengths > .035
        vertical = (mat in WALLS[i]) & (abs(normal[:, 1]) < .86 * lengths)
        if keep.any():
            chunks.append((tri[keep], vertical[keep], np.full(keep.sum(), mat == FENCES.get(i))))
    if not chunks:
        raise ValueError(f'No terrain in {code}')
    return tuple(np.concatenate(x) for x in zip(*chunks)), stems


def posts(p, u, rims, stems):
    groups = []
    for pts in stems:
        for group in groups:
            if np.linalg.norm(group[0].mean(0) - pts.mean(0)) < .60:
                group.append(pts)
                break
        else:
            groups.append([pts])
    rows = set()
    v = p[1:, ::2] - p[:-1, ::2]
    for group in groups:
        pts = np.concatenate(group)
        lo, hi = pts.min(0), pts.max(0)
        center = (lo + hi)*.5
        delta = center[::2] - p[:-1, ::2]
        w = ((v*delta).sum(1) / np.maximum(1e-9, (v*v).sum(1))).clip(0,1)
        j = np.argmin(np.linalg.norm(delta - v*w[:, None], axis=1))
        along = u[j] + w[j]*(u[j+1] - u[j])
        normal = v[j] / (u[j+1] - u[j])
        side = normal[0]*delta[j, 1] - normal[1]*delta[j, 0]
        alt = np.interp(along, u, p[:,1])
        rim = rims[round(along), int(side > 0)]
        if (rim-.45 <= abs(side) <= rim+8 and abs(lo[1]-alt) <= 7 and .01 <= along < u[-1]-.01):
            rows.add((round(along*8), round(side*256), round((hi[1]-alt)*64)))
    return sorted(rows)


def sections(triangles, points, tangent):
    """Yield metre, face and the endpoints projected onto the cut plane."""
    tree = cKDTree(points)
    for start in range(0, len(triangles), 384):
        chunk = triangles[start:start+384]
        centre = chunk.mean(1)
        radius = np.linalg.norm(chunk-centre[:, None], axis=2).max(1)
        groups = tree.query_ball_point(centre, radius+19)
        rows = np.repeat(np.arange(len(groups))+start, list(map(len, groups)))
        if not len(rows):
            continue
        m = np.concatenate(groups).astype(int)
        tri = triangles[rows] - points[m, None, :]
        dx, dz = tangent[m].T
        q = tri[:, :, 0]*dx[:, None] + tri[:, :, 2]*dz[:, None]
        use = (q.min(1) <= 0) & (q.max(1) >= 0)
        if not use.any():
            continue
        q, tri, m, rows = q[use], tri[use], m[use], rows[use]
        dx, dz = tangent[m].T
        side = tri[:, :, 2]*dx[:, None] - tri[:, :, 0]*dz[:, None]
        yi = tri[:, :, 1]
        ends = []
        for a,b in ((0,1), (1,2), (2,0)):
            den = q[:, a] - q[:, b]
            ok = (abs(den) > 1e-8) & (q[:, a]*q[:, b] <= 0)
            fraction = q[:, a]/np.where(ok, den, 1)
            x = side[:, a] + (side[:, b]-side[:, a])*fraction
            y = yi[:, a] + (yi[:, b]-yi[:, a])*fraction
            ends.append(np.where(ok[:, None], np.c_[x,y], np.nan))
        pts = np.stack(ends, axis=1)
        valid = np.isfinite(pts[:, :, 0])
        index = np.arange(len(rows))
        yield m, rows, pts[index, valid.argmax(1)], pts[index, 2-valid[:, ::-1].argmax(1)]


def trace(mesh, p, u, rims):
    tri, rock, fence = mesh
    n = len(rims)
    points = np.stack([np.interp(np.arange(n), u, col) for col in p.T], 1)
    tangent = np.gradient(points[:, ::2], axis=0)
    tangent /= np.maximum(1.e-6, np.linalg.norm(tangent, axis=1)[:, None])
    heights = np.zeros((n, 2, 2))
    bottom = np.full((n, 2), np.inf)
    top = np.zeros((n, 2))
    for m, rows, a, b in sections(tri, points, tangent):
        for col, sign in enumerate((-1, 1)):
            rim = rims[m, col]
            x0, x1 = a[:, 0]*sign - rim, b[:, 0]*sign - rim
            d = x1 - x0
            same = abs(d) < 1e-6
            den = np.where(same, 1, d)
            left = np.where(same, 0, (-.25 - x0)/den).clip(0, 1)
            for k, far in enumerate((5., 8.)):
                mask = (np.minimum(x0, x1)<=far) & (np.maximum(x0, x1)>=-.25)
                if not k:
                    mask &= rock[rows]
                if not mask.any():
                    continue
                right = np.where(same, 1, (far - x0)/den).clip(0, 1)
                dy = b[:, 1] - a[:, 1]
                y = a[:, 1] + np.maximum(dy*left, dy*right)
                mask &= (y>0) & (y<=11) & (np.minimum(a[:, 1], b[:, 1])>-4)
                # Chain-link fencing has its own transparent layer and must
                # not raise the opaque roadside wall or the ground profile.
                if not k:
                    wire = mask & fence[rows]
                    low = a[:, 1] + np.minimum(dy*left, dy*right)
                    np.minimum.at(bottom[:, col], m[wire], low[wire])
                    np.maximum.at(top[:, col], m[wire], y[wire])
                selected = mask & ~fence[rows]
                np.maximum.at(heights[:, col, k], m[selected], y[selected])
    smoothed = gaussian_filter1d(heights[::2], .53, axis=0, mode='nearest')
    bank = np.pad(np.rint(smoothed*16).astype('u1'), ((0,3),(0,0),(0,0)), mode='edge')
    wire = np.zeros((n+48, 2), 'u1')
    for m, col in np.argwhere(top>0):
        wire[m, col] = round(64*round(float(top[m, col]-bottom[m, col]), 4))
    return bank, wire


def bake(host, output, routes):
    banks = bytearray()
    offsets = []
    poles = {}
    wires = {}
    for i, pair in enumerate(zip(routes[::2], routes[1::2])):
        mesh, stems = collect(host, pair[0]['scene'], i)
        for route in pair:
            rid = route['id']
            p, u, _ = path(host, route)
            key = rid if rid < 16 else rid-10
            rims = np.fromfile(output/f'build/space43/path{key}p2.bin', '<i2').reshape(-1,2)/4096
            if len(rims) != route['gates'][-1]+2:
                raise ValueError('Route and road widths disagree')
            bank, wire = trace(mesh, p, u, rims[:-1])
            offsets.append(len(banks))
            banks.extend(bank.tobytes())
            if i in FENCES:
                wires[rid] = wire
            if i == 6:
                poles[rid] = posts(p, u, rims, stems)
            print(f'Roadside {rid}: {np.count_nonzero(wire)} fence samples', flush=True)
    return bytes(banks), offsets, poles, wires
