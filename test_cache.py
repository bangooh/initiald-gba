"""No game data or compiler needed for stage reuse tests."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, patch

import stage_cache
import tour
from chassis import convert as chassis


class ReuseTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.old, self.new = self.root / 'old', self.root / 'new'
        self.old.mkdir()
        self.new.mkdir()
        self.identity = {'image': 'a', 'volume': 'b', 'program': 'c', 'files': 'd'}
        self.data = self.old / 'Tour'
        self.data.mkdir()
        (self.data/'sub').mkdir()
        (self.data/'a').write_bytes(b'abcd')
        (self.data/'sub/b').write_bytes(b'efgh')
        self.records = stage_cache.entries(self.data)
        self.index = self.old/'conversion.json'
        self.save_index()
        self.pins = patch.dict(stage_cache.EXPECTED, {'sample': stage_cache.fingerprint(self.records)})
        self.pins.start()
        self.addCleanup(self.pins.stop)

    def save_index(self):
        self.index.write_text(json.dumps(dict(version=stage_cache.VERSION, input=self.identity,
                                              stages={'sample': self.records})))

    def try_cache(self, expect, identity=None):
        cache = stage_cache.Conversion(self.new, self.old, identity or self.identity)
        def generate():
            self.assertFalse(list(cache.root.iterdir()), 'partial restore')
            (cache.root/'a').write_bytes(b'abcd')
            (cache.root/'sub').mkdir()
            (cache.root/'sub/b').write_bytes(b'efgh')
        command = Mock(side_effect=generate)
        cache.run('sample', command)
        self.assertEqual(cache.mode['sample'], 'reused' if expect else 'generated')
        if expect:
            command.assert_not_called()
            self.assertEqual(stage_cache.entries(cache.root), self.records)
        else:
            command.assert_called_once_with()
            self.assertEqual((cache.root/'sub/b').read_bytes(), b'efgh')

    def test_only_pinned_outputs(self):
        (self.data/'extra.h').write_bytes(b'no')
        (self.old/'release').mkdir()
        (self.old/'release/file.gba').write_bytes(b'no')
        self.try_cache(True)
        self.assertFalse((self.new/'release').exists())

    def test_changed_volume(self):
        self.try_cache(False, dict(self.identity, volume='other'))

    def test_changed_file_and_forged_index(self):
        (self.data/'a').write_bytes(b'evil')
        self.records = stage_cache.entries(self.data)
        self.save_index()
        self.try_cache(False)

    def test_truncated_json(self):
        self.index.write_bytes(b'{"input"')
        self.try_cache(False)

    def test_bit_flip_in_second_file(self):
        (self.data/'sub/b').write_bytes(b'efgi')
        self.try_cache(False)
        self.assertEqual((self.data/'sub/b').read_bytes(), b'efgi')

    def test_missing_file(self):
        (self.data/'sub/b').unlink()
        self.try_cache(False)

    def test_linked_folder(self):
        (self.data/'sub').rename(self.root/'other')
        try:
            (self.data/'sub').symlink_to(self.root/'other', target_is_directory=True)
        except OSError as exc:
            if getattr(exc, 'winerror', None) == 1314:
                self.skipTest('symlink privilege required on Windows')
            raise
        self.try_cache(False)

    def test_overwrite_by_a_later_stage(self):
        cache = stage_cache.Conversion(self.new, self.old, self.identity)
        cache.run('sample', self.fail)
        with self.assertRaisesRegex(ValueError, 'earlier output'):
            cache.run('other', lambda: (cache.root/'a').write_bytes(b'xxxx'))

    def test_intermediate_mismatch_stops_before_later_reuse(self):
        cache = stage_cache.Conversion(self.new, self.old, self.identity)
        with patch.dict(stage_cache.EXPECTED, {'earlier': '0'*64}):
            with self.assertRaisesRegex(ValueError, 'Unexpected stage'):
                cache.run('earlier', lambda: (cache.root/'course.json').write_bytes(b'{}'))
        self.assertFalse((cache.root/'a').exists())

    def test_unpinned_stage_drops_later_cache(self):
        cache = stage_cache.Conversion(self.new, self.old, self.identity)
        cache.run('unlisted', lambda: (cache.root/'course.json').write_bytes(b'{}'))
        self.assertEqual(cache.index, {})

    def test_unrecognized_disc_cannot_use_a_cache(self):
        inv = dict(input={'name':'test.chd'}, files=[], file_count=0)
        with patch('tour.inventory', return_value=inv), patch('stage_cache.read_index') as read:
            result = tour.convert(self.root/'sample.chd', self.new, link=True, reuse=self.old)
            read.assert_not_called()
        self.assertFalse(result['rom_built'])
        self.assertFalse((self.new/'Tour').exists())


class ProjectionTests(unittest.TestCase):
    def test_axle_pairs_are_symmetric_when_straight(self):
        left = chassis.contact(-4100, -2900, 0, 1)
        right = chassis.contact(-4100, 2900, 0, 1)
        self.assertEqual(left, (-right[0], right[1]))

    def test_truncated_table(self):
        with self.assertRaisesRegex(ValueError, '35 car'):
            chassis.shapes('shapes21[35]={\n{4500,-4300,2900,3000,0,0,0,0,0,0,0},\n};')


if __name__ == '__main__':
    unittest.main()
