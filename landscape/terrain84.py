"""Measure wall and slope heights and fence attachment points from Native meshes."""

import hashlib
import json
import re
from tempfile import TemporaryDirectory
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter1d, median_filter
from scipy.spatial import cKDTree

from reimagined.tracks.terrain import sections, islands, FENCES, WALLS, GROUND
from reimagined.tracks.native import chunks


def soften(y, stone=False, window=4):
    # Symmetric 16, 24 or 32 m window at 2 m stations. Each contiguous run is
    # independent, retaining the exact end and start of every opening.
    n = len(y)
    v = y.astype("i4")
    on = v > 0
    i = np.arange(n)
    left = np.maximum.accumulate(np.where(on, 0, i + 1))
    right = np.minimum.accumulate(np.where(on, n - 1, i - 1)[::-1])[::-1]
    s = v * 2
    radius = window
    for k in range(1, radius + 1):
        s += (
            v[np.minimum(i, np.maximum(left, i - k))] + v[np.maximum(i, np.minimum(right, i + k))]
        ) * (1 if k == radius else 2)
    out = (s + radius * 2) // (radius * 4)
    # Preserve a low foot on both sides of an opening. Cap near-end rise
    # by an envelope from the first two-metre section, only on a real edge.
    for j in range(1, 15):
        for d in (-1, 1):
            k = i + j * d
            t = np.clip(k, 0, n - 1)
            cap = v[t] + j * ((26 if window == 6 else 34) if stone else 20)
            out = np.where((k >= 0) & (k < n) & (v[t] == 0), np.minimum(out, cap), out)
    out = np.where(on, np.maximum(out, 1), 0)
    assert np.array_equal(out > 0, on)
    return out


def sample(mesh, pos, tan, rims):
    tri, wall, fence = mesh
    heights = np.zeros((*rims.shape, 2))
    lo = np.full(rims.shape, np.inf)
    hi = np.full(rims.shape, -np.inf)
    offset = np.full(rims.shape, np.inf)
    for m, rows, a, b in sections(tri, pos, tan):
        for col, sign in enumerate((-1, 1)):
            x0, x1 = a[:, 0] * sign - rims[m, col], b[:, 0] * sign - rims[m, col]
            y0, y1 = a[:, 1], b[:, 1]
            dx = x1 - x0
            dy = y1 - y0
            same = abs(dx) < 1.0e-6
            den = np.where(same, 1, dx)
            start = np.where(same, 0, (-0.25 - x0) / den).clip(0, 1)
            for k, far in enumerate((5.0, 8.0)):
                mask = (np.minimum(x0, x1) <= far) & (np.maximum(x0, x1) >= -0.25)
                if k == 0:
                    mask &= wall[rows]
                end = np.where(same, 1, (far - x0) / den).clip(0, 1)
                top = y0 + np.maximum(dy * start, dy * end)
                mask &= (top > 0) & (top <= 11) & (np.minimum(y0, y1) > -4)
                # The physical Akagi end at 927 m is 5.288 m from the
                # edge. Use the full eight-metre survey for the mesh.
                if k:
                    wire = mask & fence[rows]
                    if wire.any():
                        low = y0 + np.minimum(dy * start, dy * end)
                        np.minimum.at(lo[:, col], m[wire], low[wire])
                        np.maximum.at(hi[:, col], m[wire], top[wire])
                        np.minimum.at(offset[:, col], m[wire], np.where(y0 <= y1, x0, x1)[wire])
                use = mask & ~fence[rows]
                np.maximum.at(heights[:, col, k], m[use], top[use])
    wire = np.zeros((*rims.shape, 3), "<f4")
    on = hi > lo
    wire[on] = np.stack([(hi[on] - lo[on]), lo[on], offset[on]], 1)
    return heights, wire


