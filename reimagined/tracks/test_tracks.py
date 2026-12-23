"""Small standalone checks for the Native course readers and palette reducer."""
import struct
import tempfile
import unittest
from pathlib import Path

import numpy as np
from PIL import Image

from extras.palette import _shades
from reimagined.tracks import native, routes


class TrackTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def test_path_requires_finite_coordinates_and_exact_length(self):
        f = self.root / 'data/courses/test_path.bin'
        f.parent.mkdir(parents=True)
        valid = struct.pack('<2I6f', 2, 3, 0, 1, 2, 4, 5, 6)
        f.write_bytes(valid)
        np.testing.assert_array_equal(routes.path(self.root, 'test'), [[0, 1, 2], [4, 5, 6]])
        for data in [valid[:-1], valid + bytes(4), valid[:-4] + struct.pack('<f', np.inf)]:
            f.write_bytes(data)
            with self.assertRaises(ValueError):
                routes.path(self.root, 'test')

    def test_texture_offsets_and_duplicate_ids(self):
        f = self.root / 'textures.idastex'
        header = struct.pack('<8sII', b'IDAS3T1', 1, 2)
        def entry(slot):
            return struct.pack('<4I', slot, 2, 1, 8) + bytes(range(8))
        f.write_bytes(header + entry(6) + entry(4))
        np.testing.assert_array_equal(native.textures(f)[4][0, 1], range(4, 8))
        for data in [header + entry(6) * 2, f.read_bytes() + b'x']:
            f.write_bytes(data)
            with self.assertRaises(ValueError):
                native.textures(f)

    def test_triangle_indices(self):
        f = self.root / 'mesh.idasmesh'
        head = struct.pack('<8sII12xI96x', b'IDAS3M1', 1, 1, 1)
        batch = struct.pack('<4xII72xI24x', 3, 3, 12)
        data = head + batch + bytes(44 * 3)
        f.write_bytes(data + struct.pack('<3I', 0, 1, 2))
        chunk, = native.chunks(f)
        self.assertEqual(chunk[0][0], 12)
        f.write_bytes(data + struct.pack('<3I', 0, 1, 3))
        with self.assertRaises(ValueError):
            list(native.chunks(f))

    def test_incremental_color_selection_preserves_ties(self):
        # Cross-check the linear-memory update against an all-pairs calculation.
        grid = np.indices((5, 5)).reshape(2, -1).T * 32
        tones = np.c_[grid, np.zeros(len(grid), int)]
        source = np.vstack([tones, tones[::2], tones[::4]]).reshape(5, 9, 3).astype('u1')
        rgb, ids, counts = np.unique(source.reshape(-1, 3), axis=0,
                                     return_inverse=True, return_counts=True)
        distances = ((rgb[:, None].astype(int) - rgb[None]) ** 2).sum(2)
        keep = [counts.argmax()]
        while len(keep) < 15:
            keep.append((distances[:, keep].min(1) * counts**.75).argmax())
        lookup = rgb[keep][distances[:, keep].argmin(1)]
        expected = lookup[ids].reshape(source.shape)
        np.testing.assert_array_equal(_shades(Image.fromarray(source)), expected)
