"""Regression tests for the private input boundary and the GBA linker."""
import hashlib
import json
from pathlib import Path
import re
import struct
import tempfile
import unittest
from unittest.mock import patch

import rom
import tour


class BuildTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.parent = Path(tmp.name)

    def test_manifest_assembly(self):
        lines = rom.assemble(rom.manifest('r75.csv'))
        self.assertEqual(lines.count('.incbin '), 268)
        self.assertEqual(lines.count('FLASH1M_V103'), 1)
        self.assertEqual(len(set(re.findall(r'^([A-Za-z0-9_]+): \.incbin', lines, re.M))), 268)
        self.assertIn('columns42: .incbin "ride42/surfaces.bin",768,3710', lines)
        self.assertIn('strip42: .incbin "ride42/surfaces.bin",4478,20507', lines)
        self.assertEqual(len(rom.manifest('inputs.csv')), 72)

    def test_data_excluded_from_engine(self):
        forbidden = {r['path'] for r in rom.manifest('inputs.csv') + rom.manifest('r75.csv')}
        for p in rom.ENGINE.rglob('*'):
            if p.is_file():
                self.assertFalse(p.is_symlink())
                self.assertIn(p.suffix, ('.c','.h','.s','.S','.ld'))
                name = p.relative_to(rom.ENGINE).as_posix()
                self.assertNotIn(re.sub('^config/', 'build/', name), forbidden)
                self.assertNotIn(b'\x00', p.read_bytes())

    def test_bad_manifest(self):
        with patch.object(rom, 'HERE', self.parent):
            for entry in ('../parent', 'bad"name', '/etc/test', 'a\\b'):
                (self.parent/'bad').write_text('path,size,sha256\n'+entry+',1,'+'a'*64+'\n')
                with self.assertRaises(ValueError):
                    rom.manifest('bad')

    def test_all_missing_stops_before_compiler(self):
        with patch('rom.compile_arm') as compiler:
            with self.assertRaisesRegex(ValueError, 'Incomplete'):
                rom.link(self.parent, self.parent/'out')
            compiler.assert_not_called()
        self.assertFalse((self.parent/'out').exists())

    def test_shared_bank_checks_trailing_bytes_and_offsets(self):
        path = self.parent / 'bank'
        parts = [b'abc', b'defg']
        rows = [dict(symbol=str(i), path='bank', offset=n, size=len(data),
                     sha256=hashlib.sha256(data).hexdigest())
                for i, (n, data) in enumerate(zip([0,3], parts))]
        path.write_bytes(b''.join(parts))
        self.assertEqual(rom.check(self.parent, rows)['counts']['match'], 2)
        path.write_bytes(b'abcDeFg')
        self.assertEqual(rom.check(self.parent, rows)['counts']['mismatch'], 1)
        path.write_bytes(b'abcdefg!')
        self.assertEqual(rom.check(self.parent, rows)['counts']['mismatch'], 2)

    def test_opaque_input_never_reuses_files(self):
        # A neighbouring directory that looks like an asset cache must be ignored.
        out = self.parent/'new'
        out.mkdir()
        (self.parent/'Tour').mkdir()
        inv = dict(input={'name':'test.chd'}, files=[], file_count=0)
        with patch('tour.inventory', return_value=inv), patch('tour.generate') as gen:
            result = tour.convert(self.parent/'test.chd', out, link=True)
            self.assertFalse(result['rom_built'])
            self.assertFalse(result['complete'])
            self.assertEqual(result['reason'], 'no_member_large_enough')
            self.assertEqual(result['directory_checks'], [])
            gen.assert_not_called()
        self.assertFalse((out/'release').exists())
        self.assertEqual(result, json.loads((out/'verification.json').read_text()))

    def test_wrong_compiler_version(self):
        with patch('rom.shutil.which', return_value='/test/zig'), patch('rom.command', return_value='0.13.0'):
            with self.assertRaisesRegex(ValueError, 'Zig'):
                rom.tools()

    def test_elf(self):
        # Minimal ARM ELF with one loadable segment and no game code or graphics.
        payload = b'\x00\x00\x00\xea' + bytes(188) + b'FLASH1M_V103'
        elf = bytearray(84)
        elf[:6] = b'\x7fELF\x01\x01'
        struct.pack_into('<H',elf,18,40)
        struct.pack_into('<I',elf,28,52)
        struct.pack_into('<HH',elf,42,32,1)
        struct.pack_into('<5I',elf,52,1,84,rom.BASE,rom.BASE,len(payload))
        elf.extend(payload)
        image, used = rom.cartridge(elf)
        self.assertEqual(used, len(payload))
        self.assertEqual(image[160:176], b'TOUR R75RED6B75E')
        self.assertEqual((sum(image[160:190])+25)&255, 0)
        self.assertEqual(len(image), 32 << 20)
        self.assertEqual(image[-1], 255)
        with self.assertRaises(ValueError):
            rom.cartridge(elf[:-1])
        struct.pack_into('<I',elf,64,rom.BASE+rom.SIZE-1)
        with self.assertRaises(ValueError):
            rom.cartridge(elf)


if __name__ == '__main__':
    unittest.main()
