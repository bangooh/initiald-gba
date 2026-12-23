"""Synthetic checks for the supplementary Tour converters. No GD is required."""
import hashlib
from pathlib import Path
import sys
import tempfile
import unittest

import numpy as np

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from extras import announce, bake, challenger, convert, lettering, road


class ExtrasTests(unittest.TestCase):
    def test_nibble_runs(self):
        packet = bytearray()
        data = bytes([1]*3+[2]*4+[3]*19+[4]*20+[5]*41+[6])
        self.assertEqual(bake.encode(packet, data), 0)
        nibbles = iter(v for x in packet for v in (x & 15, x >> 4))
        restored = bytearray()
        while len(restored) < len(data):
            n = next(nibbles)
            if n == 15:
                ink, run = next(nibbles), next(nibbles)+4
                restored.extend([ink]*run)
            else:
                restored.append(n)
        self.assertEqual(restored, data)
        self.assertEqual(list(nibbles), [0])
        with self.assertRaises(ValueError):
            bake.encode(packet, bytes([15]))

    def test_no_partial_inputs(self):
        with self.assertRaises(ValueError):
            bake.convert(bytes(1024), b"")
        with self.assertRaises(ValueError):
            announce.generate(None, bytes(23))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            hud = root/"build/r17"
            hud.mkdir(parents=True)
            (hud/"taArt.bin").write_bytes(bytes(24))
            with self.assertRaisesRegex(ValueError, "palette bank"):
                convert.hud_art(None, root)

    def test_banner_edge_filter(self):
        source = np.array([[[20,40,60,0],[180,200,220,255]]], dtype=np.uint8)
        uv = np.array([.25,.5,.75,1.25,1.75])
        colors = challenger.sample(source,uv,np.zeros(len(uv)))
        np.testing.assert_array_equal(colors[0],source[0,0])
        np.testing.assert_array_equal(colors[1],source.mean((0,1)))
        np.testing.assert_array_equal(colors[2],source[0,1])
        np.testing.assert_array_equal(colors[3:],colors[[2,0]])

    def test_font_and_obj_budget(self):
        data, header, palette = lettering.letters()
        self.assertEqual(len(palette), 64)
        self.assertIn(f"#define HSIZE {len(data)}",header)
        self.assertEqual(hashlib.sha256(data).hexdigest(),
                         "8b98fbea1d10837a598ee3b0fa4ec64196462ae597a9995b2f9ca152450c8336")

    def test_road_ramp_cutoff(self):
        tiles = np.zeros((256,8,8), dtype=np.uint8)
        tiles[0].flat[:20] = 3
        tiles[1].flat[:21] = 3
        texture = np.full((64,64,3), 112, dtype=np.uint8)
        surface, median = road.patch(texture, tiles.tobytes())
        rendered = np.frombuffer(surface, "u1").reshape(256,64)
        self.assertTrue((rendered[0,:20]==3).all())
        self.assertTrue((rendered[1,:21]==road.RAMP[4]).all())
        self.assertFalse(rendered[1,21:].any())
        np.testing.assert_array_equal(median, [112,112,112])


if __name__ == "__main__":
    unittest.main()
