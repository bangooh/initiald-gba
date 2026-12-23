"""Read the unchanged R20 OBJ bank and the original R21T overlay bank."""
import re
import struct
from pathlib import Path


class Bank:
    def __init__(self):
        art = Path('garage/render')
        self.body = (art/'player.bin').open('rb')
        self.poses = [list(map(int, row.split(','))) for row in
                      re.findall(r'\{([0-9,]+)\}', (art/'player.h').read_text())]
        assert len(self.poses) == 35 and all(len(row) == 53 for row in self.poses)
        self.trueno = (art/'trueno.bin').read_bytes()
        self.rows = list(struct.iter_unpack('<18I', self.trueno[:4*53*72]))

    def base(self, model, pose):
        self.body.seek(self.poses[model][pose])
        data = bytearray(10240)
        while True:
            addr, n = struct.unpack('<HH', self.body.read(4))
            if not n:
                return data
            assert addr+4*n <= len(data)
            data[addr:addr+4*n] = self.body.read(4*n)

    def original(self, data, pose, lights, lock):
        row = self.rows[53*lights+pose]
        for p in ([row[0]] if lights != 1 else [])+([row[9+lock]] if lock else []):
            pos = p*4
            while True:
                addr, n = struct.unpack_from('<HH', self.trueno, pos)
                if not n:
                    break
                pos += 4
                assert addr+4*n <= len(data)
                data[addr:addr+4*n] = self.trueno[pos:pos+4*n]
                pos += 4*n
        return data


def records(stream):
    for model in range(35):
        high, total, count = struct.unpack('<III', stream.read(12))
        rows = []
        for _ in range(53):
            n, = struct.unpack('<H', stream.read(2))
            keys = struct.unpack('<'+str(n)+'H', stream.read(2*n))
            assert all(0 <= x < 10240 for x in keys)
            assert list(keys) == sorted(set(keys))
            rows.append(dict(zip(keys, struct.iter_unpack('<BBBB', stream.read(4*n)))))
        assert sum(map(len, rows)) == count
        yield model, high, total, count, rows
    assert stream.read(1) == b''
