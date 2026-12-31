"""Build the rear-view patch against the validated player tiles."""
from pathlib import Path
import struct, re, numpy as np

def inputs(work):
    """Read only the staged player banks. Decode each tile before comparing its material."""
    global spin, rear, lights, offsets
    spin = np.fromfile(work / 'garage/wheels25/spin.bin', '<u4')
    rear = np.fromfile(work / 'spin44/rear.bin', '<u4')
    lights = (work / 'roof48/lights.bin').read_bytes()
    src = work / 'build/p23'
    data = (src / 'playerWords20.bin').read_bytes()
    lut = (src / 'playerQuad23.bin').read_bytes()
    stream = (src / 'playerArt20.bin').read_bytes()
    SHORT, EXPANDED, PALETTE = (64, 8192, (0, 1, 8, 9, 10, 11, 12, 18))
    table = (src / 'player23.h').read_text().split('playerPose20[35][53]={')[1].split('};')[0]
    offsets = [int(n) for n in re.findall('[0-9]+', table)] + [len(stream) // 2]
    assert len(offsets) == 1856

    def verify(entry, end):
        out = bytearray(10240)
        hi = entry * 2

        def word():
            nonlocal hi
            value = struct.unpack_from('<H', stream, hi)[0]
            hi += 2
            return value
        start = lo = hi + 2 * word()

        def byte():
            nonlocal lo
            value = stream[lo]
            lo += 1
            return value

        def lanes(keys):
            return b''.join((lut[k * 4:k * 4 + 4] for k in keys))
        while True:
            header = word()
            if not header:
                break
            dst = (header & 1023) * 16
            wide = header >> 15
            count = header >> 10 & 31
            assert count
            for _ in range(count):
                token = word() if wide else byte()
                tag = (token >> 1) + (128 if wide else 0)
                wide = token & 1
                if tag < 64 or tag >= 128:
                    key = tag if tag < 64 else tag - 128 + SHORT
                    if key < SHORT + EXPANDED:
                        block = data[16 * key:16 * key + 16]
                    else:
                        base = (SHORT + EXPANDED + key) * 8
                        y, x, t, z = struct.unpack_from('<4H', data, base)
                        block = lanes((x, y, z, t))
                elif tag < 96:
                    block = bytes([PALETTE[tag & 7]]) * (16 * (1 + (tag - 64 >> 3)))
                elif tag == 104:
                    a, b = (word() * 8, word() * 8)
                    block = data[a:a + 8] + data[b:b + 8]
                else:
                    assert tag < 104 or tag >= 112
                    base = word() * 8 if tag < 104 else None
                    block = lanes((word() if tag & 1 << j else byte() for j in range(2 if tag < 104 else 4)))
                    if base is not None:
                        part = data[base:base + 8]
                        block = part + block if tag < 100 else block + part
                assert len(block) % 16 == 0 and dst + len(block) <= len(out)
                out[dst:dst + len(block)] = block
                dst += len(block)
            assert not wide
        assert hi == start and lo + (lo & 1) == end * 2
        return out
    return verify

def protected(m, j):
    a = np.zeros(10240, bool)
    if m < 2:
        for cmd in spin[m * 954 + j:(m + 1) * 954:53].astype(int):
            i = cmd & 65535
            a[spin[i:i + (cmd >> 16)] >> 18] = 1
    else:
        cmd = int(rear[(m - 2) * 53 + j])
        i = cmd & 65535
        n = cmd >> 16
        a[rear.view('<u2')[2 * (i + n):2 * (i + n) + n] & 16383] = 1
    off = 4 * 1855 + 510 + struct.unpack_from('<I', lights, (m * 53 + j) * 4)[0]
    loc = -1
    while lights[off]:
        b = lights[off]
        off += 1
        if b == 255:
            l, v = lights[off:off + 2]
            off += 2
        else:
            l, v = lights[4 * 1855 + 2 * b:4 * 1855 + 2 * b + 2]
        loc += l
        if v != 255:
            a[loc] = 1
    return a

def compact(a):
    return np.concatenate([b.transpose(0, 3, 1, 4, 2, 5).ravel() for b in [a[:64].reshape(2, 4, 8, 2, 8, 8), a[64:].reshape(1, 2, 8, 4, 4, 8)]])

def peer(a):
    b = a.copy()
    s = (b >= 8) & (b < 16)
    b[s] = (b[s] - 5) * 16
    for c, k in [(29, 176), (30, 192), (39, 208)]:
        b[a == c] = k
    return b

def words(a, d):
    last = -1
    for off in (int(i) for i in np.flatnonzero(a != d)):
        while off - last > 1023:
            yield (1023 << 6)
            last += 1023
        yield ((off - last << 6) + int(d[off]))
        last = off

def arr(typ, name, values):
    return 'static const ' + typ + ' ' + name + '[' + str(len(values)) + '] __attribute__((aligned(4)))={\n' + ''.join((','.join((str(i) for i in values[j:j + 32])) + ',\n' for j in range(0, len(values), 32))) + '};\n'

def pack(work, scratch):
    """Restore the original pixels used by lamps, wheel overlays and animated glass."""
    verify = inputs(work)
    offsets_out = []
    data = []
    lut = peer(np.arange(64, dtype=np.uint8))
    for m in range(35):
        for j, (base, image) in enumerate(np.load(scratch / f'rear_{m}.npy')):
            n = m * 53 + j
            a, d = map(compact, [base, image])
            if verify(offsets[n], offsets[n + 1]) != a.tobytes():
                raise ValueError(f'Player render mismatch at model {m}, angle {j - 26}')
            guard = protected(m, j)
            lamp = np.isin(a, [29, 30, 31, 39]) | np.isin(d, [29, 30, 31, 39])
            glass = (a >= 16) & (a <= 21) & (d >= 16) & (d <= 21)
            keep = guard | lamp | glass
            d[keep] = a[keep]
            assert np.array_equal(a == 0, d == 0)
            offsets_out.append(len(data))
            data.extend(words(a, d))
            data.append(0)
            candidate = peer(a)
            at = -1
            for value in data[offsets_out[-1]:-1]:
                at += value >> 6
                if value & 63:
                    candidate[at] = lut[value & 63]
            assert np.array_equal(candidate, peer(d))
    content = '// 9 m 3D rebake. Differential coding against the original body tiles.\n'
    content += arr('unsigned int', 'pose9', offsets_out) + arr('unsigned char', 'dict9', lut)
    content += arr('unsigned short', 'patch9', data)
    (scratch / 'asset9.h').write_text(content)