def profiles(height, wire, haswire):
    # One pair per 2 metres, left then right, each height unsigned Q4.
    out = np.zeros_like(height[::2], dtype=np.uint8)
    for col in range(2):
        base = wire[:, col, 1]
        on = wire[:, col, 0] > 0
        wall, slope = height[:, col].T.copy()
        wall[on] = base[on]
        # Filter continuous opaque profiles, independent of the wire mask.
        pairs = np.stack([wall, np.maximum(slope, wall)], 1)
        v = median_filter(pairs[::2], size=(3, 1), mode="nearest")
        walls, banks = (
            np.rint(16 * gaussian_filter1d(v, 0.53, axis=0, mode="nearest")).astype(int).T
        )
        w = soften(soften(walls, True, 6), True, 6) if haswire else soften(walls, True, 4)
        b = soften(soften(banks), window=6 if haswire else 8)
        if on.any():
            # Pin measured footings after smoothing. Limit adjacent overshoot
            # symmetrically while leaving all surveyed gaps unfilled.
            anchor = np.rint(16 * base[::2]).astype(int).clip(0, 255)
            sel = on[::2]
            t = np.arange(len(w)) * 12
            cap = np.where(sel, anchor, 255)
            cap = np.minimum.accumulate(cap - t) + t
            cap = np.minimum.accumulate((cap + t)[::-1])[::-1] - t
            # Keep a continuous approach to tall footings without growing
            # either a fence or a stone through an actual opening.
            floor = np.where(sel, anchor, 0)
            floor = np.maximum.accumulate(floor + t) - t
            floor = np.maximum.accumulate((floor - t)[::-1])[::-1] + t
            ramp = np.maximum(np.minimum(w, cap), np.minimum(floor, cap))
            # If a high anchor has less room than its preferred ramp,
            # interpolate only to the next endpoint, preserving zeros.
            fixed = sel | (w == 0)
            edge = np.flatnonzero(fixed)
            value = np.where(sel, anchor, 0)
            left = np.maximum.accumulate(np.where(fixed, np.arange(len(w)), -len(w)))
            right = np.minimum.accumulate(np.where(fixed, np.arange(len(w)), 2 * len(w))[::-1])[
                ::-1
            ]
            span = right - left
            short = (span <= 12) & (span > 0)
            interp = np.rint(np.interp(np.arange(len(w)), edge, value[edge])).astype(int)
            near = sel[left.clip(min=0)] | sel[right.clip(max=len(w) - 1)]
            ramp = np.where(short & near, interp, ramp)
            w = np.where(fixed, value, ramp)
        out[:, col, 0] = w
        out[:, col, 1] = np.maximum(b, w)
    return np.pad(out, ((0, 3), (0, 0), (0, 0)), mode="edge").tobytes()


