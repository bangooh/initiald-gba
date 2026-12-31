"""Recover plate centres and column offsets from the verified player OBJ banks."""
import re
import struct

import numpy as np


def _decode(art, words, quads, start, end):
    """Read one player32 pose. Its command byte and halfword streams interleave."""
    hi = start
    lo = split = start + 2 * struct.unpack_from('<H', art, start)[0]
    hi += 2
    out = bytearray(128 * 80)

    def read(wide=True):
        nonlocal hi, lo
        if wide:
            hi += 2
            return struct.unpack_from('<H', art, hi - 2)[0]
        lo += 1
        return art[lo - 1]

    def lanes(ids):
        return b''.join(quads[i*4:i*4+4] for i in ids)

    while head := read():
        dest = (head & 1023) * 16
        wide = head >> 15
        for _ in range((head >> 10) & 31):
            token = read(wide)
            tag = (token >> 1) + 128 * wide
            wide = token & 1
            if tag < 64 or tag >= 128:
                key = tag if tag < 64 else tag - 64
                if key < 8256:
                    block = words[16*key:16*key+16]
                else:
                    b, a, d, c = struct.unpack_from('<4H', words, 8 * (8256 + key))
                    block = lanes((a, b, c, d))
            elif tag < 96:
                pixel = (0, 1, 8, 9, 10, 11, 12, 18)[tag & 7]
                block = bytes([pixel]) * (16 * (1 + (tag - 64) // 8))
            elif tag == 104:
                a, b = 8 * read(), 8 * read()
                block = words[a:a+8] + words[b:b+8]
            elif tag < 104 or tag >= 112:
                base = 8 * read() if tag < 104 else None
                block = lanes(read(tag & (1 << i)) for i in range(2 if tag < 104 else 4))
                if base is not None:
                    half = words[base:base+8]
                    block = half + block if tag < 100 else block + half
            else:
                raise ValueError('Unknown player strip')
            if len(block) not in (16, 32, 48, 64) or dest + len(block) > len(out):
                raise ValueError('Invalid player strip')
            out[dest:dest+len(block)] = block
            dest += len(block)
    if hi != split or lo + (lo & 1) != end:
        raise ValueError('Player stream boundary mismatch')
    # Reverse garage.render.make.compact, including the four bottom 32x16 sprites.
    pixels = np.frombuffer(out, 'u1')
    top = pixels[:8192].reshape(2, 2, 4, 8, 8, 8)
    feet = pixels[8192:].reshape(1, 4, 2, 4, 8, 8)
    return np.vstack([a.transpose(0, 2, 4, 1, 3, 5).reshape(-1, 128) for a in (top, feet)])


def _tilt(angle, dx):
    return round(np.sin(np.pi * angle / 128) * dx * .55)


def _centre(img, angle):
    # Search the entire canvas. The widest turns put the outer rim at x=7 or 120.
    width = round(16 - 6 * abs(angle) / 26)
    tilt = [_tilt(angle, i - width//2) for i in range(width)]
    found = []
    for match in re.finditer(b'(?=\x06{10})', img.T.tobytes()):
        x, top = divmod(match.start(), 80)
        y = top - tilt[0]
        if x+width > 128 or y+min(tilt) < 0 or y+max(tilt)+10 > 80:
            continue
        if all(img[y+t, x+i] == img[y+t+9, x+i] == 6 for i, t in enumerate(tilt)):
            found.append((x + width//2, y + 5))
    if len(found) != 1:
        raise ValueError(f'Expected one plate at angle {angle}, found {found}')
    return found[0]


def generate(build):
    bank = build / 'p23'
    art, words, quads = [(bank / (name + '.bin')).read_bytes()
                         for name in ('playerArt20', 'playerWords20', 'playerQuad23')]
    src = (bank / 'player23.h').read_text(encoding='ascii').split('playerPose20', 1)[1]
    rows = re.findall(r'\{([0-9,]+)\}', src)
    if len(rows) != 35 or any(row.count(',') != 52 for row in rows):
        raise ValueError('Expected 35 models with 53 views each')
    offsets = [2 * int(n) for row in rows for n in row.split(',')] + [len(art)]
    # The ride renderer indexes a band around the plate in each pose.
    # Enforce the strip bounds here so the GBA can use direct lookups.
    surfaces = (build.parent/'ride42'/'surfaces.bin').read_bytes()
    lines = ['// Generated from the player sprites. Pose 26 is straight ahead.',
             'static const unsigned char platePos[35][53][2] = {']
    for model in range(35):
        row = []
        for pose in range(53):
            i = 53 * model + pose
            img = _decode(art, words, quads, offsets[i], offsets[i+1])
            x, y = _centre(img, pose - 26)
            band = surfaces[4478 + struct.unpack_from('<H', surfaces, 768 + i*2)[0]]
            left = band & 15
            right = left + (band >> 4)
            if not (left*8 <= x-8 and x+7 < (right+1)*8 and 7 <= y <= 60):
                raise ValueError(f'Invalid driver plate bounds for model {model}, pose {pose}')
            row.append(f'{{{x},{y}}}')
        lines.append('    {' + ','.join(row) + '},')
    lines.extend(['};', 'static const signed char plateTilt[53][11] = {'])
    for angle in range(-26, 27):
        lines.append('    {' + ','.join(str(_tilt(angle, dx)) for dx in range(-5, 6)) + '},')
    lines.append('};')
    (build / 'plate_names.h').write_text('\n'.join(lines) + '\n', encoding='ascii', newline='\n')
