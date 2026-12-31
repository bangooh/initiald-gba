"""Headlamp photometry for the 240x160 road.

Compose the light as a scrolling BG1 strip behind the affine asphalt. Its
upper eight map rows still hold the skyline. Rows 8..15 select 64 transverse
profiles, and the other 16 rows of each screen block store the tiles
themselves. An HBlank road window clips the two overlapping lamp lobes.
"""
import numpy as np
import struct

if __package__:
    from . import navigation
else:  # course/convert.py also runs as a standalone converter.
    import navigation


# Included angle of the fan in the road plane. The two lamp axes are 1.38 m apart.
FAN_ANGLE_DEG = 54.0
FAN_SLOPE = np.tan(np.radians(FAN_ANGLE_DEG / 2))


def _field(x, d, yaw):
    # Rotate the surface sample into the vehicle frame. A tilted footprint
    # can terminate on one side of a row before reaching the opposite edge.
    a = np.radians(yaw)
    across = x*np.cos(a)-d*np.sin(a)
    z = d*np.cos(a)+x*np.sin(a)
    def smooth(t):
        t = np.clip(t, 0., 1.)
        return t*t*(3.-2.*t)
    # The pivot sits 1.6 m behind the nose. Widen the soft edge from there,
    # retaining two bright spots near the car and a rounded far cutoff.
    distance = np.maximum(z - 1.6, 0.)
    beam = .51 + .132 * distance
    lobe = np.exp(-((across - .69) / beam)**2) + np.exp(-((across + .69) / beam)**2)
    lobe /= np.maximum(2 * np.exp(-(.69 / beam)**2), 1 + np.exp(-(1.38 / beam)**2))
    edge = .96 + FAN_SLOPE * distance
    spill = smooth((edge - np.abs(across)) / (.49 + .158 * distance))
    far = smooth((21.5 - np.hypot(z, 1.65 * across)) / 7.1)
    shade = (.51 + .49 * lobe) * spill * far * smooth((z - 1.5) / 1.4)
    return np.rint(np.clip(15 * shade, 0, 15)).astype('B')