def survey(native, stage, out):
    codes = "k_ez s_nm h_hd k_df s_vh s_uh n_sy k_tu k_df".split()
    build = stage / "build"
    rules = (
        (native / "src/original_race_rules_data.inc")
        .read_text()
        .split("raceRows{{")[1]
        .split("}};")[0]
    )
    rules = np.array(list(map(int, re.findall(r"-?\d+", rules)))).reshape(27, 18)
    offsets = list(map(int, re.findall(r"\d+", (build / "world/fine.h").read_text().split("{")[1])))
    orig = (stage / "wall61/banks.dat").read_bytes()
    assert len(offsets) == 18
    offsets.append(len(orig))

    def route(i, rev):
        start, count = rules[i * 3 + rev, :2]
        raw = (native / f"data/courses/{codes[i]}_path.bin").read_bytes()
        center = np.frombuffer(raw, "<f4", offset=8).reshape(-1, 3).astype(float)
        if rev:
            center = center[::-1]
        ids = np.arange(start, start + count + 1)
        if count > len(center) - 1:
            ids %= len(center) - 1
        pts = center[ids]
        u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts[:, ::2], axis=0), axis=1))]
        rid = 2 * i + rev
        key = rid if i < 8 else rid - 10
        rims = np.fromfile(build / f"space43/path{key}p2.bin", "<i2").reshape(-1, 2)[:-1] / 4096
        assert len(rims) == round(u[-1]) + 1
        pos = np.stack([np.interp(np.arange(len(rims)), u, v) for v in pts.T], 1)
        tan = np.gradient(pos[:, ::2], axis=0)
        tan /= np.linalg.norm(tan, axis=1)[:, None]
        return pos, tan, rims

    def surfaces(i):
        code = codes[i] if i != 8 else "k_df3"
        stem = "data/original_models/courses/" + code + "/"
        scene = json.loads((native / (stem + "day_forward_capture.json")).read_bytes())
        # The unswitched model bank contains alternative LODs for the same mesh.
        # Select just the high resolution course components of that day scene.
        visible = {s["chunk"] for row in scene["assemblies"] for s in row}
        # Akagi and Tsuchisaka use 0..29 for near sections, 30..59 for
        # alternate low detail in the distance. Irohazaka's coarse road
        # components are 87..115. Keep independent background sections.
        if i in (2, 7):
            visible -= set(range(30, 60))
        if i == 5:
            visible -= set(range(87, 116))
        # Myogi 18 and 87 are banks *behind* the supports, not the wire footing.
        # Include the additional supports even at sites without wire above them.
        walls = set(WALLS[i]) - {FENCES.get(i)}
        ground = set(GROUND[i])
        if i == 0:
            walls = {112, 113, 114, 115, 116, 117}
            ground |= {18, 87}
        if i == 2:
            walls = {113, 114, 116, 120, 121}
            ground |= {101, 102, 103, 115}
        batches = []
        for j, chunk in enumerate(chunks(native / (stem + "banks/" + code[2:] + "_pol.idasmesh"))):
            if j not in visible:
                continue
            for mat, v, f in chunk:
                if mat not in walls | ground | {FENCES.get(i)}:
                    continue
                if (i, mat) in ((1, 104), (5, 146), (6, 5)):
                    keep = np.ones(len(f), bool)
                    for sub, h, w in islands(v, f):
                        if (
                            i == 6
                            and 10.7 < h < 10.9
                            and w < 0.60
                            and 2 <= len(sub) <= 12
                            or i == 1
                            and len(sub) in (6, 7, 9)
                            and w < 3.6
                            or i == 5
                            and len(sub) in (3, 7, 12, 18, 25)
                            and w < 4.5
                        ):
                            keep[sub] = False
                    f = f[keep]
                tri = v[f].astype(float)
                a, b, c = tri.transpose(1, 0, 2)
                norm = np.cross(b - a, c - a)
                length = np.linalg.norm(norm, axis=1)
                keep = length > 0.035
                steep = (mat in walls) & (abs(norm[:, 1]) < 0.86 * length)
                if keep.any():
                    batches.append(
                        (tri[keep], steep[keep], np.full(keep.sum(), mat == FENCES.get(i)))
                    )
        return tuple(np.concatenate(a) for a in zip(*batches))

    blobs, arrays, report = {}, {}, {}
    for i in (0, 2, 1, 3, 4, 5, 6, 7, 8):
        mesh = surfaces(i)
        for rev in range(2):
            rid = i * 2 + rev
            height, wire = sample(mesh, *route(i, rev))
            bank = profiles(height, wire, i in FENCES)
            assert len(bank) == offsets[rid + 1] - offsets[rid]
            blobs[rid] = bank
            summary = dict(metres=len(wire) - 1, offset=offsets[rid], faces=len(mesh[0]))
            if i in FENCES:
                arrays[f"r{rid}"] = wire
                mask = wire[..., 0] > 0
                text = (
                    (build / "mesh62.h")
                    .read_text()
                    .split(f"wire{rid}_62[]")[1]
                    .split("{")[1]
                    .split("}")[0]
                )
                prior = (
                    np.fromstring(text, dtype="<u2", sep=",").view("u1").reshape(-1, 2)[: len(wire)]
                    > 0
                )
                summary.update(
                    samples=mask.sum(0).tolist(),
                    added=int((mask & ~prior).sum()),
                    removed=int((~mask & prior).sum()),
                    minimum=wire[mask].min(axis=0).tolist(),
                    maximum=wire[mask].max(axis=0).tolist(),
                )
            report[rid] = summary
            print(rid, summary, flush=True)
        if i == 2:
            np.savez_compressed(out / "wire.npz", **arrays)
    assert np.all(arrays["r0"][2127:2178, 0, 0] == 1.0)
    assert np.all(arrays["r0"][2178:2205, 0] == 0)
    for key, wire in arrays.items():
        rid = int(key[1:])
        active = wire[::2, :, 0] > 0
        table = np.frombuffer(blobs[rid], "u1").reshape(-1, 2, 2)[:-3]
        err = np.abs(table[..., 0] / 16 - wire[::2, :, 1])
        assert np.all(err[active] <= 1 / 32 + 1.0e-6)
        assert np.all(wire >= 0) and np.isfinite(wire).all()
        report[rid]["max_base_error_m"] = float(err[active].max())
        report[rid]["anchors_2m"] = int(active.sum())
    data = b"".join(blobs[i] for i in range(18))
    print("banks", len(data), hashlib.sha256(data).hexdigest())
    (out / "banks.dat").write_bytes(data)
    (out / "report.json").write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")

    with np.load(out / "wire.npz") as m:
        for i in (0, 2):
            tri, _, fence = surfaces(i)
            t = tri[fence]
            # One world marker per vertical mesh seam. Duplicate vertices
            # in coincident chunks must not generate multiple posts.
            ed = t[:, [0, 1, 2]]
            diff = t[:, [1, 2, 0]] - ed
            vertical = (abs(diff[:, :, 1]) > 0.4) & (
                np.linalg.norm(diff[:, :, [0, 2]], axis=2) < 0.20
            )
            verts = np.unique((ed + diff * 0.5)[vertical], axis=0)
            for rev in range(2):
                rid = i * 2 + rev
                raw = m[f"r{rid}"]
                p, tan, rim = route(i, rev)
                dist, j = cKDTree(p[:, ::2]).query(verts[:, ::2])
                delta = verts[:, ::2] - p[j, ::2]
                st = j + np.sum(delta * tan[j], axis=1)
                q = (delta[:, 1] * tan[j, 0] - delta[:, 0] * tan[j, 1] > 0).astype(int)
                found = []
                for x, s, h in zip(st, q, verts[:, 1]):
                    a = np.arange(max(int(x) - 3, 0), min(int(x) + 4, len(p)))
                    active = a[raw[a, s, 0] > 0]
                    if not len(active):
                        continue
                    k = active[np.argmin(abs(active - x))]
                    if abs(k - x) > 2.5 or abs(h - p[k, 1] - raw[k, s, 1] - 0.5 * raw[k, s, 0]) > 2:
                        continue
                    # Pull a terminal post inside the measured half-open run.
                    point = int(
                        round(
                            4
                            * np.clip(
                                x, k + 0.25 if k == 0 or raw[k - 1, s, 0] == 0 else k - 1, k + 0.75
                            )
                        )
                    )
                    if 4 * len(p) > point > 0:
                        found.append(point)
                a = sorted(set(found))
                assert len(a) > 60
                print(
                    "joints",
                    rid,
                    len(verts),
                    len(a),
                    [k / 4 for k in a if 2100 * 4 <= k < 2180 * 4],
                )
                (out / f"posts{rid}.json").write_text(json.dumps(a) + "\n")


