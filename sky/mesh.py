"""Iterate GD triangle batches in object and source vertex order."""
import struct

import numpy as np
from course.mesh import unpack


def each(table):
    data = unpack(table.with_suffix('.bin.nz'))
    if not 0 < table.stat().st_size <= 65536 or table.stat().st_size % 4:
        raise ValueError('Malformed polygon table')
    offsets = np.fromfile(table, '<u4').tolist()+[len(data)]
    if offsets[0] or offsets != sorted(set(offsets)):
        raise ValueError('Invalid polygon offsets')
    strides = {2: 16, 10: 24, 14: 40, 66: 24, 74: 32, 266: 40}
    for start, end in zip(offsets, offsets[1:]):
        if end-start == 8 and data[start:end] == struct.pack('<II', 0xffffffff, 3):
            yield []
            continue
        if end-start < 96 or struct.unpack_from('<I20xI', data, start) != (256, end-start):
            raise ValueError('Unexpected mesh header')
        pos = start+96
        batches = []
        material = None
        while pos < end:
            if pos+32 > end:
                raise ValueError('Short mesh command')
            cmd, flags, count = struct.unpack_from('<I20xII', data, pos)
            tag = cmd >> 8 & 15 if cmd & 0x8000000 else -1
            if tag == 5 and pos+64 <= end:
                material = struct.unpack_from('<I', data, pos+36)[0]
                pos += 64
                continue
            if tag != 7 or material is None or flags not in strides:
                raise ValueError('Unsupported mesh command')
            stride = strides[flags]
            pos += 32
            if pos+count*stride > end:
                raise ValueError('Mesh extends past chunk boundary')
            vertices = np.ndarray((count, 3), '<f4', data, pos+4, (stride, 4))
            words = np.ndarray((count,), '<u4', data, pos, (stride,))
            pos += count*stride
            if not np.isfinite(vertices).all():
                raise ValueError('Bad vertex coordinates')
            first = 0
            tris = []
            for i, word in enumerate(words.tolist()):
                if i-first >= 2:
                    if word >> 29 & 3 == 2:
                        tris.append((first, i-1, i))
                    elif (i-first) % 2 == 0:
                        tris.append((i-2, i-1, i))
                    else:
                        tris.append((i-1, i-2, i))
                if word >> 31:
                    first = i+1
            if tris:
                batches.append((material, vertices, np.asarray(tris)))
        yield batches


def models(host, code):
    folder = host/'model/course'/code
    tables = sorted(folder.glob(code[2:]+'_pol*.tbl'))
    if len(tables) not in (1, 3):
        raise ValueError('Unexpected course bank count')
    for table in tables:
        for group in each(table):
            yield from group
