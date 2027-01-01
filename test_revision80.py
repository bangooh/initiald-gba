"""Small regression checks with generated data only."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import numpy as np
import rom
from landscape import bake, codec78, revision80, shoulder82


class TestRevision(unittest.TestCase):
    def test_builder_digest(self):
        config = (rom.HERE / 'builder/src/config.h').read_text()
        self.assertIn('#define ROM_SHA256 "' + rom.REFERENCE + '"', config)

    def test_title_digit(self):
        image = np.zeros((160, 240), dtype='<u2')
        for x in [12, 24]:
            image[152:157, x:x+3] = 0x7fdd
            image[153:156, x+1] = 0
        changed = revision80.label(image.tobytes())
        image[152:157, 24:27] = np.array([[1,0,1], [1,0,1], [1,1,1], [0,0,1], [0,0,1]]) * 0x7fdd
        self.assertEqual(image.tobytes(), changed)
        with self.assertRaises(ValueError):
            revision80.label(changed)

    def test_scenery_manifest(self):
        rows = {row['symbol']: row for row in rom.manifest('r75.csv')}
        expected = {'world_actors'} | {f'world_obj{i}' for i in range(18)}
        self.assertEqual(set(shoulder82.LINKED), expected)
        self.assertEqual(len(shoulder82.SOURCES), 20)
        for name, digest in shoulder82.LINKED.items():
            row = rows[name]
            key = row['path'].removeprefix('build/')
            self.assertEqual(shoulder82.SOURCES[key], row['sha256'])
            self.assertEqual(revision80.LINKED[name], digest)
            self.assertNotEqual(digest, row['sha256'])

    def test_scenery_invalid_cache(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'build' / next(iter(shoulder82.SOURCES))
            path.parent.mkdir(parents=True)
            path.write_bytes(b'invalid')
            with self.assertRaisesRegex(ValueError, 'cache mismatch'):
                shoulder82.read_sections(Path(tmp))
            self.assertEqual(path.read_bytes(), b'invalid')

    def test_scenery_marker_count(self):
        row = shoulder82.ROW.pack(0, 0, 0, 0, shoulder82.GROUND)
        blobs = [b'art', row * 4562] + [b''] * 17
        with patch.object(shoulder82, 'generate', return_value=blobs):
            data = shoulder82.read_sections(None)
            self.assertEqual(data['world_actors'], b'art')
            self.assertEqual(data['world_obj0'], blobs[1])
            blobs[1] += row
            with self.assertRaisesRegex(ValueError, 'verge contacts'):
                shoulder82.read_sections(None)

    def test_projection_tables_are_link_outputs(self):
        for header in ('hill1/optics.h', 'race16/optics.h'):
            self.assertFalse((rom.ENGINE / header).exists())
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for name in ('build/tour/lens.dat', 'build/race16/beamDepth.dat'):
                (root / name).parent.mkdir(parents=True)
                (root / name).write_bytes(b'')
            with self.assertRaisesRegex(ValueError, 'table length'):
                bake.generate(root)

    def test_tiles(self):
        data = np.random.default_rng(81).integers(0, 16, (128, 8, 8), dtype=np.uint8)
        raw = revision80.encode4(data)
        np.testing.assert_array_equal(revision80.decode4(raw), data)
        packed = codec78.compress(raw)
        self.assertEqual(len(packed) % 4, 0)
        self.assertEqual(codec78.decompress(b'head' + packed, 4), raw)

    @unittest.skipUnless(shutil.which('cc'), 'needs a host C compiler')
    def test_all_poses(self):
        source = """
        #include "engine/common51/turn80.h"
        #include <assert.h>
        #include <stdlib.h>
        int main(void){
            for (int a=0; a<=52; ++a) for (int b=0; b<=52; ++b){
                int x=track80(a,b);
                assert(0<=x && x<=52 && abs(x-a)<=3);
                assert(x==52-track80(52-a,52-b));
                assert((x-a)*(b-x)>=0);
                if (a!=b) assert(abs(b-x)<abs(b-a));
                if (abs(b-a)<=2) assert(x==b);
            }
            return 0;
        }
        """
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/'check'
            subprocess.run(['cc','-std=c11','-x','c','-','-I',str(rom.HERE),'-o',str(exe)],
                           input=source, text=True, check=True)
            subprocess.run([str(exe)], check=True)
