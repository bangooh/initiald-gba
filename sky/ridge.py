"""Project the skyline, quantize the GD textures and apply per-course fog."""
import struct

import numpy as np
from PIL import Image, ImageOps
from scipy.ndimage import gaussian_filter, gaussian_filter1d as blur, maximum_filter1d as dilate
from scipy.cluster.hierarchy import linkage, fcluster

from course.mesh import unpack
from graphics.pvr import axes, expand
from sky.contacts import path

# Opaque wall and ground surfaces, surveyed in the original roadside triangles.
walls = [
    [18, 113, 118, 87],
    [108, 110, 106, 109, 0],
    [121, 120, 117, 101, 102],
    [174, 145, 146],
    [111, 124, 119, 126, 123, 120],
    [158, 157, 159, 39],
    [55, 50, 51, 5],
    [148, 150, 141, 142],
    [171, 145, 146],
]
ground = [
    [86, 35, 32],
    [60, 36, 38, 104],
    [100, 104, 54],
    [142, 30],
    [110, 38, 39, 31, 33],
    [63, 64, 62, 146],
    [130, 49, 104, 54],
    [133, 115, 112, 139, 138, 140],
    [142, 30],
]


def texture(table, raw, index):
    w, h, fmt, start = struct.unpack_from('<HHB3xI4x', table, index * 16)
    if not all((0 < n <= 1024 and (not n & n - 1) for n in (w, h))):
        raise ValueError('Invalid sky texture extent')
    data = np.frombuffer(raw, '<u2', w * h, start)
    x, y = axes(w, h)
    return expand(data[y[:, None] + x], fmt)


def panorama(host, i, code, night):
    # Akina snow and Happo use the reverse course sky bank.
    if night and i != 4:
        code = code[:4] + '2'
    side = 'r' if i in (4, 8) else 'f'
    folder = host / 'model/course' / code
    table = folder / (code[2:] + '_etc_' + side + '_tex.tbl')
    return texture(table.read_bytes(), unpack(table.with_suffix('.bin.nz')),
                   int(night and i in (5, 6)))