def pack(mesh, old):
    pieces = []

    def tab(name, a):
        pieces.append("static const u16 " + name + "[] __attribute__((aligned(4)))={\n")
        for i in range(0, len(a), 24):
            pieces.append(",".join(map(str, a[i : i + 24])) + ",\n")
        pieces.append("};\n")

    with np.load(mesh / "wire.npz", allow_pickle=False) as survey:
        for key in ["r0", "r1", "r4", "r5"]:
            raw = survey[key]
            n = len(raw)
            on = raw[:, :, 0] > 0
            assert not on.all(1).any()
            # Route-side changes are farther apart than a full look-ahead.
            # A signed offset in each 8 m directory entry selects the side.
            row = raw.sum(1)
            pos = np.flatnonzero(on.any(1))
            runs = np.flatnonzero(np.diff(on.any(1).astype(int), prepend=0, append=0))
            assert min(np.diff(runs)[::2]) >= 9
            # Fill offsets at the immediate neighbours of the first and last
            # stations only. The height field alone controls existence.
            x = np.arange(n + 88)
            j = np.searchsorted(pos, x)
            l = pos[np.maximum(0, j - 1)]
            r = pos[np.minimum(len(pos) - 1, j)]
            k = np.where(x - l < r - x, l, r)
            w = np.clip(np.minimum(x - l, r - x), 0, 10) / 10
            w[x < pos[0]] = np.clip(pos[0] - x[x < pos[0]], 0, 10) / 10
            w[x > pos[-1]] = np.clip(x[x > pos[-1]] - pos[-1], 0, 10) / 10
            dx = np.rint(32 * (row[k, 2] * (1 - w) + 1.5 * w)).astype(int)
            assert dx.min() >= 0 and dx.max() <= 255
            h = np.rint(32 * np.pad(row[:, 0], (0, 88))).astype(int)
            assert h.max() <= 127 and np.array_equal(h[:n] > 0, on.any(1))
            solid = (
                np.convolve((h > 0).astype(int), np.ones(9, dtype=int), mode="full")[8 : len(h) + 8]
                == 9
            )
            samples = (dx << 8) | (solid.astype(int) << 7) | h
            slots = []
            values = [0]
            end = 0
            for m in range(0, n, 8):
                active = on[m : m + 88].any(0)
                assert active.sum() <= 1
                if not active.any():
                    slots.append(0)
                    continue
                start = max(m, end)
                idx = len(values) - (start - m)
                values.extend(samples[start : m + 88].tolist())
                end = m + 88
                slots.append(idx | (32768 if active[1] else 0))
            assert len(values) < 32768
            for m in range(n):
                slot = slots[m >> 3]
                p = (slot & 32767) + (m & 7)
                if slot:
                    if m % 8 == 0 or m == n - 1:
                        assert np.array_equal(samples[m : m + 81], values[p : p + 81])
                else:
                    assert not on[m : m + 81].any()
            tab("wire" + key[1] + "_62", values)
            tab("near" + key[1] + "_62", slots)
            print(key, len(pos), "stations", len(runs) // 2, "runs", len(values), "entries")
    return "".join(pieces) + old[old.index("static const u16 meshEnd9") :]


def table(name, t, a):
    return (
        "static const "
        + t
        + " "
        + name
        + "[] __attribute__((aligned(4)))={\n"
        + "".join(",".join(map(str, a[i : i + 16])) + ",\n" for i in range(0, len(a), 16))
        + "};\n"
    )


def pixels(slope, L, R):
    end = max(0, slope)
    rows = [0] * (end - min(-L, slope - R))
    for x in range(8):
        base = (slope * (2 * x + 1) + 8) // 16
        roof = -L + ((slope + L - R) * (2 * x + 1) + 8) // 16
        height = base - roof
        assert height >= 1
        for y in range(height):
            # Both weave frequencies tile at every angular boundary.
            pitch = 4 if height >= 7 else 2
            color = 0
            if (x + y) % pitch == 0 or (x - y) % pitch == 0:
                color = 12 if (x + y) & 2 else 11
            if height >= 6 and y == (height * 5 + 4) // 8:
                color = 14
            if y == 0:
                color = 15 if height >= 4 else 14
            rows[len(rows) + roof + y - end] |= color << (x * 4)
    return rows


def panels(stage, mesh):
    f = stage / "build/mesh62.h"
    t = f.read_text()
    t = t[: t.index("static const u16 meshEnd9")]
    for rid in [0, 1, 4, 5]:
        posts = json.loads((mesh / f"posts{rid}.json").read_text())
        t += table("pins" + str(rid) + "_17", "u16", [0] + posts + [65535])
    ink = []
    ends = []
    cache = {}
    for slope in range(-5, 6):
        for L in range(1, 13):
            for R in range(1, 13):
                v = tuple(pixels(slope, L, R))
                if v not in cache:
                    ink.extend(v)
                    cache[v] = len(ink)
                ends.append(cache[v])
    assert len(ink) < 65536
    t += table("ink17", "u32", ink) + table("ends17", "u16", ends)
    # Raised coping follows precisely the opaque material boundary.
    lip = []
    for s in range(-5, 6):
        for y in range(6):
            lip.append(
                sum(1 << (x * 4) for x in range(8) if (s * (2 * x + 1) + 8) // 16 - min(0, s) == y)
            )
    t += table("lip17", "u32", lip) + table(
        "step17", "u16", [0] + [min(65535, round(65536 / x)) for x in range(1, 1024)]
    )
    f.write_text(t)
    print("trapezoid ink bytes", 4 * len(ink), "templates", len(cache))
    return hashlib.sha256(f.read_bytes()).hexdigest()


def install(stage, native):
    # Only the staged, verified files may be changed.
    dst = stage / "wall61/banks.dat"
    header = stage / "build/mesh62.h"
    if dst.is_symlink() or header.is_symlink():
        raise ValueError("Expected regular staged terrain files")
    with TemporaryDirectory(prefix=".banks-", dir=stage) as folder:
        mesh = Path(folder)
        survey(native, stage, mesh)
        banks = (mesh / "banks.dat").read_bytes()
        digest = hashlib.sha256(banks).hexdigest()
        if digest != "0ccb8877b16fc578f73545af8f110f98733082587b7fe7fe9616705aa5874661":
            raise ValueError("Unexpected road profile")
        dst.write_bytes(banks)
        header.write_text(pack(mesh, header.read_text()))
        if (
            panels(stage, mesh)
            != "0a024c7e377679650df9b3576c1dba29a5439901c0fc88f5a9d51e60d75a5035"
        ):
            raise ValueError("Unexpected fence geometry")
        return digest