def _pack(profiles, limit):
    # Don't exhaust the tile budget on texels beyond maximum camera pan.
    profiles[:, :48] = 0
    profiles[:, 464:] = 0
    t = profiles.reshape(8, 8, 64, 8).transpose(0, 2, 1, 3).reshape(-1, 8, 8).astype('i')
    # Put the brighter part of a tile in the same quadrant. Undo this
    # normalization for free using the GBA horizontal/vertical flip bits.
    fx = t[:, :, :4].sum((1, 2))>t[:, :, 4:].sum((1, 2))
    fy = t[:, :4, :].sum((1, 2))>t[:, 4:, :].sum((1, 2))
    t[fx] = t[fx, :, ::-1]
    t[fy] = t[fy, ::-1, :]
    flags = (fx*1024+fy*2048).reshape(8, 64)
    blocks = t.reshape(-1, 64)
    choices, remap = np.unique(blocks, axis=0, return_inverse=True)
    remap = remap.reshape(-1)
    if len(choices)>limit:
        # Keep the black tile, then preserve the most distinct shapes.
        # Bound memory to the chosen set of prototypes.
        chosen = np.empty(limit, 'i')
        nearest = np.full(len(choices), 1<<30, 'i')
        index = np.zeros(len(choices), 'i')
        pick = 0
        for i in range(limit):
            chosen[i] = pick
            diff = choices-choices[pick]
            sq = (diff*diff).sum(1, dtype='i')
            index[sq<nearest] = i
            np.minimum(nearest, sq, out=nearest)
            pick = nearest.argmax()
        choices = choices[chosen]
        remap = index[remap]
        # Refit each prototype to all its occurrences, retaining black.
        sums = np.zeros_like(choices)
        np.add.at(sums, remap, blocks)
        n = np.bincount(remap)[:, None]
        choices[1:] = ((sums+n//2)//n)[1:]
    err = abs(choices[remap]-blocks)
    return choices.astype('B').reshape(-1, 8, 8), remap.reshape(8, 64), flags, err.mean()


def headlights(build, intern):
    # R75 reserves 9440 bytes for the glyph tiles.
    hud_size = 9440
    start = (0xd000+hud_size-0x8000)//32
    available = np.array(list(range(544, 576))+list(range(608, 640))+list(range(start, 960)))
    assert hud_size%32 == 0 and len(available) >= 64
    # 512 pixels across, 64 nonuniform depth samples per view. Choose
    # finer sampling near the cutoffs and the top of the beam.
    pages = bytearray()
    depth = []
    for bumper in [False, True]:
        if bumper:
            r = np.r_[np.arange(5, 43), np.arange(43, 95, 2)][:, None]
            focal = 80/np.tan(1.07046854/2)
            d = 1+focal*.98/r
            sc = r/.98
        else:
            r = np.r_[np.arange(6, 30, .5), np.arange(30, 46)][:, None]
            focal = (80/np.tan(1.23336589/2))
            d = focal*1.68/r-4.60
            sc = 1.125*r/1.68
        # d is distance from the pivot along the road, not the car nose.
        depth.append(abs(40*d-np.arange(1024)).argmin(0).astype('B'))
        x = (np.arange(512)-255.5)/sc
        for yaw in range(-64, 65):
            patterns, indices, flags, err = _pack(_field(x, d, yaw), len(available))
            texels = patterns.ravel()
            raw = (texels[::2] | (texels[1::2]<<4)).tobytes().ljust(len(available)*32, b'\0')
            m = (available[indices]|flags|0xd000).astype('<u2')
            for i in (0, 1):
                pages.extend(m[:, 32*i:32*(i+1)].tobytes())
                pages.extend(raw[1024*i:1024*(i+1)])
            pages.extend(raw[2048:])

    if len(pages) != 258*3872:
        raise ValueError("Unexpected beam size")
    (build/'race16/beamDepth.dat').write_bytes(np.stack(depth).tobytes())
    heads = {}
    tails = {}
    maps = b''.join(pages[i:i+3072] for i in range(0, len(pages), 3872))
    extra = b''.join(pages[i+3072:i+3872] for i in range(0, len(pages), 3872))
    ids = intern(maps, 512, heads)+intern(extra, 800, tails)
    (build/'p23/beamPages.bin').write_bytes(ids)
    bank = b''.join(heads)
    src = bank+b''.join(tails)
    index, words = navigation.merge(struct.iter_unpack('<4I', src))
    refs = b''.join(struct.pack('<H', index[row]) for row in struct.iter_unpack('<4I', src))
    data = struct.pack('<%dI'%len(words), *words)
    if b''.join(data[4*k:4*k+16] for k, in struct.iter_unpack('<H', refs)) != src:
        raise ValueError('Beam table round-trip failed')
    out = build/'s31'
    out.mkdir(exist_ok=True)
    # Preserve the R75 section offsets. Only the headlight banks may differ
    # from v0.8.0, including when the packed dictionaries shrink.
    for name, blob, capacity in (
        ('beamMap23.bin', refs[:len(bank)//8], 66752),
        ('beamDict.bin', refs[len(bank)//8:], 13900),
        ('beamWords31.bin', data, 211480),
    ):
        if len(blob) > capacity:
            raise ValueError(f'{name} exceeds its R75 slot by {len(blob) - capacity} bytes')
        (out/name).write_bytes(blob.ljust(capacity, b'\0'))


def seams(build):
    # A 7-texel slope can cross two tiles. Keep the signed starting height
    # relative to *each* tile until after interpolation at pixel centres.
    # -9 and 22 also represent the constant all-opaque / all-empty extremes.
    a = np.arange(-9, 23)[:, None, None]
    slope = np.arange(-7, 9)[None, :, None]
    edge = np.rint(a+slope*(np.arange(8)+.5)/8).astype(int)
    jitter = np.array([0, -1, 0, 1, 0, -1, 1, 0])
    heights = np.stack([edge+jitter, edge]).clip(0, 8)
    mask = (np.arange(8)[:, None] >= heights[:, :, :, None, :]).astype('u1')*15
    packed = mask[..., ::2]|(mask[..., 1::2]<<4)
    (build/'mask59.dat').write_bytes(packed.tobytes())
    cuts = heights.min(-1) | ((8-heights.max(-1))<<4)
    with open(build/'cuts59.h', 'w', newline='\n')as f:
        f.write('static const u8 skyCut23[1024] __attribute__((used))={\n')
        for r in cuts.reshape(-1, 16):
            f.write(','.join(map(str, r))+',\n')
        f.write('};\n')
