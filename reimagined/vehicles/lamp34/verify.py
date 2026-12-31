"""Verify all 126,140 lighting, heading and steering combinations on the host."""
import csv
import ctypes as ct
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from bank import Bank, records

HERE = Path(__file__).resolve().parent
GUARD = b'\xfe'*16
FIELDS = ['model', 'upper_pixels', 'all_state_differences', 'selected_pixels',
          'frames', 'sha256_pose_lock_state_order']


def compile_test(assets, scratch):
    for filename in ('test.c', 'lamp.h'):
        shutil.copyfile(HERE/filename, scratch/filename)
    if assets != scratch:
        shutil.copyfile(assets/'offsets.h', scratch/'offsets.h')
    asm = scratch/'embed.s'
    note = '' if os.name == 'nt' else '.section .note.GNU-stack,"",%progbits\n'
    asm.write_text(f'''.section .rodata
.balign 4
.global truenoArt
truenoArt: .incbin "{(assets/'lights.bin').as_posix()}"
.balign 4
.global turnArt22
turnArt22: .incbin "garage/turn22/turn.bin"
{note}''')
    so = scratch/'test.so'
    pic = [] if os.name == 'nt' else ['-fPIC']
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', *pic, '-shared',
                    '-I.', str(scratch/'test.c'), str(asm), '-o', str(so)], check=True)
    dll = ct.CDLL(str(so))
    dll.readBody34.restype = dll.readTurn22.restype = None
    dll.readTurn22.argtypes = [ct.c_uint, ct.c_uint, ct.c_int, ct.c_void_p]
    dll.readBody34.argtypes = [ct.c_uint, ct.c_uint, ct.c_int, ct.c_uint, ct.c_void_p]
    return dll


def address(buf):
    return ct.addressof(ct.c_char.from_buffer(buf))


def wheel_pixels(spin, model, pose):
    touched = set()
    for group in range(18):
        off = (model*18*53 + group*53 + pose)*4
        word, = struct.unpack_from('<I', spin, off)
        start = (word & 65535)*4
        end = start + (word >> 16)*4
        assert end <= len(spin)
        for op, in struct.iter_unpack('<I', spin[start:end]):
            touched.add(op >> 18)
    return touched


def verify(assets, scratch, ref=None):
    dll = compile_test(assets, scratch)
    bank = Bank()
    spin = Path('garage/wheels25/spin.bin').read_bytes()
    summary = []
    if ref:
        file = ref.open('rb')
        source = records(file)
    else:
        with (assets/'audit.csv').open(newline='') as csvfile:
            expected = list(csv.DictReader(csvfile))
        source = [(int(row['model']), int(row['upper_pixels']), int(row['all_state_differences']),
                   int(row['selected_pixels']), [None]*53) for row in expected]
    for model, high, total, count, frames in source:
        assert model == len(summary)
        digest = hashlib.sha256()
        n = 0
        for pose, pixels in enumerate(frames):
            base = bank.base(model, pose)
            if pixels is not None:
                assert all(base[p] == c[1] for p, c in pixels.items())
                if model < 2:
                    assert not wheel_pixels(spin, model, pose).intersection(pixels)
                if not model:
                    for k in range(4):
                        reference = base.copy()
                        for p, c in pixels.items():
                            reference[p] = c[k]
                        assert bank.original(base.copy(), pose, k, 0) == reference
            buf = bytearray(GUARD+base+GUARD)
            ptr = address(buf)+len(GUARD)
            for lock in range(-8, 9):
                stock = base.copy()
                if model:
                    dll.readTurn22(model, pose, lock, address(stock))
                    if pixels is not None and lock:
                        # Test writes as well as colour differences. An unchanged
                        # neighbour in a halfword store could clobber a lamp.
                        marks = bytearray([255])*10240
                        dll.readTurn22(model, pose, lock, address(marks))
                        assert all(marks[p] == 255 for p in pixels), (model, pose, lock, 'turn overlap')
                for lights in range(4):
                    buf[16:-16] = base
                    dll.readBody34(model, pose, lock, lights, ptr)
                    assert buf[:16] == GUARD and buf[-16:] == GUARD
                    actual = buf[16:-16]
                    if model == 0:
                        assert actual == bank.original(base.copy(), pose, lights, lock), (pose, lock, lights)
                    elif lights == 1:
                        assert actual == stock, (model, pose, lock, 'stock')
                    elif pixels is not None:
                        full = stock.copy()
                        for p, c in pixels.items():
                            full[p] = c[lights]
                        assert actual == full, (model, pose, lock, lights)
                    digest.update(actual)
                    n += 1
        assert n == 53*17*4
        if not ref:
            assert expected[model][FIELDS[-1]] == digest.hexdigest(), model
            assert int(expected[model]['frames']) == n
        summary.append([model, high, total, count, n, digest.hexdigest()])
    assert len(summary) == 35
    if ref:
        file.close()
        with (assets/'audit.csv').open('w', newline='') as output:
            writer = csv.writer(output, lineterminator='\n')
            writer.writerow(FIELDS)
            writer.writerows(summary)
    print('lamp34:', sum(r[4] for r in summary), 'frames,',
          sum(r[3] for r in summary), 'selected positions,',
          sum(r[1] for r in summary), 'upper positions, 35 models verified')


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Enable Python assertions')
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name == 'nt') as name:
        verify(HERE, Path(name))
