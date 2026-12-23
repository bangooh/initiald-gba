"""Synthetic ISO 9660 / Joliet and GDI tests. No game or disc files required."""
import io
from pathlib import Path
import tempfile
import unittest
from unittest import mock

from disc import BLOCK, DiscError, open_disc

SAMPLE = bytes(range(254)) * 13


def pair(value, width=4):
    le = value.to_bytes(width, "little")
    return le + le[::-1]


def rec(name, sector, size, directory=False):
    line = bytearray(33 + len(name) + (len(name) % 2 == 0))
    line[0] = len(line)
    line[2:10] = pair(sector)
    line[10:18] = pair(size)
    line[25] = 2 if directory else 0
    line[28:32] = pair(1, 2)
    line[32] = len(name)
    line[33:33 + len(name)] = name
    return line


def image(lba=0, joliet=False, names=("TEXT.BIN;1",), bad_extent=False):
    data = bytearray(27 * BLOCK)

    def put(sector, blob):
        pos = sector * BLOCK
        data[pos:pos + len(blob)] = blob

    def volume(primary):
        descriptor = bytearray(BLOCK)
        descriptor[:7] = (b"\1" if primary else b"\2") + b"CD001\1"
        descriptor[80:88] = pair(27)
        descriptor[128:132] = pair(BLOCK, 2)
        if not primary:
            descriptor[88:91] = b"%/E"
        start = 20 if primary else 22
        root = rec(b"\0", lba + start, BLOCK, True)
        descriptor[156:190] = root
        put(16 if primary else 17, descriptor)
        codec = "ascii" if primary else "utf-16-be"
        folder = "HOSTFS" if primary else "HostFs"
        child = rec(folder.encode(codec), lba + start + 1, BLOCK, True)
        put(start, root + rec(b"\1", lba + start, BLOCK, True) + child)
        content = rec(b"\0", lba + start + 1, BLOCK, True) + rec(b"\1", lba + start, BLOCK, True)
        for name in (("FALLBACK;1",) if primary and joliet else names):
            content += rec(name.encode(codec), lba + (26 if bad_extent else 24), len(SAMPLE))
        put(start + 1, content)

    volume(True)
    if joliet:
        volume(False)
    put(18 if joliet else 17, b"\xffCD001\1")
    put(24, SAMPLE)
    return bytes(data)


def raw_cd(payload, header):
    out = bytearray()
    for i in range(0, len(payload), BLOCK):
        out.extend(bytes(header))
        out.extend(payload[i:i + BLOCK])
        out.extend(bytes(2352 - header - BLOCK))
    return out


class DiscTests(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.path = Path(t.name)

    def make(self, name, payload):
        p = self.path / name
        p.write_bytes(payload)
        return p

    def check(self, p, key="HOSTFS/TEXT.BIN"):
        with open_disc(p) as entries:
            self.assertEqual(list(entries), [key])
            size, reader = entries[key]
            self.assertEqual(size, len(SAMPLE))
            self.assertEqual(reader(), SAMPLE)
            out = io.BytesIO()
            reader.copy_to(out)
            self.assertEqual(out.getvalue(), SAMPLE)
        with self.assertRaises(DiscError):
            reader()

    def test_iso_and_modes(self):
        self.check(self.make("standalone.iso", image()))
        for lead in (16, 24):
            self.check(self.make("track.bin", raw_cd(image(lba=45000), lead)))

    def test_joliet_preferred_and_embedded(self):
        for base in (0, 0x800000):
            payload = bytearray(image(joliet=True, names=("menu 예제.bin;1",)))
            if base:
                payload[16 * BLOCK:17 * BLOCK] = bytes(BLOCK)
            p = self.path / "GAME.DAT"
            with p.open("wb") as writer:
                writer.seek(base)
                writer.write(payload)
            self.check(p, "HostFs/menu 예제.bin")

    def test_gdi_offsets(self):
        gdi = self.make("disc.gdi", b'3\n1 0 4 2352 boot.bin 0\n2 400 0 2352 t.raw 0\n'
                                    b'3 45000 4 2352 "data track.bin" 123\n')
        for lba in (0, 45000):
            self.make("data track.bin", bytes(123) + raw_cd(image(lba), 16))
            self.check(gdi)

    def test_unsafe_paths_and_duplicates(self):
        for names in (("../test",), ("bad\\name",), ("C:bad",), ("..",),
                      ("FILE;1", "file;2")):
            with self.subTest(names=names), self.assertRaises(DiscError):
                with open_disc(self.make("invalid.iso", image(names=names))):
                    pass
        p = self.make("bad.gdi", b'1\n1 0 4 2048 ../test.bin 0')
        with self.assertRaises(DiscError), open_disc(p):
            pass

    def test_bad_extents_and_truncation(self):
        for payload in (image(bad_extent=True), image()[:25 * BLOCK], bytes(1000)):
            with self.assertRaises(DiscError), open_disc(self.make("bad.bin", payload)):
                pass

    @mock.patch("disc.chd.library", return_value=None)
    def test_chdman_fallback(self, _library):
        def fake_run(args, *, cwd, **kwargs):
            self.assertEqual(args[1:], ["extractcd", "-i", str(chd), "-o", "disc.gdi"])
            self.assertTrue(kwargs["check"])
            (cwd / "disc.gdi").write_text("1\n1 45000 4 2048 data.bin 0\n")
            (cwd / "data.bin").write_bytes(image(45000))
            seen.append(cwd)

        chd = self.make("sample.chd", b"MComprHD")
        seen = []
        with mock.patch("disc.shutil.which", return_value="/usr/bin/chdman"), \
                mock.patch("disc.subprocess.run", side_effect=fake_run):
            self.check(chd)
        self.assertFalse(seen[0].exists())
        with mock.patch("disc.shutil.which", return_value=None):
            with self.assertRaisesRegex(DiscError, "chdman"), open_disc(chd):
                pass


if __name__ == "__main__":
    unittest.main()
