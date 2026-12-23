"""Small synthetic inputs exercise error handling without any commercial files."""
import csv
import hashlib
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

import chd
import tour
from test_disc import SAMPLE, image


class TourTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.dest = self.root / "out"

    def test_overwrite(self):
        self.dest.mkdir()
        (self.dest / "mine").write_bytes(b"mine")
        with self.assertRaises(FileExistsError), tour.fresh(self.dest):
            self.fail("must not enter")
        self.assertEqual((self.dest / "mine").read_bytes(), b"mine")

    def test_rollback(self):
        with self.assertRaisesRegex(OSError, "stop"), tour.fresh(self.dest) as work:
            (work / "partial").write_bytes(b"x")
            raise OSError("stop")
        self.assertEqual(list(self.root.iterdir()), [])

    def test_bad_hash_before_loading_library(self):
        f = self.root / "sample.chd"
        f.write_bytes(b"MComprHD")
        with patch("chd.GD") as loader, self.assertRaisesRegex(ValueError, "SHA-256"):
            tour.inventory(f, verify=True)
        loader.assert_not_called()

    def test_short_read(self):
        class Reader:
            def copy_to(self, target):
                target.write(b"tiny")
        with self.assertRaisesRegex(ValueError, "Short source"):
            tour.copy_entry(Reader(), 8)

    def test_inventory_and_readback(self):
        f = self.root / "sample.iso"
        f.write_bytes(image())
        with tour.fresh(self.dest) as work:
            result = tour.inventory(f, work)
        self.assertEqual(result["files"], tour.inventory(f)["files"])
        self.assertTrue(result["readback"])
        self.assertEqual((self.dest / "disc/HOSTFS/TEXT.BIN").read_bytes(), SAMPLE)
        self.assertEqual(json.loads((self.dest / "disc.json").read_text()), result)

    def try_directories(self, names, valid):
        gdi = self.root / "sample.gdi"
        gdi.write_bytes(b"1\n1 0 4 2048 data.bin 0\n")
        data = bytearray(image(names=names))
        if valid:
            struct.pack_into("<III", data, 24 * 2048 + 0x360, 0x500, 0x0c020000, 0x400000)
        (self.root / "data.bin").write_bytes(data)
        with patch("tour.TOTAL", len(SAMPLE)), patch("tour.extract_plain") as extract, \
                patch("tour.generate") as generate, tour.fresh(self.dest) as output:
            report = tour.convert(gdi, output, link=True)
        extract.assert_not_called()
        generate.assert_not_called()
        self.assertEqual(report, json.loads((self.dest / "verification.json").read_bytes()))
        self.assertEqual(report["stop"], "no_unique_readable_game_volume")
        self.assertEqual(report["stopped_at"], "program_directory")
        for key in ("program_hash_checked", "inner_filesystem_checked", "rom_built", "complete"):
            self.assertIs(report[key], False)
        self.assertFalse((self.dest / "release").exists())
        return report

    def test_directory_mismatch_stops_before_filesystem(self):
        report = self.try_directories(("TEXT.BIN;1",), False)
        self.assertEqual(report["reason"], "program_directory_not_recognized")
        self.assertEqual(report["directory_checks"], [{"path": "HOSTFS/TEXT.BIN", "matches": False}])
        self.assertEqual((self.dest / "disc/HOSTFS/TEXT.BIN").read_bytes(), SAMPLE)

    def test_ambiguous_directory_does_not_choose_first(self):
        report = self.try_directories(("A.BIN;1", "B.BIN;1"), True)
        self.assertEqual(report["reason"], "multiple_program_directories")
        self.assertEqual(report["directory_checks"], [
            {"path": "HOSTFS/A.BIN", "matches": True},
            {"path": "HOSTFS/B.BIN", "matches": True}])

    def test_layout_padding_and_loop(self):
        f = self.root / "disc.chd"
        header = bytearray(124)
        struct.pack_into(">8sII", header, 0, b"MComprHD", 124, 5)
        struct.pack_into(">3Q2I", header, 32, 12*2448, 0, 124, 8*2448, 2448)
        def track(i, frames, more):
            data = f"TRACK:{i} TYPE:MODE1_RAW FRAMES:{frames} PREGAP:0 POSTGAP:0".encode()
            return struct.pack(">4sIQ", b"CHGD", len(data), 140+len(data) if more else 0)+data
        data = header + track(1, 3, True) + track(2, 6, False)
        f.write_bytes(data)
        second = chd.layout(f)["tracks"][1]
        self.assertEqual((second["frame"], second["lba"]), (4, 3))
        struct.pack_into(">Q", data, 132, 124)
        f.write_bytes(data)
        with self.assertRaisesRegex(ValueError, "chain"):
            chd.layout(f)

    def test_invalid_program(self):
        f = self.root / "blank.bin"
        f.write_bytes(bytes(2048))
        with self.assertRaisesRegex(ValueError, "directory"):
            tour.extract_program(f, self.root)
        with f.open("r+b") as stream:
            stream.seek(0x360)
            stream.write(struct.pack("<III", 0x500, 0x0c020000, 0x400000))
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            tour.extract_program(f, self.root)
        self.assertFalse((self.root / tour.PROGRAM).exists())

    def test_file_tamper_and_count(self):
        f = self.root / "sample.iso"
        f.write_bytes(image())
        good = [("HOSTFS/TEXT.BIN", len(SAMPLE), hashlib.sha256(SAMPLE).hexdigest())]
        digest = hashlib.sha256(json.dumps(good, separators=(",", ":")).encode()).hexdigest()
        with patch("tour.extract_program"):
            with self.assertRaisesRegex(ValueError, "count"):
                tour.extract_plain(f, self.root / "count")
            with patch.multiple(tour, COUNT=1, TOTAL=len(SAMPLE), FILES_SHA256=digest):
                host = tour.extract_plain(f, self.root / "first")
                self.assertEqual((host / good[0][0]).read_bytes(), SAMPLE)
                with f.open("r+b") as stream:
                    stream.seek(24*2048)
                    stream.write(b"!")
                with self.assertRaisesRegex(ValueError, "manifest"), tour.fresh(self.dest) as work:
                    tour.extract_plain(f, work / "source")
                self.assertFalse(self.dest.exists())

    def test_sections(self):
        data = self.root / "data"
        data.write_bytes(b"abcde")
        sha = hashlib.sha256(b"cd").hexdigest()
        path = self.root / "sections.csv"
        path.write_text("symbol,path,offset,size,sha256\n"
                        f"a,data,0,3,{sha}\nb,data,3,2,{hashlib.sha256(b'de').hexdigest()}\nc,absent,0,2,{sha}\n")
        with path.open(newline="") as f:
            result = tour.rom.check(self.root, list(csv.DictReader(f)))
        self.assertEqual(result["counts"], dict(match=1, mismatch=1, missing=1,
                                                total=3, matched_bytes=2))

    def test_reference_metadata(self):
        with (tour.HERE/"r75.csv").open(newline="") as f:
            rows = list(csv.DictReader(f))
        self.assertEqual(len(rows), 268)
        self.assertEqual(len({e["symbol"] for e in rows}), len(rows))
        for row in rows:
            path = Path(row["path"])
            self.assertFalse(path.is_absolute() or ".." in path.parts)
            self.assertRegex(row["sha256"], "^[a-f0-9]{64}$")
            self.assertGreater(int(row["size"]), 0)


if __name__ == "__main__":
    unittest.main()
