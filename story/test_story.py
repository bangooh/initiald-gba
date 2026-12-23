"""Test the dialogue reader, card font and output checks using synthetic bytes."""
import csv
import hashlib
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from story import catalog, convert, dialog, ending


def synthetic(parts):
    block = bytearray(1024)
    struct.pack_into('<I', block, 0, catalog.BASE + 32)
    offset = 192
    for i, part in enumerate(parts):
        struct.pack_into('<I', block, 32+4*i, catalog.BASE + offset)
        block[offset:offset+len(part)] = part
        offset += len(part)+1
    return bytes(block)


class StoryTests(unittest.TestCase):
    def test_text_commands(self):
        data = synthetic([b'P_1', b'*ABC\nDEF', b'N', b'C_2', b'W_15', b'E'])
        self.assertEqual(dialog.compile22(dialog.tokens(data, 0)), b'ABC DEF\x01\x02\x02\x03\x03\x00')

    def test_bunta_alternate_branch_crosses_first_end(self):
        parts = [b'I', b'*LEFT', b'E', b'i', b'*RIGHT', b'E']
        data = synthetic(parts)
        self.assertEqual(dialog.tokens(data, 0), parts[:3])
        self.assertEqual(dialog.tokens(data, 0, branches=True), parts)

    def test_malformed_program_offsets(self):
        with self.assertRaisesRegex(ValueError, 'script address'):
            dialog.tokens(bytes(4), 0)
        with self.assertRaisesRegex(ValueError, 'token address'):
            dialog.tokens(synthetic([b'*NO END']), 0)
        with self.assertRaisesRegex(ValueError, 'outside'):
            catalog.string_at(bytes(16), 0, 0)
        with self.assertRaisesRegex(ValueError, 'outside'):
            convert.line(bytes(16), catalog.BASE)

    def test_glyphs(self):
        chars = ending.glyphs()
        for letter in 'From INITIAL D Arcade Stage Ver.3 PROJECT STAFF':
            width, *bits = chars[letter]
            self.assertEqual(len(bits), 7)
            self.assertLess(max(bits), 1 << width)

    def test_paint_white(self):
        paint = [(i, 31-i, 0) for i in range(8)]
        self.assertEqual(catalog.ramp((230,230,230), paint, paint), list(map(catalog.pack,paint)))

    def test_preflight_preserves_files(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            good = {'new.h': b'A', 'old.h': b'B'}
            with (root/'inputs.csv').open('w', newline='') as f:
                writer = csv.writer(f)
                writer.writerow(('path','sha256'))
                for name, data in good.items():
                    writer.writerow((name,hashlib.sha256(data).hexdigest()))
            out = root/'output'
            out.mkdir()
            (out/'old.h').write_bytes(b'keep')
            with patch.object(convert,'HERE', root/'story'):
                with self.assertRaisesRegex(ValueError,'differs'):
                    convert.write_verified(out, {'new.h': b'X'})
                with self.assertRaises(FileExistsError):
                    convert.write_verified(out, good)
            self.assertEqual((out/'old.h').read_bytes(), b'keep')
            self.assertFalse((out/'new.h').exists())


if __name__ == '__main__':
    unittest.main()
