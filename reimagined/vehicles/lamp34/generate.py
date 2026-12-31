"""Build the R34 rear-light masks and losslessly repack the old Trueno."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import sys
import tempfile

sys.dont_write_bytecode = True
from bank import Bank, records

HERE = Path(__file__).resolve().parent
KEEP = 63
DIRECT, WIDE, NIBBLE = 180, 20, 46


def align(data):
    data.extend(bytes(-len(data) % 4))
    return len(data)//4


def lamp_runs(rows):
    # The low 12 bits move from the previous run's last pixel. Two bits give
    # 1..4 identical adjacent pixels; three six-bit indices are states 0,2,3.
    for pixels in rows:
        previous, result = 0, []
        for p, states in pixels.items():
            assert all(0 <= c < 48 for c in states)
            colours = tuple(KEEP if c == states[1] else c for c in (states[0], states[2], states[3]))
            assert colours != (KEEP,)*3
            d = p-previous
            if d == 1 and result and result[-1][2] == colours and result[-1][1] < 4:
                result[-1][1] += 1
            else:
                while d > 4095:
                    result.append([4095, 1, (KEEP,)*3])
                    d -= 4095
                result.append([d, 1, colours])
            previous = p
        yield [tuple(op) for op in result]


def packed(d, n, c):
    assert 0 <= d <= 4095 and 1 <= n <= 4
    return d | ((n-1) << 12) | (c[0] << 14) | (c[1] << 20) | (c[2] << 26)


def lamp_codes(rows):
    # A one-byte direct entry, two-byte entry with 8 or 4 variable bits,
    # or three-byte entry with a full low offset byte. Byte zero ends a pose.
    freq = Counter(op for row in rows for op in row)
    direct = dict(freq.most_common(DIRECT))
    remaining = {op: n for op, n in freq.items() if op not in direct}
    def rank(bits, cond):
        counts = Counter()
        for (d, n, c), weight in remaining.items():
            if cond(d, n, c):
                counts[(d >> bits, n, c)] += weight
        return counts
    wide = dict(rank(8, lambda d, n, c: d >= 16).most_common(WIDE))
    nibble = dict(rank(4, lambda d, n, c: (d >> 8, n, c) not in wide).most_common(NIBBLE*16))
    long = rank(8, lambda d, n, c: (d >> 8, n, c) not in wide and (d >> 4, n, c) not in nibble)
    assert (len(direct), len(wide), len(nibble)) == (DIRECT, WIDE, NIBBLE*16)
    assert len(long) <= (255-DIRECT-WIDE-NIBBLE)*256
    table = bytearray(4)
    for group, bits in ((direct, 0), (wide, 8), (nibble, 4), (long, 8)):
        for j, (d, n, c) in enumerate(group):
            group[d, n, c] = j
            table.extend(struct.pack('<I', packed(d << bits, n, c)))
    codes = {}
    for op in freq:
        d, n, c = op
        if op in direct:
            code = [1+direct[op]]
        elif (d >> 8, n, c) in wide:
            code = [1+DIRECT+wide[d >> 8, n, c], d & 255]
        elif (d >> 4, n, c) in nibble:
            idx = nibble[d >> 4, n, c]
            code = [1+DIRECT+WIDE+(idx >> 4), (idx & 15)*16+(d & 15)]
        else:
            idx = long[d >> 8, n, c]
            code = [1+DIRECT+WIDE+NIBBLE+(idx >> 8), idx & 255, d & 255]
        codes[op] = bytes(code)
    return table, codes


def trueno_turns(bank):
    # Steering state is orthogonal to lighting in the original 4*53*17 asset.
    # Check the actual turned canvases again after packing (verify.py).
    frames = []
    for pose in range(53):
        assert all(bank.rows[53*k+pose][1:] == bank.rows[pose][1:] for k in range(4))
        before = bank.base(0, pose)
        for lock in range(-8, 9):
            after = bank.original(before.copy(), pose, 1, lock)
            ops, previous = [], 0
            for p in range(0, 10240, 2):
                if before[p:p+2] != after[p:p+2]:
                    ops.append(((p-previous) << 15) | (after[p+1] << 8) | after[p])
                    previous = p
            frames.append(tuple(ops))
    unique = dict.fromkeys(frames)
    freq = Counter(op for f in unique for op in f)
    assert len(freq) <= 252+3*256
    table, commands = bytearray(4), bytearray()
    keys = {}
    for k, (op, _) in enumerate(freq.most_common(), 1):
        table.extend(struct.pack('<I', op))
        keys[op] = bytes([k] if k < 253 else [253+((k-253) >> 8), (k-253) & 255])
    for f in unique:
        unique[f] = len(commands)
        commands.extend(b''.join(keys[op] for op in f)+b'\0')
    assert len(commands) < 65536
    return table, commands, [unique[f] for f in frames]


def pack(ref, dest):
    with ref.open('rb') as stream:
        frames = [f for _, _, _, _, rows in records(stream) for f in lamp_runs(rows)]
    assert len(frames) == 35*53
    lamps, codes = lamp_codes(frames)
    bank = Bank()
    steering, turns, wheel = trueno_turns(bank)
    data = bytearray(35*4+35*53*2)
    for model in range(35):
        base = len(data)
        struct.pack_into('<I', data, model*4, base)
        for pose in range(53):
            j = 53*model+pose
            struct.pack_into('<H', data, 35*4+2*j, len(data)-base)
            data.extend(b''.join(codes[op] for op in frames[j])+b'\0')
        assert len(data)-base < 65536
    lamp_table = align(data)
    data.extend(lamps)
    wheel_offsets = align(data)
    data.extend(struct.pack('<901H', *wheel))
    wheel_table = align(data)
    data.extend(steering)
    wheel_data = align(data)
    data.extend(turns)
    align(data)
    delta = len(data)-len(bank.trueno)
    assert delta <= 88*1024  # 2 KiB left for code, checked in the complete link.
    (dest/'lights.bin').write_bytes(data)
    # Independent centre-pose fixture for the mGBA screenshot test. Not linked.
    centres = bytearray(35*4)
    with ref.open('rb') as stream:
        for model, _, _, _, rows in records(stream):
            if model:
                struct.pack_into('<I', centres, 4*(model-1), len(centres))
                for p, states in rows[26].items():
                    centres.extend(struct.pack('<H4B', p, *states))
    struct.pack_into('<I', centres, 34*4, len(centres))
    (dest/'centres.bin').write_bytes(centres)
    constants = dict(LAMP_TABLE=lamp_table, TURN_OFFSETS=wheel_offsets,
                     TURN_TABLE=wheel_table, TURN_DATA=wheel_data,
                     WIDE_START=1+DIRECT, NIBBLE_START=1+DIRECT+WIDE,
                     LONG_START=1+DIRECT+WIDE+NIBBLE, LONG_INDEX=1+DIRECT+WIDE+16*NIBBLE)
    (dest/'offsets.h').write_text('// Generated by lamp34/generate.py. Table offsets in words.\n'
                                  + ''.join(f'#define {k}34 {v}u\n' for k, v in constants.items()), newline='\n')
    print(len(frames), 'poses,', sum(map(len, frames)), 'runs, max', max(map(len, frames)),
          'per pose,', len(data), 'bytes, delta', delta)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('native_root', type=Path)
    parser.add_argument('native_src', type=Path)
    parser.add_argument('--check', action='store_true', help='Verify the committed assets without replacing them')
    opt = parser.parse_args()
    from reference import render
    from verify import verify
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=sys.platform=='win32') as name:
        temp = Path(name)
        ref = temp/'reference.bin'
        render(opt.native_root, opt.native_src, temp, ref)
        pack(ref, temp)
        verify(temp, temp, ref)
        for filename in ('lights.bin', 'offsets.h', 'centres.bin', 'audit.csv'):
            fresh = (temp/filename).read_bytes()
            if opt.check:
                assert (HERE/filename).read_bytes() == fresh, filename
            else:
                (HERE/filename).write_bytes(fresh)


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Enable Python assertions')
    main()
