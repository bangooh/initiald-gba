"""Read Native's version 1 course meshes, textures and scene placements."""
import struct

import numpy as np


def chunks(file):
    src = file.read_bytes()
    label, version, count = struct.unpack_from('<8sII', src)
    if label != b'IDAS3M1\0' or version != 1 or not 0 < count <= 65536:
        raise ValueError(f'Invalid Native model header in {file}')
    p = 16
    for _ in range(count):
        batches = []
        n = struct.unpack_from('<I', src, p+12)[0]
        p += 112
        for _ in range(n):
            header = struct.unpack_from('<28I', src, p)
            p += 112
            nv, ni, size = header[1:4]
            end = p + nv*44 + ni*4 + size
            if end > len(src) or ni % 3:
                raise ValueError(f'Invalid mesh extent in {file}')
            if ni:
                v = np.frombuffer(src, '<f4', nv*11, p).reshape(nv, 11)[:, 1:4]
                f = np.frombuffer(src, '<u4', ni, p+44*nv).reshape(-1, 3)
                if f.max() >= nv or not np.isfinite(v).all():
                    raise ValueError(f'Invalid mesh triangles in {file}')
                batches.append((header[21], v, f))
            p = end
        yield batches
    if p != len(src):
        raise ValueError(f'Trailing mesh data in {file}')


def models(host, code):
    folder = host/'data/original_models/courses'/code/'banks'
    for chunk in chunks(folder/(code[2:]+'_pol.idasmesh')):
        yield from chunk


def textures(file):
    data = file.read_bytes()
    magic, version, n = struct.unpack_from('<8sII', data)
    if magic != b'IDAS3T1\0' or version != 1 or not 0 < n <= 4096:
        raise ValueError(f'Invalid Native texture header in {file}')
    p = 16
    out = {}
    for _ in range(n):
        k, w, h, size = struct.unpack_from('<4I', data, p)
        p += 16
        if k in out or size != 4*w*h or not 0 < max(w, h) <= 4096 or not min(w, h):
            raise ValueError(f'Invalid texture dimensions or duplicate slot in {file}')
        out[k] = np.frombuffer(data, 'u1', size, p).reshape(h, w, 4)
        p += size
    if p != len(data):
        raise ValueError(f'Trailing texture data in {file}')
    return out


def course_textures(host, code, bank=None):
    folder = host/'data/original_assets/courses'/code
    return textures(folder/(bank or (code[2:]+'_tex'))/'textures.idastex')


def owners(host, code, rev):
    """Native stores fixed trees and camera-facing spectators per direction."""
    name = 'scene_day_' + ('reverse' if rev else 'forward')
    path = host/'data/original_models/courses'/code/name
    out = []
    with path.with_suffix('.idasobjects').open('rb') as f:
        magic, version, _, groups, _, _ = struct.unpack('<8s5I', f.read(28))
        if magic != b'ID3OBJ1\0' or version != 1:
            raise ValueError(f'Invalid scene objects in {path}')
        for _ in range(groups):
            n, = struct.unpack('<100xI', f.read(104))
            for _ in range(n):
                k, x, y, z, scale = struct.unpack('<I3f8xf16x', f.read(44))
                out.append(([x,y,z], 8 if k%3 != 1 else 1, min(11, max(5, 7.6*scale))))
    seen = set()
    with path.with_suffix('.idasbillboards').open('rb') as f:
        magic, version, _, groups, _ = struct.unpack('<8s4I', f.read(24))
        if magic != b'ID3BLB1\0' or version != 1:
            raise ValueError(f'Invalid scene billboards in {path}')
        for _ in range(groups):
            n, = struct.unpack('<I', f.read(4))
            for _ in range(n):
                k, x, y, z = struct.unpack('<4xI3f', f.read(20))
                if (x,y,z) not in seen:
                    seen.add((x,y,z))
                    out.append(([x,y,z], 7 if k%2 else 11, 1.77))
    return out
