"""Run with python3 -B -m unittest discover -s audio, no GD required."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
import zlib

if __package__:
    from . import convert, effects, voices
else:
    import convert
    import effects
    import voices


class TestConversion(unittest.TestCase):
    def test_control_rows(self):
        rows, index = voices.profiles()
        self.assertEqual((len(rows), len(index)), (181, 875))
        self.assertEqual(set(index), set(range(len(rows))))
        self.assertEqual(index[4*175], rows[35, 4, False])
        self.assertEqual(index[-35], rows[0, 4, False])

    def test_bad_stream(self):
        with self.assertRaisesRegex(ValueError, 'SPSD'):
            convert.song(b'not a valid header', False, None, None)
        with self.assertRaisesRegex(ValueError, 'SPSD'):
            convert.song(b'SPSD', False, None, None)

    def test_packed_bank(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d)/'bank.nz'
            fake = bytearray(128)
            fake[:4] = b'DTPK'
            struct.pack_into('<I', fake, 8, len(fake))
            struct.pack_into('<I', fake, 60, 64)
            struct.pack_into('<IHHII', fake, 68, 96 | (4 << 23), 2, 8, 0, 32)
            header = b'NMZIP'.ljust(28, b'\0') + struct.pack('<I', len(fake))
            path.write_bytes(header + zlib.compress(fake))
            bank = effects.Bank(path)
            self.assertEqual(bank.sample(0, loop=True), (bytes(32), 2, 8))
            with self.assertRaises(ValueError):
                bank.sample(0)
            with self.assertRaises(ValueError):
                bank.sample(1, loop=True)
            path.write_bytes(header + zlib.compress(fake + b'extra'))
            with self.assertRaises(ValueError):
                effects.Bank(path)

    def test_packet_roundtrip_silence(self):
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d)
            exe = folder/('encoder.exe' if os.name == 'nt' else 'encoder')
            subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17',
                            convert.HERE/'encode_music.cpp', '-o', exe], check=True)
            encoded = convert.execute([exe], bytes(2*44*2))
            self.assertEqual(encoded, (bytes([0, 1]) + bytes(22))*2)

    def test_decoded_planes(self):
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d)
            exe = folder/('decoder.exe' if os.name == 'nt' else 'decoder')
            subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17',
                            convert.HERE/'decode.cpp', '-o', exe], check=True)
            self.assertEqual(struct.unpack('<4h', convert.execute([exe], b'\x00\x88')),
                             (15, 29, -15, -30))
            with self.assertRaises(subprocess.CalledProcessError):
                convert.execute([exe], b'\0')


if __name__ == '__main__':
    unittest.main()
