"""Small geometry and affine regressions without disc data or bundled scenery."""
from pathlib import Path
import sys
import tempfile
import unittest

import numpy as np
from PIL import Image

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from landscape import convert, roots, terrain


class LandscapeTests(unittest.TestCase):
    def test_cut_planes_separate_wire_from_wall(self):
        # The road points along +X. A vertical triangle stands 3 m to the right.
        p = np.array([[0., 0., 0.], [2., 0., 0.]])
        u = np.array([0., 2.])
        rims = np.full((3,2), 2.)
        tri = np.array([[[-1., 1., 3.], [3., 1., 3.], [1., 3., 3.]]])
        mesh = (tri, np.array([True]), np.array([True]))
        bank, fence = terrain.trace(mesh, p, u, rims)
        self.assertEqual(bank.shape, (5, 2, 2))
        self.assertFalse(bank.any())
        self.assertFalse(fence[:, 0].any())
        self.assertEqual(fence[:3, 1].tolist(), [64, 128, 64])
        self.assertFalse(fence[3:].any())
        bank, fence = terrain.trace((tri, mesh[1], ~mesh[2]), p, u, rims)
        self.assertFalse(fence.any())
        self.assertTrue((bank[:, 1] == 32).all())
        self.assertFalse(bank[:, 0].any())

    def test_weld_duplicate_vertices(self):
        first = np.array([[0., 0., 0.], [0., 1., 0.], [1., 0., 0.]])
        vertices = np.concatenate((first, first + .0001, first + 2))
        groups = list(terrain.islands(vertices, np.arange(9).reshape(-1, 3)))
        self.assertEqual(sorted(len(g[0]) for g in groups), [1, 2])

    def test_tree_contact_and_reflection(self):
        tile = np.zeros((32, 16), bool)
        tile[:, 8] = True
        self.assertEqual(roots.last_row(tile, 32, False), ([0], -1))
        self.assertEqual(roots.last_row(tile, 32, True), ([-1], -1))
        for target in (22, 33, 48, 64):
            for flip in (False, True):
                xs, y = roots.last_row(tile, target, flip)
                self.assertTrue(xs)
                self.assertLessEqual(abs(y), 2)

    def test_unusable_mip_rejected(self):
        image = Image.new('RGBA', (16, 16))
        with self.assertRaisesRegex(ValueError, 'Empty'):
            roots.silhouette(image, 8, 8)
        with self.assertRaisesRegex(ValueError, 'Empty'):
            roots.mip(image, 8, 8)

    def test_seam_planes(self):
        values = roots.seams()
        self.assertTrue((values[:, 64, 7, :] == 255).all())
        self.assertTrue((values[:, 0, 7, :] == 0).all())
        for view in values:
            self.assertTrue((np.diff(view[20, 14].astype(int)) >= 0).all())
            np.testing.assert_array_equal(view[20, 14], view[27, 0, ::-1])

    def test_existing_outputs_untouched(self):
        with tempfile.TemporaryDirectory() as d:
            output = Path(d)
            convert.save(output, {'build/sample': b'first'})
            convert.save(output, {'build/sample': b'first'})
            with self.assertRaises(FileExistsError):
                convert.save(output, {'build/new': b'new', 'build/sample': b'second'})
            self.assertEqual((output/'build/sample').read_bytes(), b'first')
            self.assertFalse((output/'build/new').exists())


if __name__ == '__main__':
    unittest.main()
