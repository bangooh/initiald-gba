"""Repack foliage in a disposable link tree using local conversion outputs."""
import csv
import hashlib
import io
import itertools
import json
from pathlib import Path
import re
import struct

import numpy as np

from . import detail84, roots, shoulder82 as obj


# Each bank has one permanently resident close-up and a 32-pixel fallback.
RESIDENT = (175, 178, 184, 193, 200, 206, 219, 225, 234)
# Three banks need to share some 32-pixel levels to fit the OBJ tile budget.
SHARED = {0: {171: 170}, 12: {216: 221, 222: 221}, 14: {232: 224}}
ACTORS_SHA256 = '42c57e22a81b3dbc87ff0e36ea518ac74591803a3da94bbcf9781121f9c79828'
EXPECTED = {
    'r17/world_actors.bin': ACTORS_SHA256,
    'objects70/cards.h': '62de7bcb3ffe959d8d11fb04b4d7cd06e959b67070bbf0b883e73e835a110ef7',
    'leaves9.h': '0863a4058831b8ab80918b22b319415e8c361a4dab420e9258898ab766dff7f0',
    'forest9.h': '7e739d8f04a782a7f76c213da5fe65868d9e1edd3efe05c6ffbc3542ac82b274',
}


def _read(root, name, limit):
    path = root / name
    if (not path.is_file() or path.is_symlink() or
            not path.resolve().is_relative_to(root.resolve()) or path.stat().st_size > limit):
        raise ValueError(f'Missing or invalid course conversion input: {name}')
    return path.read_bytes()


def _rows(root, name):
    raw = _read(root, f'build/objects70/{name}.csv', 1 << 20)
    return list(csv.DictReader(io.StringIO(raw.decode('ascii'))))


