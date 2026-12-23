"""Synthetic invariants for the course skyline converter."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

import numpy as np

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from sky import convert, flock, mesh, ridge


class SkyTests(unittest.TestCase):
    def test_shared_dictionary(self):
        dictionary = {}
        first = convert.codes(b'aaaaaaaabbbb', dictionary)
        second = convert.codes(b'bbbbccccaaaa', dictionary)
        self.assertEqual(first, struct.pack('<3H', 0, 0, 1))
        self.assertEqual(second, struct.pack('<3H', 1, 2, 0))
        self.assertEqual(b''.join(dictionary), b'aaaabbbbcccc')

    def test_index_capacity(self):
        data = np.arange(65537, dtype='<u4').tobytes()
        with self.assertRaisesRegex(ValueError, '16 bits'):
            convert.codes(data, {})

    def test_short_track_and_tangent(self):
        with tempfile.TemporaryDirectory() as d:
            host = Path(d)
            (host / 'path').mkdir()
            for name, n in [('fly', 900), ('grp', 19)]:
                f = host / 'path' / f'k_ez1_crow_{name}.bin'
                f.write_bytes(struct.pack('<II', n, 3)+bytes(n*12))
            with self.assertRaisesRegex(ValueError, 'tangent'):
                flock.flight(host)
            f.write_bytes(f.read_bytes()[:-1])
            with self.assertRaisesRegex(ValueError, 'point count'):
                flock.flight(host)

    def test_bad_polygon_extent(self):
        with tempfile.TemporaryDirectory() as d:
            table = Path(d) / 'pol.tbl'
            table.write_bytes(struct.pack('<I', 0))
            data = bytearray(96)
            struct.pack_into('<I20xI', data, 0, 256, 192)
            header = b'NMZIP'+bytes(23)+struct.pack('<I', len(data))
            table.with_suffix('.bin.nz').write_bytes(header+zlib.compress(data))
            with self.assertRaisesRegex(ValueError, 'mesh header'):
                list(mesh.each(table))

    def test_ridge_tiles(self):
        # Encoded 8x8 blocks and their map must rebuild the original pixels.
        pixels = np.indices((64, 512)).sum(axis=0).astype('u1') % 7
        encoded, ids = ridge.encode(pixels, np.zeros((7, 16, 3)))
        packed = np.frombuffer(encoded, 'u1')
        book = np.stack([packed & 15, packed >> 4], axis=-1).reshape(256, 8, 8)
        decoded = book[ids].transpose(0, 2, 1, 3).reshape(64, 512)
        np.testing.assert_array_equal(decoded, pixels)


if __name__ == '__main__':
    unittest.main()
