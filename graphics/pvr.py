"""Decode original menu texture banks and their authored polygon bounds."""
from functools import lru_cache
from pathlib import Path
import struct
import zlib

import numpy as np
from PIL import Image


def unpack(path: Path):
    data = path.read_bytes()
    if len(data) < 32 or not data.startswith(b'NMZIP'):
        raise ValueError(f'Not an NMZIP bank: {path.name}')
    size = int.from_bytes(data[28:32], 'little')
    if not 0 < size <= 16 * 1024**2:
        raise ValueError(f'Bad length in {path.name}')
    decoder = zlib.decompressobj()
    out = decoder.decompress(data[32:], size + 1)
    if not decoder.eof or len(out) != size:
        raise ValueError(f'Payload size mismatch: {path.name}')
    return out


@lru_cache(maxsize=16)
def axes(width, height):
    side = min(width, height)

    def bits(count):
        axis = np.arange(count, dtype=np.uint32)
        z = axis % side
        spread = np.zeros_like(z)
        for j in range(side.bit_length() - 1):
            spread |= ((z >> j) & 1) << (2 * j)
        return axis // side, spread

    bx, x = bits(width)
    by, y = bits(height)
    return bx * side**2 + x * 2, by * width * side + y


def expand(t, fmt):
    def five(x):
        v = x & 31
        return (v << 3) | (v >> 2)
    if fmt == 2:
        components = ((t >> k & 15) * 17 for k in (8, 4, 0, 12))
    elif fmt == 1:
        green = (t >> 5) & 63
        components = (five(t >> 11), green * 4 + (green >> 4), five(t), np.full_like(t, 255))
    elif fmt == 0:
        components = (five(t >> 10), five(t >> 5), five(t), (t >> 15) * 255)
    else:
        raise ValueError(f'Unsupported menu pixel format {fmt}')
    return np.stack(tuple(components), axis=-1).astype(np.uint8)


class Bank:
    def __init__(self, model, name):
        folder = model / name
        self.data = unpack(folder / (name + '_tex.bin.nz'))
        self.table = list(struct.iter_unpack('<HHB3xI4x', (folder / (name + '_tex.tbl')).read_bytes()))
        self.mesh = unpack(folder / (name + '_pol.bin.nz'))
        self.offsets = [i for i, in struct.iter_unpack('<I', (folder / (name + '_pol.tbl')).read_bytes())]

    def image(self, index):
        w, h, fmt, start = self.table[index]
        if not all(0 < n <= 1024 and not n & (n - 1) for n in (w, h)):
            raise ValueError('Invalid texture dimensions')
        x, y = axes(w, h)
        raw = np.frombuffer(self.data, '<u2', w*h, start)
        pixels = raw[y[::-1, None] + x[None, :]]
        return Image.fromarray(expand(pixels, fmt))

    def quad(self, chunk):
        base = self.offsets[chunk]
        u32 = lambda i: struct.unpack_from('<I', self.mesh, base + i)[0]
        if u32(188) != 4 or u32(184) not in (10, 74):
            raise ValueError(f'Unexpected polygon layout for chunk {chunk}')
        tex = self.image(u32(132))
        step = 32 if u32(184) == 74 else 24
        xyzuv = np.array([struct.unpack_from('<5f', self.mesh, base+196+step*i) for i in range(4)])
        size = tuple(round(100 * d) for d in np.ptp(xyzuv[:, :2], axis=0))
        w, h = np.rint(np.max(xyzuv[:, 3:] * (tex.width, -tex.height), axis=0)).astype(int)
        # The minicar at slot 15 intentionally samples one pixel below
        # the last row. Match the transparent edge of the original crop.
        top = round(-xyzuv[:, 4].max() * tex.height)
        if not (0 <= top <= 1 and 0 < w <= tex.width and top < h <= tex.height + top):
            raise ValueError('Invalid UV box')
        return tex.crop((0, top, w, h)), size
