"""Decode the GD course geometry needed for collision and roadside rails."""
import struct
import zlib

import numpy as np
from scipy.ndimage import binary_closing
from scipy.spatial import cKDTree


def unpack(path):
    if path.stat().st_size > 32 << 20:
        raise ValueError(f"Source exceeds the course bank limit: {path}")
    src = path.read_bytes()
    if len(src) < 32 or src[:5] != b"NMZIP":
        raise ValueError(f"Expected NMZIP: {path}")
    size = struct.unpack_from("<I", src, 28)[0]
    if not 0 < size <= 32 << 20:
        raise ValueError(f"Bad unpacked size: {path}")
    decoder = zlib.decompressobj()
    data = decoder.decompress(src[32:], size+1)
    if len(data) != size or not decoder.eof:
        raise ValueError(f"Incomplete NMZIP: {path}")
    return data


def batches(folder, code, materials):
    """Walk ELAN objects and assemble the selected faces from strips and fans."""
    strides = {2: 16, 10: 24, 14: 40, 66: 24, 74: 32, 266: 40}
    folder = folder / "model" / "course" / code
    tables = sorted(folder.glob(f"{code[2:]}_pol*.tbl"))
    if len(tables) not in (1, 3):
        raise ValueError(f"Unexpected polygon bank count: {folder}")
    for table in tables:
        data = unpack(table.with_suffix(".bin.nz"))
        if not 0 < table.stat().st_size <= 65536 or table.stat().st_size % 4:
            raise ValueError(f"Invalid table size: {table}")
        offsets = np.fromfile(table, "<u4").tolist() + [len(data)]
        if offsets[0] or offsets != sorted(set(offsets)):
            raise ValueError(f"Invalid table offsets: {table}")
        for start, end in zip(offsets, offsets[1:]):
            if end-start == 8 and data[start:end] == bytes.fromhex("ffffffff03000000"):
                continue
            if (end - start < 96 or struct.unpack_from("<I", data, start)[0] != 256
                or struct.unpack_from("<I", data, start+24)[0] != end-start):
                raise ValueError(f"Invalid chunk at {start} in {table}")
            pos = start+96
            material = None
            while pos < end:
                if pos+32 > end:
                    raise ValueError(f"Short command at {pos} in {table}")
                command, flags, count = struct.unpack_from("<I20xII", data, pos)
                tag = (command >> 8) & 15 if command & 0x8000000 else -1
                if tag == 5 and pos+64 <= end:
                    material = struct.unpack_from("<I", data, pos+36)[0]
                    pos += 64
                    continue
                if tag != 7 or material is None or flags not in strides:
                    raise ValueError(f"Unsupported command at {pos} in {table}")
                stride = strides[flags]
                start = pos+32
                pos = start + count*stride
                if pos > end:
                    raise ValueError(f"Truncated vertices in {table}")
                if material not in materials or count < 3:
                    continue
                vertices = np.ndarray((count, 3), "<f4", data, start+4, (stride, 4))
                tags = np.ndarray((count,), "<u4", data, start, (stride,))
                if not np.isfinite(vertices).all():
                    raise ValueError(f"Invalid vertices in {table}")
                first = 0
                indices = []
                for i, tag in enumerate(tags.tolist()):
                    if i-first >= 2:
                        # Winding does not affect the projected min/max station.
                        indices.append((first if tag >> 29 & 3 == 2 else i-2, i-1, i))
                    if tag >> 31:
                        first = i+1
                if indices:
                    yield vertices[np.asarray(indices)]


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
    raw = unpack(folder / "binary" / f"{code}_colli{suffix}.bin.nz")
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
