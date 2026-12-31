"""Refine verified conversion output in a temporary ARM link tree.

The PC and GD pipelines share the same cache format. Never edit that cache.
All offsets below are offsets within a single file, not cartridge addresses.
"""
import hashlib
import struct

import numpy as np
from scipy.ndimage import gaussian_filter
from .codec78 import compress, decompress
from . import shoulder82


def _word(data, pair, index):
    return struct.unpack_from('<I', data, 32 * pair + index * 4)[0]


def decode4(b):
    a = np.frombuffer(b, 'u1')
    return np.stack([a % 16, a // 16], 1).reshape(-1, 8, 8)

def encode4(a):
    b = a.astype('u1').reshape(-1, 2)
    return (b[:, 0] + 16 * b[:, 1]).tobytes()

def tile(a):
    return a.reshape(a.shape[0] // 8, 8, -1, 8).transpose(0, 2, 1, 3).reshape(-1, 8, 8)

def field(r, shape, scale):
    a = gaussian_filter(r.normal(size=shape), scale, mode='wrap')
    return a / a.std()

def forest(seed, w, h, primary):
    # Small ridges of cedar, maples and undergrowth. Use original dawn/night indices.
    r = np.random.default_rng(seed)
    shape = (h, w)
    a = 0.8 * field(r, shape, (2.2, 1.6)) + 0.42 * field(r, shape, (0.55, 0.65))
    z = (a > -0.91).astype(int) + (a > 1.42).astype(int)
    fir = [['  *  ', '  +  ', ' *+o ', '  +o ', ' *+oo', '*++o ', '  +o '],
        ['  *  ', '  +o ', ' *+  ', '  ++o', ' *++o', '++ooo', '  +o '],
        ['  *  ', ' *+  ', ' ++o ', '*++oo', ' ++oo', 'o+oo '],
        ['  *  ', ' *+  ', '  +o ', ' *+o ', ' ++oo', '   o ']]
    bush = [[' **+  ', ' *+++ ', '*++oo ', ' ++ooo', '  ooo '],
        [' *+   ', ' *+*+ ', '*++ooo', ' +ooo ', '  oo  '],
        ['   *+ ', ' *+++o', ' *++oo', '++oo  ', ' ooo  ']]
    for row in range(h // 7 + 1):
        offset = r.integers(0, 6)
        for col in range(w // 6):
            if r.random() < 0.24:
                continue
            px = col * 6 + offset + r.integers(-2, 3)
            py = row * 7 + r.integers(-2, 3)
            trees = fir if r.random() < (0.82 if seed % 3 else 0.57) else bush
            art = trees[r.integers(len(trees))]
            if r.random() < 0.24:
                art = [q[::-1] for q in art]
            shift = r.random() < 0.21
            for j, buf in enumerate(art):
                for k, c in enumerate(buf):
                    if c == ' ':
                        continue
                    idx = {'o': 0, '+': 1, '*': 2}[c]
                    if shift and idx != 1:
                        idx = 1
                    z[(py + j) % h, (px + k) % w] = idx
    return (7 if primary else 10) + z

def quarry(seed, w, h, soft):
    # Offset dark block joins, weathered top bevels and irregular mineral shading.
    r = np.random.default_rng(seed)
    shade = field(r, (h, w), (0.92, 1.3)) * 0.64 + field(r, (h, w), (0.18, 0.13)) * 0.18
    d = [0, 6, 13, 18, 25, 32, 38, 45, 51, 57, 64]
    for j, k in enumerate(d[:-1]):
        k1 = d[j + 1]
        rh = k1 - k
        line = shade[k:k1]
        edge = r.integers(0, w)
        for x in range(0, w, 12):
            xx = (edge + x + r.integers(-2, 2) + np.arange(rh) // 4) % w
            line[np.arange(rh), xx] -= 1.05
        line[0] -= r.uniform(0.45, 1.4, size=w)
        line[1] += r.uniform(0.35, 1.0, size=w)
    low = shade < -0.83 - soft
    high = shade > 0.78 + soft
    return 14 + high.astype(int) - low.astype(int)

def options(tiles, pool):
    # A dictionary of four-row strips keeps the GBA blocks within their original budgets.
    # Pick a farthest-first set. Match the two halves jointly, without using any pair twice.
    a = tiles.reshape(-1, 32)
    bank = [0]
    dist = ((a[:, None, :] - a[None, :, :]) ** 2).sum(axis=2)
    err = dist[:, 0].copy()
    for _ in range(pool - 1):
        k = np.argmax(err)
        bank.append(k)
        err = np.minimum(err, dist[:, k])
    d = dist[:, bank].reshape(-1, 2, pool)
    score = d[:, 0, :, None] + d[:, 1, None, :]
    best = score.reshape(-1, pool * pool)
    picks = []
    for q in best:
        k = np.argmin(q)
        picks.append([bank[k // pool], bank[k % pool]])
        best[:, k] = 1000000
    return a[np.array(picks)].reshape(-1, 8, 8)

def ridge(i, p):
    seed = 7800 + 731 * i
    z = forest(seed, 64, 16, True)
    y = forest(seed + 1, 64, 48, False)
    x = quarry(seed + 2, 64, 64, 0.15)
    return encode4(np.concatenate([tile(z), options(tile(y), p), options(tile(x), p + 3)]))

def asphalt(i, base, block, style):
    # The original lane tiles loop at an exact 30-tile period in 123 slots.
    # Keep shoulder and painted markings byte for byte. Retain material and vary grain.
    t = np.frombuffer(base, 'u1').copy().reshape(-1, 8, 8)
    start = max(34 - block * 64, 0)
    stop = min(157 - block * 64, 64)
    tones = [3, 80, 4, 81, 5, 82, 84, 6, 85, 7]
    if i == 8:
        tones = [4, 4, 4, 81, 81, 82, 6, 6, 6, 6]
    assert set(np.unique(t[start:stop])) <= set([3, 4, 5, 6, 7, 80, 81, 82, 84, 85])
    seed = 5600 + 131 * i
    for m in range(start, stop):
        j = block * 64 + m - 34
        r = np.random.default_rng(seed + j % 30)
        # Interlocked shallow hardpack, oriented in the direction of travel.
        a = field(r, (8, 8), (1.5, 0.84)) * 0.88 + field(r, (8, 8), (0.4, 0.3)) * 0.4
        a += r.uniform(-0.9, 0.9)
        r = np.random.default_rng(500 * seed + j)
        base0 = np.clip(np.rint(a + 4.45), 1, 8).astype(int)
        if style >= 1:
            base0 = np.choose(np.clip((base0 - 1) // 2, 0, 3), [2, 4, 5, 7])
        if style >= 3:
            base0 = np.choose(np.clip((base0 - 1) // 2, 0, 3), [2, 4, 5, 5])
        if style >= 5:
            base0 = np.where(base0 < 4, 4, base0)
        if style >= 7:
            base0 = np.where(base0 == 5, 6, 2)
        for k in range(6 if style <= 1 else 3 if style <= 4 else 2 if style < 7 else int(block != 2 or j % 7 == 0)):
            xx, yy = r.integers(0, 8, size=2)
            base0[yy, xx] = max(0, min(9, int(base0[yy, xx]) + r.choice([-2, 2])))
        t[m] = np.array(tones)[base0]
    return t.tobytes()

# Course pairs share the same terrain, including both times of day.
# Per-pair dictionary sizes and per-block pavement settings fit the original LZ windows.
STYLES = [(35,1,2,1),(25,0,1,0),(31,0,1,0),
          (49,0,1,1),(50,0,1,0),(48,0,1,0),
          (46,0,1,0),(34,0,1,0),(43,5,7,7)]


def terrain(data, mountain):
    """Replace one mountainside/wall bank or three road banks per course pair."""
    out = bytearray(data)
    for pair, styles in enumerate(STYLES):
        for slot in ((2,) if mountain else (0, 1, 2)):
            start = _word(data, pair, slot)
            stop = _word(data, pair, slot+1)
            if not 288 <= start < stop <= len(data):
                raise ValueError("Invalid tile block")
            if mountain:
                if start != _word(data, pair, 6):
                    raise ValueError("Expected shared ridge")
                pixels = ridge(pair, styles[0])
            else:
                pixels = asphalt(pair, decompress(data, start), slot, styles[1+slot])
            packed = compress(pixels)
            if len(packed) > stop-start or len(pixels)!=4096:
                raise ValueError("Tile block would overlap its neighbor")
            out[start:start+len(packed)] = packed
            if decompress(out, start) != pixels:
                raise ValueError("Could not verify tiles")
    return out


def label(data):
    """Stamp 0.8.3 on the cached 0.8.0 BGR555 footer."""
    image = np.frombuffer(data, '<u2').reshape(160, 240).copy()
    glyph = image[152:157, 24:27]
    if not np.array_equal(glyph, image[152:157, 12:15]):
        raise ValueError("Unexpected title digit")
    ink = glyph[0, 0]
    glyph[:] = 0
    glyph[::2, :] = ink
    glyph[1, 2] = ink
    glyph[3, 2] = ink
    return image.tobytes()


TRANSFORMS = {
    'titleV3Frame': label,
    'world_back': lambda data: terrain(data, True),
    'tourRoads': lambda data: terrain(data, False),
}


def finish(work, rows):
    scenery = shoulder82.read_sections(work)
    for row in rows:
        symbol = row['symbol']
        if symbol not in TRANSFORMS and symbol not in scenery:
            continue
        path = work / row['path']
        raw = path.read_bytes()
        if hashlib.sha256(raw).hexdigest() != row['sha256']:
            raise ValueError('Unverified data for ' + symbol)
        body = scenery[symbol] if symbol in scenery else TRANSFORMS[symbol](raw)
        if len(body) != len(raw) or hashlib.sha256(body).hexdigest() != LINKED[symbol]:
            raise ValueError('Unexpected conversion result for ' + symbol)
        path.write_bytes(body)


LINKED = {
    **shoulder82.LINKED,
    "titleV3Frame": "acc05609bc51da243d782b0173e925af70662a56c8f63b66f53558d21f64c1cd",
    "tourRoads": "289950f8e92c4ca96709524c187a0b9439ee2a5a412ec2b92ebb771637829c20",
    "world_back": "db35bb7df18dce33544a7d573a4b0afb14085b1093bf011dd4ddc6c027dc8fa7"
}
