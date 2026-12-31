"""Encode 64 x 32 bumper frames using paired palette rows and transparent runs."""
import numpy as np
import collections
from scipy.spatial import cKDTree

def header(key, arr, typ, cols=16):
    return f'static const {typ} {key}[{len(arr)}] __attribute__((aligned(4)))={{\n' + ''.join((','.join(map(str, arr[i:i + cols])) + ',\n' for i in range(0, len(arr), cols))) + '};\n'

def words(keys):
    conv = bytearray(range(256))
    conv[8:16] = bytes(range(48, 176, 16))
    conv[29] = 176
    conv[30] = 192
    conv[39] = 208
    return np.frombuffer(b''.join(keys).translate(bytes(conv)), '<u4')

def pack(a, palette, scratch):
    """Penalize changes to opacity, paint and emissive materials independently."""
    first, second, third = (138, 9728, 2048)
    pal = np.asarray(palette, float)
    N = 1855
    blocks = a.reshape(N, 4, 4, 2, 8, 2, 4).transpose(0, 1, 4, 2, 5, 3, 6).copy().reshape(N, -1, 8)
    allpairs = collections.Counter(map(bytes, blocks.reshape(-1, 8)))
    hist = collections.Counter(map(bytes, blocks.reshape(-1, 4)))
    rgb = np.concatenate([pal, pal[:, 0:1] * 0, pal[:, 0:1] * 0, pal[:, 0:1] * 0], 1)
    rgb[:, 3] = (np.arange(len(rgb)) == 0) * 10000
    rgb[8:16, 4] = 170
    rgb[[29, 30, 39], 5] = 330

    def fv(bb):
        return rgb[np.frombuffer(b''.join(bb), np.uint8)].reshape(len(bb), -1)
    short = [x for x, n in allpairs.most_common(first + 1) if any(x)]
    long = [x for x, n in allpairs.most_common(first + second + 1) if any(x)]
    raw = list(hist)
    small = [x for x, n in hist.most_common(third)]
    mask = lambda x: tuple((t > 0 for t in x))
    seen = {mask(x) for x in small}
    for x in raw:
        if mask(x) not in seen:
            small.append(x)
            seen.add(mask(x))
    assert len(small) <= third
    costs, ids = cKDTree(fv(small)).query(fv(raw), workers=3)
    remap = dict(zip(raw, ids))
    score = dict(zip(raw, costs ** 2))
    cand = [x for x in allpairs if any(x)]
    ll = sorted(cand, key=lambda x: allpairs[x] * (10000 + score[x[:4]] + score[x[4:]]), reverse=True)
    keep = set(short)
    long = short + [x for x in ll if x not in keep][:second]
    forced = set()
    for attempt in range(12):
        keep = set(short)
        long = short + [x for x in ll if x in forced and x not in keep]
        keep = set(long)
        long += [x for x in ll if x not in keep][:first + second - len(long)]
        assert len(long) == first + second
        keep = set(long)
        err = {x: sum((u != v for u, v in zip(x, small[remap[x[:4]]] + small[remap[x[4:]]]))) for x in cand if x not in keep}
        nbad = 0
        for row in blocks:
            keys = list(map(bytes, row))
            n = sum((err.get(x, 0) for x in keys))
            budget = int(np.count_nonzero(row) * 0.048)
            if n <= budget:
                continue
            nbad += 1
            for x in sorted(keys, key=lambda x: -err.get(x, 0)):
                forced.add(x)
                n -= err.get(x, 0)
                if n <= budget:
                    break
        if not nbad:
            break
    assert not nbad
    lut = {}
    back = {}
    for i, x in enumerate(long):
        if i < first:
            c = bytes([i + 16])
        else:
            c = bytes([16 + first + (i - first >> 8), i - first & 255])
        lut[x] = c
        back[x] = x
    base = 16 + first + second // 256
    for x in cand:
        if x in lut:
            continue
        u, w = (remap[x[:4]], remap[x[4:]])
        d = int(u * third + w)
        lut[x] = bytes([base + (d >> 16), d >> 8 & 255, d & 255])
        back[x] = small[u] + small[w]
    out = bytearray()
    off = []
    dec = bytearray()
    for pose in blocks:
        off.append(len(out))
        n = 0
        for b in map(bytes, pose):
            if not any(b):
                dec.extend(b)
                n += 1
                if n == 16:
                    out.append(15)
                    n = 0
            else:
                if n:
                    out.append(n - 1)
                    n = 0
                out.extend(lut[b])
                dec.extend(back[b])
        if n:
            out.append(n - 1)
    restored = np.frombuffer(dec, 'u1').reshape(N, 4, 8, 4, 2, 2, 4).transpose(0, 1, 3, 5, 2, 4, 6).copy().reshape(a.shape)
    assert ((a != 0) == (restored != 0)).all()
    diff = (a != restored).sum()
    stats = np.count_nonzero(a != restored, axis=(2, 3)) / np.count_nonzero(a, axis=(2, 3))
    size = len(out) + len(long) * 8 + len(small) * 4 + 4 * N
    print(first, second, third, 'size', size, 'pixels', diff, 'rate', round(100 * diff / (a > 0).sum(), 4), 'worst', 100 * stats.max(), 'mask ok', flush=True)
    code = header('lowArt', out, 'u8', 32) + header('lowOfs', off, 'u32')
    code += header('lowPair', words(long), 'u32', 8) + header('lowRow', words(small), 'u32', 8)
    code += f'#define LOW_LARGE {first + 16}\n#define LOW_PAIR {base}\n#define LOW_INDEX {third}\n'
    assert stats.max() <= 0.048
    (scratch / 'lowdata.h').write_text(code)

def anchors(a, rows, scratch):
    """Mirror the visible tire columns only after projecting both sides at 9 m."""
    out = ['typedef struct { signed char u[2],v[2],shift; u8 extent; } LowAnchor9;', 'static const LowAnchor9 lowAnchor9[945]={']
    for i in range(35):
        for n in range(27):
            r = rows[i, 26 - n]
            p = a[i, 26 - n] if n else a[i, 26]
            u = np.rint((p[:, 0] - 32) * 4).astype(int)
            v = np.rint((p[:, 1] - 16) * 8).astype(int)
            shift = round(r[0] * 16)
            ext = max(32 - r[1], r[2] - 31, 32 - rows[i, 26 + n, 1], rows[i, 26 + n, 2] - 31)
            assert max(abs(np.array([*u, *v, shift]))) < 128
            out.append('{{%d,%d},{%d,%d},%d,%d},' % (*u, *v, shift, ext))
    out.append('};')
    (scratch / 'lowpoints.h').write_text('\n'.join(out) + '\n')
    a = []
    for k in range(32, 97):
        for y in range(8, 64):
            v = 11 + (2 * y + 1 - 54) * 32 // k
            a.append(512 * (v // 8) + 8 * (v % 8) if 0 <= v < 32 else 2048)
    (scratch / 'lowmap.h').write_text('static const u16 lowMap9[3640]={\n' + ''.join((','.join(map(str, a[i:i + 16])) + ',\n' for i in range(0, len(a), 16))) + '};\n')
