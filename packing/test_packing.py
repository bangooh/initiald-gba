"""Small fabricated records for the optional music renderer. No game data required."""
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

if __package__:
    from . import convert, menus
else:
    import convert
    import menus


class PackingTests(unittest.TestCase):
    def test_driver_identity(self):
        with self.assertRaisesRegex(ValueError, 'driver'):
            convert.ending_gain(bytes(32768))

    def test_gain_range(self):
        table = bytes(i*2 for i in range(128))
        driver = bytes(0x7eb0) + table
        with patch.object(menus, 'DRIVER', convert.digest(driver)):
            header = convert.ending_gain(driver)
        body = header.split(b'128]={\n')[1].split(b'};')[0]
        levels = [int(v) for v in body.split(b',') if v.strip()]
        self.assertEqual((len(levels), levels[0], levels[-1]), (128, 0, 32768))
        self.assertEqual(levels, sorted(levels))

    def test_source_identity(self):
        with tempfile.TemporaryDirectory() as d:
            native = Path(d)
            dest = native/'copy'
            (native/'src').mkdir()
            (native/'src/audio_peak_limiter.h').write_text('modified')
            with self.assertRaisesRegex(ValueError, 'Expected Reimagined'):
                menus.verify_code(native, dest)
            self.assertFalse(dest.exists())

    def test_no_unverified_headers(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaisesRegex(ValueError, 'Invalid input'):
                convert.pack_bank(Path(d), b'bad', b'unknown C code')
            self.assertFalse(list(Path(d).iterdir()))
        with self.assertRaisesRegex(ValueError, 'R75 audio mismatch'):
            convert.verify(convert.BANK_HEADER, b'unknown C code')

    def test_packet_extent(self):
        for sample in (b'', bytes(23), bytes(25)):
            with self.assertRaisesRegex(ValueError, 'Unaligned'):
                convert.pack_score(sample, [])

    def test_sequence_round_trip(self):
        # Uniform frequencies with context-dependent symbol order.
        tables = [{b: (8, ((b+11*i) % 256)*8) for b in range(256)} for i in range(7)]
        raw = bytes((17*i+31) % 256 for i in range(24*4))
        encoded = convert.pack_score(raw, tables)
        value = struct.unpack_from('<I', encoded)[0]
        data = bytearray()
        cursor, delta, last = 4, 0, 0
        for i in range(len(raw)):
            j = i % 24
            table = 4 if j == 0 else 5 if j == 1 else 0 if j == 2 else last >> 6
            code = ((value & 2047)//8 - 11*table) % 256
            value = (value >> 11)*8 + (value & 7)
            if value < (1 << 23):
                value = value*256 + encoded[cursor]
                cursor += 1
            if j == 1:
                delta = code = (code+delta) % 256
            data.append(code)
            last = code
        self.assertEqual(data, raw)
        self.assertEqual((cursor, value), (len(encoded), 1 << 23))


if __name__ == '__main__':
    unittest.main()
