"""Build course and direction specific silhouettes at four metre intervals."""
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import maximum_filter1d, gaussian_filter1d

from sky.contacts import path


def profile(host, r, mesh, roots, crowns):
    p, u, _ = path(host, r)
    m = r['gates'][-1]
    cloud = np.vstack([mesh, np.c_[crowns, np.ones(len(roots))], np.c_[roots, np.zeros(len(roots))]])
    # Keep terrain separate, even under a taller crown at the same position.
    key = np.rint(cloud[:, [0, 2, 3]]).astype(int)
    ix = np.lexsort((-cloud[:, 1], *key.T))
    cloud = cloud[ix[np.r_[True, np.any(np.diff(key[ix], axis=0), axis=1)]]]
    grid = np.arange(0, m + 8, 4)
    P = np.stack([np.interp(grid, u, col) for col in p.T], 1)
    vec = np.gradient(P[:, ::2], axis=0)
    vec[-1] = vec[-2]
    vec /= np.linalg.norm(vec, axis=1)[:, None]
    tree = cKDTree(cloud[:, :3])
    profiles = np.zeros((len(P), 32), 'f')
    for j,(pt,(dx, dz)) in enumerate(zip(P, vec)):
        q = cloud[tree.query_ball_point(pt, 230)]
        x, y, z = (q[:, :3] - pt).T
        depth = x * dx + z * dz
        side = z * dx - x * dz
        ok = (depth > 6) & (abs(side) < depth * 1.23) & (y > 1)
        v = depth[ok]
        col = (16 + side[ok] * 15 / v).astype(int).clip(0, 31)
        ht = 96 * (y[ok] - 1) / v
        leaf = q[ok, 3] > 0
        # Keep near crowns out of the skyline. Do not fade the actual OBJ
        # or the separate BG1 cut-bank profiles in response to this mask.
        t = np.clip((v - 26.0) / 26.0, 0, 1)
        h = ht * np.where(leaf, t * t * (3 - 2 * t), 1)
        np.maximum.at(profiles[j], col, h)
    # Smooth the distant outline over road distance, independent of video fps.
    profiles = maximum_filter1d(profiles, 3, axis=1)
    profiles = gaussian_filter1d(profiles.clip(0, 60), 1.65, axis=0, mode='nearest')
    profiles = gaussian_filter1d(profiles, 0.75, axis=1)
    return np.rint(profiles).astype('u1')