def tiles(a):
    h, w = a.shape
    a = a.reshape(h // 8, 8, w // 8, 8).transpose(0, 2, 1, 3).reshape(-1, 2)
    return np.uint8(a[:, 0] + a[:, 1] * 16).tobytes()


def rgb(x):
    a = np.clip(np.array(x).astype(float), 0, 255).astype(int) >> 3
    return (a @ np.array([1, 32, 1024])).astype('<u2')


def quant(pic, n):
    q = pic.convert('RGB').quantize(n, dither=Image.Dither.NONE)
    return np.asarray(q)+1,np.asarray(q.getpalette()[:n*3]+[0]*(n*3-len(q.getpalette()[:n*3]))).reshape(n,3)


def sky_tiles(img, fol, cliff, night):
    im = ImageOps.flip(Image.fromarray(img).convert('RGB')).resize((256, 64))
    pal = np.zeros((7, 16, 3))
    a = np.zeros((64, 256), 'u1')
    def tone(t):
        px = t[t[:, :, 3] > 80, :3]
        return np.percentile(px, [15, 55, 87], axis=0)
    for y in range(7):
        z = 64 if y == 6 else y * 8 + 8
        a[y * 8:z], pal[y, 1:10] = quant(im.crop((0, y * 8, 256, z)), 9)
        for k, t in enumerate([fol, cliff]):
            colors = tone(t)
            if night:
                colors = colors * [0.32, 0.4, 0.56] + [3, 4, 7]
            if k:
                colors = colors.mean(0) + 0.57 * (colors - colors.mean(0))
                colors = colors * [0.76, 0.83, 0.79]
            else:colors=colors*.79+[3,7,4]
            pal[y, 10 + k * 3:13 + k * 3] = colors
    result = tiles(a)
    for k, t in enumerate([fol, cliff]):
        im = np.array(ImageOps.flip(Image.fromarray(t)).convert('L').resize((64, 64)))
        b = np.digitize(im, np.percentile(im, [35, 75])) + 10 + k * 3
        result += tiles(b)
    if len(result) != 12288:
        raise ValueError("Incorrect BG tile area")
    return result + rgb(pal).tobytes()
# Course-specific stone and hillside swatches in the original material tables.
picks = [
    (18, 86),
    (110, 60),
    (121, 100),
    (174, 142),
    (111, 110),
    (158, 63),
    (55, 130),
    (150, 140),
    (171, 142),
]


def swatch(t, grass, i):
    im = Image.fromarray(t[::-1]).convert('RGB')
    # Fixed texel footprints in the original atlas preserve coherent stones.
    w,h=(64,64) if grass else [(64,32),(32,16),(32,32),(64,24),(64,32),(64,32),(64,32),(64,32),(64,24)][i]
    a = np.asarray(im.resize((w, h), Image.Resampling.LANCZOS), float)
    a = np.tile(a, (4, 2, 1))[:64, :64]
    y = a @ np.array([0.299, 0.587, 0.114])
    y = y - 0.64 * gaussian_filter(y, 6, mode='wrap')
    ix = np.digitize(y, np.percentile(y, [27, 73]))
    col = np.array([a[ix == j].mean(0) if np.any(ix == j) else a.mean((0, 1)) for j in range(3)])
    if grass:
        ix = ix[24:40]
        col = col * 0.78 + [2, 5, 2]
    else:
        col = 0.74 * col + 0.26 * col.mean(1)[:, None]
        col = 0.86 * col + [0, 2, 0]
    return (tiles(ix + (7 if grass else 13)), col)


def surfaces(host, i, code):
    table = host / 'model/course' / code / (code[2:] + '_tex.tbl')
    raw, metadata = (unpack(table.with_suffix('.bin.nz')), table.read_bytes())
    fol, cliff = [(104,147), (97,0), (100,23), (161,147), (38,126),
                  (145,156), (49,57), (133,104), (161,147)][i]
    a, b = picks[i]
    t = {n: texture(metadata, raw, n) for n in (fol, cliff, a, b)}
    data = []
    for n in (0, 1):
        bank = sky_tiles(panorama(host, i, code, n), t[fol], t[cliff], n)
        data.append(np.frombuffer(bank, 'u1').copy())
    rock, rc = swatch(t[a], False, i)
    land, lc = swatch(t[b], True, i)
    if i == 4:
        # Concrete lattice and earth are separate surfaces in the pass mesh.
        # Share one tile bank for the characteristic inclined ribs.
        r, g = np.indices((64, 64))
        face = np.asarray(Image.fromarray(t[111][::-1]).resize((64, 64)))[:, :, :3]
        soil = np.asarray(Image.fromarray(t[110][::-1]).resize((64, 64)))[:, :, :3]
        rib = (r % 16 < 3) | ((g - r * 3 // 8) % 16 < 3)
        idx = np.where(rib, 2, (soil.mean(2) > np.percentile(soil.mean(2), 64)).astype(int))
        rock = tiles(13 + idx)
        rc=np.stack([np.percentile(soil,32,axis=(0,1))*.5+[24,28,18],np.percentile(soil,75,axis=(0,1))*.55+[41,45,30],np.percentile(face,50,axis=(0,1))*.6+[12,13,11]])
    for night in [0, 1]:
        bank = data[night]
        pal = bank[12288:].view('<u2').reshape(7, 16)
        # Reserve indices 7..9 for grass. Quantize each sky row independently.
        sky = bank[:8192].reshape(8, -1)
        for j in range(7):
            line = sky[j:] if j == 6 else sky[j:j + 1]
            idx = np.stack([line & 15, line >> 4], axis=-1).ravel()
            colors = (pal[j, :, None] >> np.array([0, 5, 10]) & 31) * 8
            q = Image.fromarray(colors[idx].astype('u1').reshape(-1, 256, 3)).quantize(6, dither=Image.Dither.NONE)
            z = np.asarray(q).reshape(-1, 2) + 1
            line[:] = (z[:, 0] + 16 * z[:, 1]).reshape(line.shape)
            pal[j, 1:7] = rgb(np.array(q.getpalette()[:18] + [0] * 18)[:18].reshape(6, 3))
            for start, shades in [(7, lc),(13, rc)]:
                val = shades * ([0.34, 0.4, 0.54] if night else [1, 1, 1])
                pal[j, start:start + 3] = rgb(val * (0.9 + 0.1 * j / 6) + [2, 3, 4])
        bank[8192:8704] = np.frombuffer(land, 'u1')
        bank[10240:12288] = np.frombuffer(rock, 'u1')
    return data


def smooth(x, w):
    return blur(x, w, mode='wrap')


def scale(x):
    a, b = np.percentile(x, [4, 96])
    return np.clip((x - a) / max(b - a, 1e-05), 0, 1)


def bearing(host, r):
    p, u, _ = path(host, r)
    d = p[min(8, len(p) - 1)] - p[0]
    return int(np.rint(np.arctan2(d[2], d[0]) * 512 / (2 * np.pi))) - 120


def silhouettes(host, route, groups, cloud, crowns):
    i = route['id'] // 2
    p, _, _ = path(host, route)
    rocks = np.vstack([v for k, v, f in groups if k in ground[i] + walls[i]])
    canopy = np.vstack([cloud[cloud[:, 3] > 0, :3], crowns])
    def sweep(pts, lo, hi, sigma):
        # Pool distant bearings across the course. No moving sampler is used in game.
        profiles = []
        for origin in p[::max(len(p)//32, 1)]:
            x, h, z = (pts - origin).T
            r = np.hypot(x, z)
            keep = (r >= lo) & (r < hi)
            ang = np.rint(np.arctan2(z[keep], x[keep]) * 512 / (2 * np.pi)).astype(int) % 512
            high = np.full(512, -np.inf)
            np.maximum.at(high, ang, np.arctan2(h[keep], r[keep]))
            high = dilate(high, 7, mode='wrap')
            ok = np.isfinite(high)
            if ok.sum()>8:profiles.append(np.interp(np.arange(512),np.flatnonzero(ok),high[ok],period=512))
        q = np.percentile(profiles, 70, axis=0)
        return smooth(q, sigma)
    far = sweep(rocks, 320, 1800, 4.0)
    near = sweep(rocks, 150, 700, 2.6)
    tops = sweep(canopy, 100, 330, 1)
    # The mapped terrain follows a narrow ribbon around the race centreline.
    # Compress horizon heights into distant bands and preserve the circular seam.
    m = scale(far)
    n = scale(near)
    t = scale(tops)
    ridge = 13 + 8 * m + 1.5 * (scale(far - smooth(far, 10)) - 0.5)
    foothill = np.minimum(ridge - 1, 9 + 6 * n + 2 * m)
    wood = np.minimum(foothill - 1, 6 + 5 * t + 1.2 * n)
    detail = scale(tops - smooth(tops, 3))
    wood += np.round((detail - 0.5) * 2.7)
    wood = np.minimum(foothill - 0.5, wood + 1.25 + 0.8 * np.sin(np.arange(512) * 2 * np.pi * 193 / 512))
    return (ridge, foothill, wood)


def encode(a, pal):
    # Keep complete silhouettes and reduce duplicate sky tiles to a 256-entry book.
    blocks = a.reshape(8, 8, 64, 8).transpose(0, 2, 1, 3).reshape(-1, 64)
    uniq, ix = np.unique(blocks, axis=0, return_inverse=True)
    ix = ix.reshape(-1)
    if len(uniq) > 256:
        # Compare colours in the affected palette rows. Preserve dark/light edges.
        col = pal[:, uniq.astype(int), :].astype(float)
        feature = col.transpose(1, 0, 2, 3).reshape(len(uniq), -1)
        lab = fcluster(linkage(feature, method='ward'), 256, criterion='maxclust') - 1
        use = []
        for l in range(lab.max()+1):
            idx = np.flatnonzero(lab == l)
            z = feature[idx]
            use.append(idx[np.argmin(((z - z.mean(0)) ** 2).sum(1))])
        uniq = uniq[use]
        ix = lab[ix]
    book = np.zeros((256, 64), 'u1')
    book[:len(uniq)] = uniq
    return (tiles(book.reshape(2048, 8)), ix.reshape(8, 64).astype('u1'))


def make(i, night, profile, bank):
    p = bank[12288:].view('<u2').reshape(7, 16)
    pal = (p[:, :, None] >> np.array([0, 5, 10]) & 31) * 8
    sky = bank[:8192]
    a = np.stack([sky & 15, sky >> 4], axis=-1).reshape(8, 32, 8, 8).transpose(0, 2, 1, 3).reshape(64, 256)
    a = np.tile(a, (1, 2))
    # Palette 1..6 belongs to the sky. 7..15 stay with the existing land layers.
    r, h, w = profile
    skycolour = pal[5, 1:7].mean(0)
    snow = i == 8
    if night:
        colors = np.array([[44, 54, 79], [33, 43, 63], [26, 36, 55], [19, 29, 43], [13, 22, 33], [9, 16, 26]])
        if snow:
            colors = colors + [10, 13, 16]
    else:
        colors=np.array([[194,202,203],[139,159,169],[108,134,147],[77,104,117],[54,82,86],[35,60,60]])
        colors += np.clip((skycolour - [180, 190, 198]) * 0.22, -15, 14).astype(int)
        if i in [0, 5]:
            colors += np.array([11, 1, -4])
        if snow:colors=np.array([[220,226,230],[179,196,208],[134,161,181],[95,124,149],[66,93,112],[48,68,84]])
    # Keep the sky gradient above the ridge and only reassign slots below it.
    full = pal[5, a[40:48]]
    light = full.mean((0, 1))
    colors[0] = np.clip(light, 0, 255)
    colors = colors.clip(0, 255)
    if night:
        colors[1:]=np.minimum(colors[1:],np.maximum(light,[24,30,44])*np.array([1,.81,.68,.55,.41])[:,None])
    elif light.mean()<60:
        colors[1:]=[[49,63,78],[36,48,60],[31,42,54],[24,33,43],[16,23,32]] if snow else [[31,39,47],[23,31,38],[20,27,33],[14,22,24],[10,16,18]]
    pal[5:7, 1:7] = colors
    shades = np.percentile(full, [12, 52, 90], axis=(0, 1)).astype(int)
    pal[5, [1, 5, 6]] = shades
    pal[6, 1] = shades[1]
    skyidx = np.array([1, 5, 6])[np.argmin(((full[:, :, None, :] - shades) ** 2).sum(-1), axis=2)]
    for y in range(40, 64):
        level = 64 - y
        line = np.where(level <= r, 2, skyidx[y - 40] if y < 48 else 1)
        line = np.where(level <= h, 3, line)
        line = np.where(level <= w, 5, line)
        line = np.where(level <= w - 2, 6, line)
        line = np.where((level > w) & (level <= h - 2) & (np.roll(h, -3) > h), 4, line)
        a[y] = line
    p[:] = rgb(pal.reshape(-1, 3)).reshape(7, 16)
    blob, m = encode(a, pal)
    bank[:8192] = np.frombuffer(blob, 'u1')
    return m


def fog_table(program, i, night, wet=False):
    row = 4 * i + 2 * night + int(i == 8 or wet)
    if i == 4 and (not night):
        # Happo uses the bootstrap fog ramp and Myogi's wet day settings.
        row = 1
    density, color, maximum = struct.unpack_from('<fIf', program, 0x31c9c4+368*row)

    rgb = np.asarray([color >> s & 255 for s in (16, 8, 0)], dtype=float)
    # The PVR density register keeps seven fractional mantissa bits.
    bits = struct.unpack('<I', struct.pack('<f', density))[0] & 0xffff0000
    d = np.float32(struct.unpack('<f', struct.pack('<I', bits))[0])
    steps = np.arange(128, dtype='f') / 127
    table = np.minimum(1 - steps, maximum) * 255
    table = table.astype('u1').astype('f')
    distance = np.array([12, 30, 60, 100, 150, 230, 360, 640], 'f')
    depths = np.clip(d * (1 / distance), 1, 255.9999).view('<u4')
    key = (depths >> 19) - (127 << 4)
    frac = (depths & 0x7ffff).astype('f')/524288
    value = (table[key] + (table[np.minimum(key + 1, 127)] - table[key]) * frac) / 255
    return (rgb, np.round(value.astype(float), 5))


def unpack_rgb(p):
    return (p[..., None] >> np.array([0, 5, 10]) & 31) * 8.0


def pack(c):
    return (np.rint(c / 8).clip(0, 31).astype(int) @ np.array([1, 32, 1024])).astype('<u2')


def tint(program, bank, i, n):
    fog, q = fog_table(program, i, n)
    def fade(c, d):
        alpha = np.interp(d, [0, 12, 30, 60, 100, 150, 230, 360, 640], [0] + list(map(float, q)))
        return c * (1 - alpha) + fog * alpha
    p = bank[12288:].view('<u2').reshape(7, 16)
    c = unpack_rgb(p)
    # Fixed painter bands. Compress the distance of the panorama to keep
    # the far horizon discernible even on the low-visibility snow course.
    for row in range(7):
        c[row, 10:13] = fade(c[row, 10:13], 46)
        c[row, 7:10] = fade(c[row, 7:10], 14)
        c[row, 13:] = fade(c[row, 13:], 12)
        if row >= 5:
            for slot, d in [(2, 150),(3, 100),(4, 90),(5, 74),(6, 62)]:
                if row == 5 and slot in (5, 6):
                    continue
                c[row, slot] = fade(c[row, slot], d)
        # Snow and Happo use opaque fog at long distance in the source. Avoid
        # leaving a near-black sky beneath a bright gray horizon.
        if i in (4, 8):
            sel = slice(1, 7) if row < 5 else [1, 5, 6] if row == 5 else [1]
            c[row, sel] = fade(c[row, sel], 32 + row * 17)
    p[:] = pack(c)


def bake(host, program, rows, groups, cloud, crowns):
    i = rows[0]['id'] // 2
    banks = surfaces(host, i, rows[0]['scene'])
    shape = silhouettes(host, rows[0], groups, cloud, crowns)
    tables = np.zeros((2, 2, 8, 64), 'u1')
    ridge_data = bytearray()
    for night, bank in enumerate(banks):
        index = make(i, night, shape, bank)
        for rev, row in enumerate(rows):
            angle = bearing(host, row)
            tables[rev, night] = np.roll(index, -(angle // 8), axis=1)
        ridge_data.extend(bank.tobytes())
        tint(program, bank, i, night)
    return tables.tobytes(), bytes(ridge_data), np.asarray(banks).tobytes()
