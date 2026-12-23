"""Repack the R17 navigation tiles, with an exact round-trip of all source bytes."""
from collections import Counter, defaultdict
import struct

# The screen uses 4bpp pixels. The R17 input uses this fixed 2bpp subset.
COLOURS = (1, 4, 3, 15)


def expand(raw):
    return bytes(COLOURS[(v>>r)&3]|(COLOURS[(v>>(r+2))&3]<<4)
        for v in raw for r in (0, 4))


def check(test, message):
    if not test:
        raise ValueError(message)


def merge(sequences):
    # A tile can start at any halfword. Join matching row prefixes and
    # suffixes without creating cycles. No dictionary of tile offsets in ROM.
    groups = sorted(set(sequences))
    n = len(groups)
    starts = [True]*n
    ends = [None]*n
    head = list(range(n))
    tail = list(range(n))
    for k in range(len(groups[0])-1, 0, -1):
        buckets = defaultdict(list)
        for i, b in enumerate(groups):
            if starts[i]:
                buckets[b[:k]].append(i)
        for i, b in enumerate(groups):
            if ends[i]:
                continue
            options = buckets.get(b[-k:])
            if not options:
                continue
            at = -1
            if i == tail[options[-1]]:
                if len(options) == 1:
                    continue
                at = -2
            j = options.pop(at)
            ends[i] = (j, k)
            starts[j] = False
            tail[head[i]] = tail[j]
            head[tail[j]] = head[i]
    index = {}
    blob = []
    for i, ishead in enumerate(starts):
        if not ishead:
            continue
        k = 0
        while True:
            index[groups[i]] = len(blob)-k
            blob.extend(groups[i][k:])
            if not ends[i]:
                break
            i, k = ends[i]
    check(len(index) == n and all(tuple(blob[j:j+len(g)]) == g for g, j in index.items()),
        'invalid navigation row merge')
    return index, blob


def tile_bank(raw):
    check(len(raw)%16 == 0, 'invalid navigation dictionary')
    rows = {}
    seqs = [tuple(rows.setdefault(raw[j:j+4], len(rows)) for j in range(i, i+16, 4))
        for i in range(0, len(raw), 16)]
    offset, ids = merge(seqs)
    check(max(offset.values())<65536 and len(rows) <= 65536, 'tile index exceeds u16 range')
    # The 8-byte row pairs may share a word with their neighbours.
    # No change to page, tile or palette data at the VRAM destination.
    pairs = list(struct.iter_unpack('<2I', expand(b''.join(rows))))
    index, words = merge(pairs)
    check(max(index.values())<65536, 'navigation word offset exceeds u16')
    refs = [index[pairs[i]] for i in ids]
    return [offset[s] for s in seqs], struct.pack('<%dH'%len(refs), *refs), struct.pack('<%dI'%len(words), *words)


def encode(pages, defaults, locations):
    out = bytearray(len(pages)*2)
    known = {}
    for i, page in enumerate(pages):
        if page not in known:
            known[page] = len(out)//2
            mask = sum(1<<j for j, k in enumerate(page) if defaults[j] != k)
            out.extend(struct.pack('<I', mask))
            for j, k in enumerate(page):
                if mask>>j&1:
                    out.extend(struct.pack('<H', locations[k]))
        struct.pack_into('<H', out, i*2, known[page])
    return out


def reverse(output, pages, original):
    # Undo even the palette mapping. Checking expanded RGB alone could hide
    # confusion between source palette indices with similar colours.
    rows = (output/'navRows28.bin').read_bytes()
    rawdict = (output/'navDict.bin').read_bytes()
    base = (output/'navBase28.bin').read_bytes()
    def shrink(b):
        inv = {v:i for i, v in enumerate(COLOURS)}
        pairs = [inv[p&15]|(inv[p>>4]<<2) for p in b]
        return bytes(a|(b<<4) for a, b in zip(pairs[::2], pairs[1::2]))
    defaults = [shrink(base[j:j+32]) for j in range(0, len(base), 32)]
    source = [shrink(rows[j:j+8]) for j in range(0, len(rows)-4, 4)]
    seen = {}
    for name, expected in pages.items():
        bank = (output/(name+'.bin')).read_bytes()
        for i, page in enumerate(expected):
            pos = struct.unpack_from('<H', bank, i*2)[0]*2
            mask = struct.unpack_from('<I', bank, pos)[0]
            pos += 4
            for j, k in enumerate(page):
                if mask>>j&1:
                    off = struct.unpack_from('<H', bank, pos)[0]
                    pos += 2
                    if off not in seen:
                        keys = struct.unpack_from('<4H', rawdict, off*2)
                        seen[off] = b''.join(source[l] for l in keys)
                    tile = seen[off]
                else:
                    tile = defaults[j]
                check(tile == original[16*k:16*(k+1)], 'navigation round-trip mismatch')


def store(output, pages, original):
    locations, indices, colours = tile_bank(original)
    counts = [Counter() for _ in range(25)]
    for name, frames in pages.items():
        for frame in frames:
            for j, k in enumerate(frame):
                counts[j][k] += 1
    defaults = [counter.most_common(1)[0][0] for counter in counts]
    base = expand(b''.join(original[k*16:k*16+16] for k in defaults))
    for name, blob in [('navRows28', colours), ('navDict', indices), ('navBase28', base)]:
        (output/(name+'.bin')).write_bytes(blob)
    for name, frames in pages.items():
        out = encode(frames, defaults, locations)
        (output/(name+'.bin')).write_bytes(out)
    reverse(output, pages, original)
