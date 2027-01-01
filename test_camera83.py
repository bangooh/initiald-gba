"""Small v0.8.4 regression tests without any game data."""
import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import pack83
import rom
import view83


class CameraBuildTests(unittest.TestCase):
    def test_preview_chunks_round_trip(self):
        blocks = [b"xyz" * 2000, bytes(range(256)) * 8, b"\x00" * 6400]
        packed = pack83.enc(blocks)
        self.assertEqual(len(packed) % 4, 0)
        for index, expected in enumerate(blocks):
            self.assertEqual(pack83.dec(packed, index), expected)

    def test_no_precomputed_vehicle_assets(self):
        for name in view83.EXPECTED:
            self.assertFalse((rom.ENGINE / "share46" / name).exists())
        self.assertEqual(len(view83.EXPECTED), 6)
        self.assertFalse((rom.ENGINE / "common51/table20.h").exists())

    def test_vehicle_set_is_checked_before_copy(self):
        with tempfile.TemporaryDirectory() as folder:
            stage = Path(folder)
            outputs = stage / "share46"
            outputs.mkdir()

            def simulate_render(command, **kwargs):
                for name in view83.EXPECTED:
                    (Path(command[-1]) / name).write_bytes(name.encode())

            expected = {n: hashlib.sha256(n.encode()).hexdigest() for n in view83.EXPECTED}
            with patch("view83.subprocess.run", side_effect=simulate_render):
                broken = dict(expected, **{"lowdata.h": "0" * 64})
                with patch.object(view83, "EXPECTED", broken):
                    with self.assertRaisesRegex(ValueError, "lowdata.h"):
                        view83.generate(stage, stage)
                self.assertFalse(list(outputs.iterdir()))
                with patch.object(view83, "EXPECTED", expected):
                    view83.generate(stage, stage)
                    with self.assertRaises(FileExistsError):
                        view83.generate(stage, stage)
                self.assertEqual(set(expected), {p.name for p in stage.rglob("*.h")})

    def test_rom_builder_identity(self):
        config = (rom.HERE / "builder/src/config.h").read_text()
        self.assertIn('#define ROM_VERSION "v0.8.4"', config)
        self.assertIn(rom.REFERENCE, config)
        self.assertEqual(rom.TARGET, "InitialD-GBA-v0.8.4.gba")

