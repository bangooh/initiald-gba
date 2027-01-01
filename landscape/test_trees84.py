"""Synthetic foliage tests. No converted art or ROM is needed."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest

import numpy as np
from PIL import Image

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from landscape import detail84, roots, shoulder82, trees84


class FoliageTests(unittest.TestCase):
    @staticmethod
    def card():
        y, x = np.indices((64, 64))
        alpha = (x-30)**2 + (y-27)**2 < 26**2
        alpha[40:61, 28:33] = True
        return Image.fromarray(np.stack((4*x, 4*y, 2*(x+y), alpha*255), axis=-1).astype('u1'))

    def test_detail_keeps_bark_and_silhouette(self):
        image = self.card()
        mask = roots.mip(image, 16, 32).astype('u1')
        kind = 171
        amount = shoulder82.TARGETS[0][kind]
        geometry = shoulder82.stem(mask, kind, amount)
        old = shoulder82.stem(mask*8, kind, amount)
        result = detail84.high(image.tobytes(), old, kind, 0)
        self.assertEqual(result.shape, (64, 32))
        expanded = old.repeat(2, 0).repeat(2, 1)
        bark = (geometry > 1).repeat(2, 0).repeat(2, 1)
        self.assertTrue(bark.any())
        np.testing.assert_array_equal(result[bark], expanded[bark])
        np.testing.assert_array_equal(result != 0, expanded != 0)
        np.testing.assert_array_equal(result[-2:], expanded[-2:])
        self.assertEqual(len(shoulder82.pack(result)), 1024)

    def test_large_card_is_independent_and_verified(self):
        image = self.card()
        old = roots.mip(image, 64, 64).astype('u1') * 7
        result = detail84.high(image.tobytes(), old, 178, 2)
        np.testing.assert_array_equal(result, old)
        self.assertFalse(np.shares_memory(result, old))
        old[0, 0] = 7
        with self.assertRaisesRegex(ValueError, 'silhouette'):
            detail84.high(image.tobytes(), old, 178, 2)

    def test_reservations_span_both_times_of_day(self):
        with tempfile.TemporaryDirectory() as tmp:
            data = Path(tmp)
            (data/'build/objects70').mkdir(parents=True)
            (data/'build/objects70/slots.csv').write_text(
                'bank,slot,category\n1,600,people\n0,601,trees\n0,p3,trees\n')
            (data/'sign63').mkdir()
            (data/'sign63/tiles.bin').write_bytes(struct.pack('<BHH', 0, 602, 64) + bytes(64))
            (data/'sign63/tiny64.bin').write_bytes(struct.pack('<BHH', 1, 604, 32) + bytes(32))
            free = trees84._free_tiles(data)
            self.assertEqual(free[0].intersection(range(600, 605)), {601})
            self.assertTrue(set(range(600, 605)) <= free[2])

    def test_page_boundary(self):
        self.assertEqual(trees84._annotate(32, 32, 560)[2] >> 12, 2)
        self.assertEqual(trees84._annotate(32, 32, 561)[2] >> 12, 6)
        self.assertEqual(trees84._annotate(32, 32, 640)[2] >> 12, 0)


if __name__ == '__main__':
    unittest.main()
