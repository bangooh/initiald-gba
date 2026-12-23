"""Exercise both camera banks without importing any game data."""
from pathlib import Path
import tempfile
import unittest

import numpy as np

import rom
from course import lighting
from reimagined.tracks import routes


class HeadlightTests(unittest.TestCase):
    def test_fan_and_cutoff(self):
        self.assertEqual(lighting.FAN_ANGLE_DEG, 54)
        field = lighting._field
        self.assertGreater(field(.69, 3, 0), field(0., 3, 0))
        self.assertEqual(field(4., 5, 0), 0)
        self.assertGreater(field(4., 10, 0), 0)
        self.assertEqual(field(0., 10, 0), 15)
        self.assertGreater(field(0., 20, 0), field(4., 20, 0))
        self.assertEqual(field(0., 22, 0), 0)

    def test_opposite_steering_mirrors_the_beam(self):
        x = np.linspace(-16, 16, 129)
        distance = np.arange(2, 23)[:, None]
        for yaw in (0, 20, 45, 64):
            left = lighting._field(x, distance, yaw)
            right = lighting._field(x, distance, -yaw)
            np.testing.assert_array_equal(left, right[:, ::-1])

    def test_packed_rear_and_bumper_banks(self):
        rows = [r for r in rom.manifest('r75.csv') if r['symbol'].startswith('beam')]
        self.assertEqual(len(rows), 5)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for subdir in ('race16', 'p23'):
                (root/'build'/subdir).mkdir(parents=True)
            routes.lighting.headlights(root/'build', routes.intern)
            for item in rom.check(root, rows)['files']:
                self.assertEqual(item['status'], 'match', item['path'])