def _free_tiles(data):
    """Mirror the road, people and sign reservations in tracks.actors.install."""
    free = {bank: set(range(512, 963)) for bank in range(0, 18, 2)}
    for bank, slots in free.items():
        slots.difference_update(range(863, 868))
        if bank in (6, 16):
            slots.difference_update(range(640, 683), range(704, 757), range(931, 963))
        else:
            slots.difference_update(range(736, 745), (962,))
        if bank == 12:
            slots.difference_update(range(765, 773), range(918, 926), (775, 776, 928))
    for row in _rows(data, 'slots'):
        if row['slot'].isdigit() and row['category'] != 'trees':
            free[int(row['bank']) & ~1].discard(int(row['slot']))
    for name in ('tiles', 'tiny64'):
        blob = _read(data, f'sign63/{name}.bin', 1 << 20)
        offset = 0
        while offset < len(blob):
            bank, tile, length = struct.unpack_from('<BHH', blob, offset)
            offset += 5 + length
            if bank >= 18 or offset > len(blob) or not length or length % 32:
                raise ValueError('Invalid sign tile stream')
            if tile:
                free[bank & ~1].difference_update(range(tile, tile + length//32))
    return free


def _tile(buffer, shape):
    w, h, attr = shape
    start = ((attr & 1023) - 512) * 32
    return obj.unpack(buffer[start:start + w*h//2], w, h)


def _allocate(shapes, atlas, counts, free, bank, resident):
    """Place the large cards first, then spend spare tiles on distant levels."""
    index = {(k, h): (w, h, attr) for k in counts for w, h, attr in shapes[k]}
    aliases = {key: key for key in index}
    for kind, other in SHARED.get(bank, {}).items():
        aliases[kind, 32] = other, 32

    # 32 tiles for the permanent page, then 16 for its ordinary fallback.
    used = set(range(512, 560))
    assert used <= free and index[resident, 32][:2] == (32, 32)
    table = {(resident, 32): 544}
    blocks = []
    for _, group in itertools.groupby(enumerate(sorted(free - used)), lambda p: p[1]-p[0]):
        tiles = [tile for _, tile in group]
        blocks.append((len(tiles), tiles[0]))

    def take(size):
        choices = [item for item in blocks if item[0] >= size]
        if not choices:
            raise ValueError(f'OBJ bank {bank} needs another {size} adjacent tiles')
        length, start = min(choices)
        blocks.remove((length, start))
        blocks.append((length-size, start+size))
        assert not used.intersection(range(start, start+size))
        used.update(range(start, start+size))
        return start

    large = [(w*h//64, key) for key, (w, h, _) in index.items()
             if h >= 32 and aliases[key] == key and key not in table]
    for size, key in sorted(large, reverse=True):
        table[key] = take(size)

    # Only share distant cards with the same dimensions. Start each group
    # with its weighted medoid. Prefer the best error reduction per tile.
    groups = []
    for w, h in ((16, 16), (8, 16), (8, 8)):
        keys = [key for key, shape in index.items() if shape[:2] == (w, h)]
        if not keys:
            continue
        pixels = np.stack([_tile(atlas, index[key]) for key in keys])
        features = (pixels != 0)*1.7 + pixels/15.
        distances = np.mean((features[:, None] - features[None, :])**2, axis=(2, 3))
        weight = np.array([counts[k] for k, _ in keys])
        cost = distances * weight[:, None] * w * h
        first = int(np.argmin(cost.sum(0)))
        table[keys[first]] = take(w*h//64)
        groups.append((keys, w*h//64, cost, [first]))
    while True:
        best = None
        for i, (keys, size, cost, selected) in enumerate(groups):
            if not any(n >= size for n, _ in blocks):
                continue
            current = cost[:, selected].min(1)
            for j in range(len(keys)):
                if j in selected:
                    continue
                saving = float(np.maximum(current - cost[:, j], 0).sum()) / size
                choice = saving, i, j
                if best is None or choice > best:
                    best = choice
        if best is None:
            break
        _, i, j = best
        keys, size, _, selected = groups[i]
        selected.append(j)
        table[keys[j]] = take(size)
    for keys, _, cost, selected in groups:
        for j, key in enumerate(keys):
            if key not in table:
                aliases[key] = keys[selected[int(np.argmin(cost[j, selected]))]]
    assert all(index[k][:2] == index[v][:2] for k, v in aliases.items())
    assert used <= free
    return table, aliases, index, len(used)


def _annotate(w, h, attr):
    # The renderer replaces these temporary page-occupancy bits with its
    # actual palette on submission. One card can span two loan pages.
    pos = attr & 1023
    assert pos >= 544
    bits = sum(1 << page for page in (1, 2, 3)
               if pos < 512+(page+1)*32 and pos+w*h//64 > 512+page*32)
    return w, h, (attr & 4095) | (bits << 12)


def _refresh(lines, base, shapes, atlas, kinds):
    """Keep a contact point that survives both ordinary and enlarged sampling."""
    edits = 0
    for kind in kinds:
        levels = [_tile(atlas, shape) for shape in shapes[kind]]
        for flip in range(2):
            row = base + (kind-170)*2 + flip
            values = list(map(int, lines[row].rstrip(',').split(',')))
            assert len(values) == 130
            for height in range(4, 65):
                tile = next((m for m in reversed(levels) if len(m) >= height), levels[0])
                xs, y = roots.last_row(tile, height, flip)
                if height > 32 and len(levels[0]) == 32:
                    xs = set(xs).intersection(roots.last_row(levels[0], 32, flip)[0])
                    assert xs
                start = height*2
                old = values[start]
                x = min(xs, key=lambda i: (abs(old-i), abs(i), i))
                edits += [x, y] != values[start:start+2]
                values[start:start+2] = [x, y]
            lines[row] = ','.join(map(str, values)) + ','
    return edits


def _literal(array):
    return json.dumps(array, separators=(',', ':')).replace('[', '{').replace(']', '}')


def _wire_header(build):
    """Keep only the active rows of each wall slope and height combination."""
    prefix, body = (build/'mesh62.h').read_text().split('static const u32 meshInk62[]')
    numbers = body.split('{')[1].split('}')[0].strip().rstrip(',')
    ink = np.fromstring(numbers, sep=',', dtype='<u4').reshape(624, 18, 2)
    words, ends = [], []
    for k, row in enumerate(ink):
        live = k%12 + 1 + abs((k//12)%13 - 6)
        assert not row[:-live].any()
        words.extend(row[-live:].flatten().tolist())
        ends.append(len(words)//2)
    return (prefix + 'static const u16 meshEnd9[]=' + _literal(ends) +
            ';\nstatic const u32 meshInk62[]=' + _literal(words) + ';\n')


def _forest_header(build, rows):
    # Only horizontal offsets are needed at runtime. Retain all original
    # coordinates in tree58.h for separate contact verification.
    x = np.array([list(map(int, row.rstrip(',').split(',')))[::2] for row in rows])
    masks, indices = np.unique(x, axis=0, return_inverse=True)
    assert len(masks) < 256 and np.array_equal(masks[indices], x)
    text = (build/'woods8.h').read_text().split('aligned(4)))=')[1].split(';')[0]
    colors = np.array(json.loads(text.replace('{', '[').replace('}', ']')))
    rgb = colors[..., None] >> np.array([0, 5, 10]) & 31
    # 25 samples spaced every 2 m. Interpolate each RGB555 channel separately.
    values = []
    for i in range(25):
        a = int(i >= 12)
        u = i - a*12
        values.append((rgb[:, a]*(12-u) + rgb[:, a+1]*u + 6)//12)
    ramps = np.stack(values, axis=1)
    assert np.abs(np.diff(ramps, axis=1)).max() <= 1
    palette = ramps @ np.array([1, 32, 1024])
    lookup = [(3, 4, 11)[j%3] << 12 for j in range(512)]
    assert all((m+18)*58255 >> 21 == (m+18)//36 for m in range(16384))
    return ('static const u8 stemRow9[150]=' + _literal(indices.ravel().tolist()) +
            ';\nstatic const signed char stem9[][65]=' + _literal(masks.tolist()) +
            ';\nstatic const u16 shades9[34][25][16] __attribute__((aligned(4)))=' +
            _literal(palette.tolist()) + ';\nstatic const u16 tone9[512]=' + _literal(lookup) + ';\n')


def _repack(atlas, free, table, aliases, index):
    out = atlas.copy()
    for slot in free:
        start = (slot-512)*32
        out[start:start+32] = bytes(32)
    for key, slot in table.items():
        pixels = _tile(atlas, index[key])
        start = (slot-512)*32
        out[start:start + pixels.size//2] = obj.pack(pixels)
    assert out[obj.OBJBYTES:] == atlas[obj.OBJBYTES:]
    for slot in set(range(512, 963)) - free:
        start = (slot-512)*32
        assert out[start:start+32] == atlas[start:start+32]
    for key, (w, h, _) in index.items():
        alias = aliases[key]
        assert np.array_equal(_tile(out, (w, h, table[alias])), _tile(atlas, index[alias]))
    return out


def apply(stage, data=None):
    """Run after woods8.apply. Only the temporary link tree is updated."""
    if not __debug__:
        raise RuntimeError('Enable Python assertions for foliage verification')
    stage = Path(stage)
    data = Path(data) if data is not None else stage
    build = stage / 'build'
    actors = (build/'r17/world_actors.bin').read_bytes()
    if obj.digest(actors) != obj.LINKED['world_actors']:
        raise ValueError('Expected freshly staged scenery after shoulder conversion')
    cards = (build/'objects70/cards.h').read_text().splitlines()
    ids = [i for i, line in enumerate(cards) if line.startswith('{{')]
    shapes = [[tuple(map(int, item)) for item in re.findall(r'\{(\d+),(\d+),(\d+)\}', cards[i])]
              for i in ids]
    assert len(shapes) == 245
    lines = (build/'tree58.h').read_text().splitlines()
    base = next(i for i, line in enumerate(lines) if line.startswith('static const signed char root70[')) + 1
    levels = _rows(data, 'levels')
    free = _free_tiles(data)
    out = bytearray(288)
    hd_index = [255]*75
    textures, report, details = [], [], []
    for n, resident in enumerate(RESIDENT):
        bank = n*2
        group = [row for row in levels if int(row['bank']) == bank]
        counts = {170 + int(row['idx']): int(row['count']) for row in group}
        family = {170 + int(row['idx']): int(row['family']) for row in group}
        for kind in counts:
            native = [tuple(int(row[k]) for k in ('width', 'height', 'attr'))
                      for row in group if int(row['idx'])+170 == kind]
            assert native == shapes[kind] and obj.tiles(shapes, kind) <= free[bank]
        day = obj.decode(actors, bank, 0)
        table, aliases, index, used = _allocate(shapes, day, counts, free[bank], bank, resident)
        for kind in sorted(counts):
            raw = _read(data, f'build/actors/trees/art/{bank}_{family[kind]}.rgba', 64*64*4)
            old = _tile(day, shapes[kind][0])
            hi = detail84.high(raw, old, kind, bank)
            packed = obj.pack(hi)
            if len(old) < 64:
                assert hi.shape == (64, 32) and len(packed) == 1024
                hd_index[kind-170] = len(textures)
                textures.append(list(packed))
            details.append(dict(course_pair=bank, type=kind, source=family[kind], records=counts[kind],
                                initial=list(old.shape[::-1]), hd=list(hi.shape[::-1]),
                                stream=hd_index[kind-170] != 255, sha=obj.digest(packed)))
            shapes[kind] = [(w, h, (attr & 0xfc00) | table[aliases[kind, h]])
                            for w, h, attr in shapes[kind]]
            row = [_annotate(*item) for item in shapes[kind]]
            cards[ids[kind]] = '{' + ','.join('{%d,%d,%d}' % item for item in row) + '},'
        for night, original in enumerate((day, obj.decode(actors, bank, 1))):
            dst = _repack(original, free[bank], table, aliases, index)
            masks = tuple(_tile(dst, item) != 0 for k in counts for item in shapes[k])
            if not night:
                day_masks = masks
                edits = _refresh(lines, base, shapes, dst, counts)
            else:
                assert all(np.array_equal(a, b) for a, b in zip(masks, day_masks, strict=True))
            for j, size in enumerate(obj.CHUNKS):
                struct.pack_into('<I', out, 4*(4*(bank+night)+j), len(out))
                out.extend(obj.compress(dst[4096*j:4096*j+size]))
            assert obj.decode(out, bank, night) == dst
            report.append(dict(bank=bank, night=night, records=sum(counts.values()), extra=512,
                               slots=used, free=len(free[bank]), anchor_changes=edits,
                               shared={str(k): v[0] for k, v in aliases.items() if k != v}))
    assert len(textures) == 59 and len(details) == 75
    leaves = ('static const u8 leafKey9[75]=' + _literal(hd_index) +
              ';\nstatic const u8 leafTex9[59][1024] __attribute__((aligned(4)))=' +
              _literal(textures) + ';\n')
    outputs = {
        'r17/world_actors.bin': out,
        'objects70/cards.h': ('\n'.join(cards) + '\n').encode('ascii'),
        'tree58.h': ('\n'.join(lines) + '\n').encode('ascii'),
        'leaves9.h': leaves.encode('ascii'),
        'mesh62.h': _wire_header(build).encode('ascii'),
        'forest9.h': _forest_header(build, lines[base:base+150]).encode('ascii'),
    }
    for name, digest in EXPECTED.items():
        if hashlib.sha256(outputs[name]).hexdigest() != digest:
            raise ValueError('Unexpected foliage conversion output: ' + name)
    for name, content in outputs.items():
        (build/name).write_bytes(content)
    return dict(old=len(actors), new=len(out), delta=len(out)-len(actors),
                sha256=obj.digest(out), records=sum(d['records'] for d in details),
                banks=report, art=details)
