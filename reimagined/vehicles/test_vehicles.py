"""Fast checks for stage boundaries, independent of the Native data files."""
import hashlib
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from reimagined import vehicles


class TestVehicles(unittest.TestCase):
    def test_target_ranges_cover_each_file(self):
        targets = vehicles.OUTPUTS
        self.assertEqual(len(targets), len(set(targets)))
        manifest = vehicles._manifest()
        for path in targets + vehicles.INPUTS:
            end = 0
            for offset, size, sha in manifest[path]:
                self.assertEqual(offset, end)
                self.assertGreater(size, 0)
                self.assertEqual(len(bytes.fromhex(sha)), 32)
                end += size
        for name in vehicles.ENGINE:
            self.assertTrue((vehicles.ROOT/'engine'/name).is_file(), name)

    def test_incomplete_stage_and_conflicts_leave_outputs_untouched(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            dest = root/'out'
            dest.mkdir()
            targets = ('first', 'second')
            digest = hashlib.sha256(b'ok').hexdigest()
            with patch.object(vehicles, '_manifest', return_value={
                key: [(0, 2, digest)] for key in targets
            }):
                (root/'first').write_bytes(b'ok')
                (root/'second').write_bytes(b'no')
                with self.assertRaises(ValueError):
                    vehicles._publish(root, dest, targets)
                self.assertFalse((dest/'first').exists())
                (root/'second').write_bytes(b'ok')
                (dest/'second').write_bytes(b'keep')
                with self.assertRaises(FileExistsError):
                    vehicles._publish(root, dest, targets)
                self.assertFalse((dest/'first').exists())
                self.assertEqual((dest/'second').read_bytes(), b'keep')
                (dest/'second').write_bytes(b'ok')
                self.assertEqual(vehicles._publish(root, dest, targets), targets)
                self.assertEqual((dest/'first').read_bytes(), b'ok')


if __name__ == '__main__':
    unittest.main()
