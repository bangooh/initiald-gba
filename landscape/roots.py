"""Map the last visible row of the native tree silhouettes onto GBA terrain."""
import io

import numpy as np
from PIL import Image, ImageOps

from course.mesh import unpack
from sky.ridge import texture

# Wide, tall and secondary foliage materials of the GD course banks.
MATERIALS = ((104,104,105), (97,97,101), (57,59,60), (161,163,162),
             (103,103,106), (144,144,145), (108,112,109), (73,75,74), (161,160,162))


def silhouette(image, width, height):
    """Match the GBA atlas cutout and centre the surviving bottom row."""
    mask = np.array(image.resize((width, height), Image.Resampling.LANCZOS))[:, :, 3] >= 92
    active = np.flatnonzero(mask.any(axis=1))
    if not len(active):
        raise ValueError('Empty foliage mip')
    shift = height-1-int(active[-1])
    if shift:
        mask[shift:] = mask[:-shift].copy()
        mask[:shift] = False
    last = np.flatnonzero(mask[-1])
    dx = (width-1)//2 - int(last[np.argmin(np.abs(last-width//2))])
    if dx > 0:
        mask[:, dx:] = mask[:, :-dx].copy()
        mask[:, :dx] = False
    elif dx < 0:
        mask[:, :dx] = mask[:, -dx:].copy()
        mask[:, dx:] = False
    # Retain a central texel if the affine sampler would leave an empty
    # stem scanline at any of the supported scales.
    repair = set()
    for target in range(height//2, height+1):
        for flip in (0, 1):
            sampled, iy = affine(mask, target, flip)
            for y in range(height//2, (height+target)//2):
                if not sampled[y].any():
                    repair.add(iy[y])
    for y in repair:
        if not mask[y].any():
            mask[y, width//2-1] = True
        mask[y, width//2] = True
    return mask


def affine(tile, target, flip):
    h, w = tile.shape
    reduction = min(15, (h-target)*32//h)
    big = int(target > h)
    step = 8192//target if big else 8192//(32-reduction)
    box_w, box_h = w << big, h << big
    if step != 256:
        ix = ((np.arange(-box_w//2, box_w//2)*(-step if flip else step)) >> 8) + w//2
        iy = ((np.arange(-box_h//2, box_h//2)*step) >> 8) + h//2
        ix[(ix < 0) | (ix >= w)] = w
        iy[(iy < 0) | (iy >= h)] = h
        tex = np.pad(tile, ((0,1), (0,1)))[iy[:, None], ix]
    else:
        tex = tile[:, ::-1] if flip else tile
        iy = np.arange(h)
    return tex, iy


def last_row(tile, target, flip):
    tex, _ = affine(tile, target, flip)
    h, w = tex.shape
    yy, xx = np.nonzero(tex)
    if not len(yy):
        raise ValueError('Invisible foliage at affine scale')
    row = int(yy[-1])
    return (xx[yy == row] - w//2 - int(target > tile.shape[0] and flip)).tolist(), row-(target+h)//2


def stable_row(rows):
    # Irohazaka's reflected crown has multiple possible contact pixels.
    # Ignore the intermediate sizes skipped by the display code. Find a
    # minimal worst step, then a smooth path through the actual stem pixels.
    sizes = [h for h in sorted(rows) if h not in (9,15,17,31,33)]
    for bound in range(65):
        states = {x: (x*x, (x,)) for x in rows[sizes[0]]}
        for h in sizes[1:]:
            candidates = {}
            for x in rows[h]:
                options = [(score + 12*(x-y)**2 + x*x, path+(x,))
                           for y, (score, path) in states.items() if abs(x-y) <= bound]
                if options:
                    candidates[x] = min(options)
            states = candidates
            if not states:
                break
        if states:
            _, path = min(states.values())
            return dict(zip(sizes, path))
    raise ValueError('No continuous contact path')


def anchors(host, codes):
    out = np.zeros((9, 3, 2, 65, 2), 'i1')
    for i, code in enumerate(codes):
        table = host/'model/course'/code/(code[2:]+'_tex.tbl')
        data, raw = table.read_bytes(), unpack(table.with_suffix('.bin.nz'))
        for kind, material in enumerate(MATERIALS[i]):
            image = ImageOps.flip(Image.fromarray(texture(data, raw, material)))
            image = image.crop(image.getbbox())
            masks = {h: silhouette(image, max(8, h//2) if kind == 1 else h, h)
                     for h in (8,16,32,64)}
            rows = {}
            for target in range(4,65):
                tile = next(mask for h, mask in masks.items() if h >= target)
                for flip in (0,1):
                    last, y = last_row(tile, target, flip)
                    out[i, kind, flip, target] = last[(len(last)-1)//2], y
                    if i == 5 and kind == 0 and flip:
                        rows[target] = last
            if rows:
                for h, x in stable_row(rows).items():
                    out[i, kind, 1, h, 0] = x
    return out


def seams():
    # The BG1 tile renderer samples the bank edge at 8 pixel centres.
    # Clamp outside the 64-pixel strip and use 255 for an absent surface.
    edges = np.full((2, 65, 16, 8), 255, 'u1')
    for a in range(65):
        for b in range(max(0,a-7), min(a+8,65)):
            y = np.rint(a + (b-a)*(np.arange(8)+.5)/8).astype(int)
            for view, lens in enumerate((80, 84)):
                step = 65536//lens
                projected = np.maximum((y*1024+step-1)//step, 2*(y-21))
                edges[view, a, b-a+7] = np.where(y < 64, projected, 255)
    return edges


def header(host, codes):
    rows = io.StringIO()
    for name, kind, table in [('root58', 'signed char', anchors(host, codes)),
                              ('seam58', 'unsigned char', seams())]:
        rows.write(f'static const {kind} {name}[] __attribute__((aligned(4)))={{\n')
        data = table.ravel()
        for start in range(0, len(data), 32):
            rows.write(','.join(map(str, data[start:start+32])) + ',\n')
        rows.write('};\n')
    rows.write('static const signed char root70[] __attribute__((aligned(4)))={\n')
    for row in forest(host, codes).reshape(-1, 130):
        rows.write(','.join(map(str, row)) + ',\n')
    inv = [0]*33 + [8192//h for h in range(33, 65)]
    rows.write('};\nstatic const u8 inverse70[]={' + ','.join(map(str, inv)) + '};\n')
    return rows.getvalue().encode('ascii')


# Port-side sprite allocation. Each pair picks a material slot in the course
# and the largest OAM size reserved for it. Smaller levels share its aspect.
SQUARE, SLIM, TALL, LARGE = (32,32), (16,32), (32,64), (64,64)
CARDS = {
    'k_ez': [(109,SLIM),(107,TALL),(108,SQUARE),(104,SQUARE),(105,SQUARE),(103,SQUARE)],
    's_nm': [(97,TALL),(101,TALL),(102,SQUARE),(38,SQUARE),(98,SQUARE)],
    'h_hd': [(11,TALL),(59,SQUARE),(57,TALL),(58,SQUARE),(61,SQUARE),(60,SQUARE),
             (62,TALL),(56,SQUARE)],
    'k_df': [(165,SQUARE),(162,SQUARE),(166,SLIM),(161,SQUARE),(160,SQUARE),(164,SQUARE),
             (167,SQUARE),(163,TALL),(22,SLIM),(24,SQUARE),(25,SLIM)],
    's_vh': [(104,SQUARE),(108,LARGE),(107,SLIM),(86,SQUARE),(103,SLIM),(105,TALL)],
    's_uh': [(144,SQUARE),(68,SQUARE),(142,SQUARE),(33,LARGE),(70,SQUARE),(143,SLIM),
             (145,SLIM),(32,SQUARE),(69,SLIM),(59,SLIM)],
    'n_sy': [(107,TALL),(109,SQUARE),(110,SQUARE),(108,SQUARE),(111,SQUARE),(112,TALL),
             (103,TALL),(104,SQUARE)],
    'k_tu': [(135,TALL),(136,SQUARE),(76,SQUARE),(72,SQUARE),(73,SQUARE),(75,SQUARE),
             (137,SLIM),(115,SLIM),(74,TALL),(134,SQUARE)],
    'k_df3': [(162,SQUARE),(163,TALL),(189,SQUARE),(22,SQUARE),(161,SQUARE),(164,SQUARE),
              (190,SLIM),(160,SQUARE),(188,SLIM),(24,SQUARE),(25,SLIM)]
}
BANKS = {'s_nm': (38,), 'h_hd': (56,), 'k_df': (24,25), 'k_df3': (24,25),
         's_vh': (86,104,105,107,108), 's_uh': (32,59), 'n_sy': (104,), 'k_tu': (115,134,137)}
PAIRED = {('h_hd',11), ('k_df',22), ('k_df3',22), ('s_uh',33)}
MIRRORED = {('s_vh',108), ('s_vh',104), ('n_sy',103), ('k_tu',135), ('k_tu',136)}


def center(image, w, h, fixed=False):
    rgba = np.asarray(image.resize((w,h), Image.Resampling.LANCZOS))
    ys, xs = np.where(rgba[:,:,3] >= 92)
    if not len(ys):
        raise ValueError('Empty tree texture')
    bottom = ys.max()
    dx = 0 if fixed else round((w-1)/2 - np.median(xs[ys == bottom]))
    dx = min(w//8, max(-w//8, dx))
    dy = h-1-bottom
    out = np.roll(rgba, (dy, dx), axis=(0,1))
    out[:dy] = 0
    if dx > 0:
        out[:, :dx] = 0
    elif dx < 0:
        out[:, dx:] = 0
    out[out[:,:,3] == 0, :3] = 0
    return out


def card(c, m, table, raw):
    """Crop texture gutters and combine paired or mirrored billboard halves."""
    bank = m in BANKS.get(c, ())
    x0, x1, y0, y1 = 0., 1., 0., 1.
    if c == 'h_hd' and m >= 57:
        x1 = {57:.9267, 58:1., 59:.9518, 60:.9267, 61:.9226, 62:.9518}[m]
    if c == 'n_sy' and m >= 107:
        x1, y1 = .9518, {109:1.,111:1.,112:.998}.get(m,.99)
    if c == 's_uh' and m >= 68:
        x1 = {144:.8724,145:.9124,68:.99,69:.99,70:.99}.get(m,1.)
        if x1 != 1.:
            y1 = .99
    if (c == 'k_tu' and not bank) or (c,m) in PAIRED:
        x0, x1, y0, y1 = .01,.99,.01,.99
    if c in ('k_df','k_df3') and m == 22:
        x0, x1, y0, y1 = .02,.98,.02,.94
    if (c,m) == ('n_sy',103):
        x1, y1 = .98,.98
    if (c,m) == ('s_vh',104):
        x1, y1 = .98,.99
    if (c,m) == ('s_vh',108):
        x0, x1 = .34,.99
    if (c,m) == ('s_nm',38):
        y1 = .98
    if bank and c in ('k_tu','k_df','k_df3'):
        y0, y1 = (.02 if c == 'k_tu' else .06), .98

    def crop(material):
        pixels = texture(table, raw, material)
        h, w = pixels.shape[:2]
        return pixels[round(h*y0):round(h*y1), round(w*x0):round(w*x1)][::-1]

    data = crop(m)
    if (c,m) in PAIRED:
        data = np.concatenate([data, crop(m+1)], 1)
    if (c,m) in MIRRORED:
        data = np.concatenate([data[:, ::-1], data], 1)
    return Image.fromarray(center(Image.fromarray(data), 64, 64, bank))


def mip(image, w, h):
    mask = center(image, w, h)[:, :, 3] >= 92
    for i in range(1, 1+h//3):
        if i <= max(2, h//16) or np.count_nonzero(mask[-i]) < 3:
            mask[-i, w//2] = True
    return mask


def forest(host, codes):
    cards = []
    for code in codes:
        table = host/'model/course'/code/(code[2:]+'_tex.tbl')
        data, raw = table.read_bytes(), unpack(table.with_suffix('.bin.nz'))
        for material, (w, h) in CARDS[code]:
            source = card(code, material, data, raw)
            masks = {size: mip(source, max(8, size*w//h), size) for size in (8,16,32,64) if size <= h}
            coords = np.zeros((2, 65, 2), 'i1')
            for target in range(4, 65):
                tile = next((mask for size, mask in masks.items() if size >= target), masks[h])
                for flip in (0,1):
                    xs, y = last_row(tile, target, flip)
                    coords[flip, target] = xs[(len(xs)-1)//2], y
            cards.append(coords)
    return np.asarray(cards)
