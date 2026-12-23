"""Run with python3 -B -m unittest discover -s audio, no GD required."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
import zlib

import numpy as np

if __package__:
    from . import convert, effects, voices, event_audio
else:
    import convert
    import effects
    import event_audio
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

    def test_stream_rounding(self):
        # Four interleaved FMA lanes, then pairwise horizontal addition.
        # An artificial ramp exercises fractional phases and both reflected edges.
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d)/('filter.exe' if os.name == 'nt' else 'filter')
            subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-ffp-contract=off',
                            convert.HERE/'stream_filter.cpp', '-o', exe], check=True)
            taps = convert.stream_taps()
            coeff = np.frombuffer(taps, '<f4').reshape(876, 72)
            ramp = ((np.arange(1225)*17) % 113 - 53).astype('<f4')
            raw = struct.pack('<I', len(ramp))+taps+ramp.tobytes()
            actual = np.frombuffer(convert.execute([exe], raw), '<f4')
            self.assertEqual(len(actual), 876)
            extended = np.concatenate((ramp[1:36][::-1], ramp, ramp[-37:][::-1]))
            for phase in (0, 3, 191, 542, 875):
                offset = phase*1225//876
                lanes = np.zeros(4, dtype='<f4')
                for k in range(72):
                    lanes[k%4] = float(lanes[k%4]) + float(extended[offset+k])*float(coeff[phase,k])
                self.assertEqual(actual[phase], (lanes[0]+lanes[1]) + (lanes[2]+lanes[3]))
            with self.assertRaises(subprocess.CalledProcessError):
                convert.execute([exe], raw[:-4])

    def test_a9_dry_bus(self):
        class Tone:
            pb = 0
            data = bytearray(144)

            def sequence(self, group, cue):
                return [(0, 0, 127)]

            def playback(self, pb):
                return 0, 22050, struct.pack('<4h', 32767, -32768, 0, 0)

            def sample(self, index):
                return None, 0, 3

        bank = Tone()
        bank.data[87] = 12
        bank.data[92] = bank.data[94] = 31
        bank.data[113] = 127
        mono = event_audio.dry(bank, 0, 0)
        self.assertEqual(mono.tolist(), [9, -1, -10623, -5312, 0, 5311])
        bank.data[86] = 5
        left = event_audio.dry(bank, 0, 0)
        bank.data[86] = 21
        right = event_audio.dry(bank, 0, 0)
        self.assertTrue(np.array_equal(left, right))
        self.assertLess(np.max(np.abs(left)), np.max(np.abs(mono)))
        bank.data[92] = 0
        with self.assertRaisesRegex(ValueError, 'envelope'):
            event_audio.dry(bank, 0, 0)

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
