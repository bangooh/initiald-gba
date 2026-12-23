"""Read plain ISO 9660 files on GD data tracks. No game-specific unpacking."""
from __future__ import annotations

from contextlib import ExitStack, contextmanager
from dataclasses import dataclass
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import tempfile
from typing import BinaryIO, Iterator

import chd

BLOCK = 2048
GD_START = 45000
GAME_START = 0x800000 // BLOCK  # GDS-0033 readable game-data image
MAX_SECTORS = 900_000
MAX_BUFFER = 256 * 1024 * 1024
MAX_METADATA = 16 * 1024 * 1024


class DiscError(ValueError):
    """Unsupported or invalid disc."""


@dataclass
class _Track:
    file: BinaryIO
    stride: int
    offset: int
    lead: int
    sectors: int
    start: int

    def check(self, sector: int, size: int):
        if sector < 0 or size < 0 or sector * BLOCK + size > self.sectors * BLOCK:
            raise DiscError("ISO extent outside data track")

    def chunks(self, sector: int, size: int) -> Iterator[bytes]:
        self.check(sector, size)
        if self.file.closed:
            raise DiscError("Read outside open_disc context")
        while size:
            take = min(256 * BLOCK, size)
            count = (take + BLOCK - 1) // BLOCK
            self.file.seek(self.offset + self.stride * sector)
            raw = self.file.read(self.stride * count)
            if len(raw) != self.stride * count:
                raise DiscError("Truncated data track")
            if self.stride == BLOCK:
                yield raw[:take]
            else:
                # CD-ROM MODE1 or MODE2 Form 1. Skip headers, EDC and ECC.
                start = self.lead
                yield b"".join(raw[p:p + BLOCK] for p in
                               range(start, len(raw), self.stride))[:take]
            size -= take
            sector += count

    def read(self, sector: int, size: int) -> bytes:
        if size > MAX_BUFFER:
            raise DiscError("Large ISO file: use reader.copy_to(fileobj)")
        return b"".join(self.chunks(sector, size))


@dataclass(frozen=True)
class DiscFile:
    """Lazy extent valid only while the surrounding open_disc context is open."""
    track: _Track
    sector: int
    size: int

    def __call__(self) -> bytes:
        return self.track.read(self.sector, self.size)

    def copy_to(self, writer: BinaryIO) -> None:
        for block in self.track.chunks(self.sector, self.size):
            if writer.write(block) != len(block):
                raise OSError("Short write while copying disc file")


def _word(data: bytes, pos: int, width: int = 4) -> int:
    a = data[pos:pos + width]
    b = data[pos + width:pos + 2 * width]
    if len(a) != width or a != b[::-1]:
        raise DiscError("Inconsistent ISO both-endian field")
    return int.from_bytes(a, "little")


def _name(name: str) -> str:
    if (not name or name.endswith((" ", ".")) or
            any(c in '/\\:*?"<>|' or ord(c) < 32 or ord(c) == 127 for c in name) or
            re.fullmatch(r"(?i)(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(\..*)?", name)):
        raise DiscError(f"Invalid path component {name!r}")
    return name


def _record(data: bytes, pos: int) -> tuple[int, int, bool, bytes]:
    length = data[pos]
    rec = data[pos:pos + length]
    if (length < 34 or len(rec) != length or pos % BLOCK + length > BLOCK or
            rec[32] == 0 or 33 + rec[32] > length):
        raise DiscError("Invalid ISO directory record")
    if rec[1] or rec[25] & 0x80 or rec[26:28] != b"\0\0":
        raise DiscError("Unsupported interleaved, extended-attribute or multi-extent file")
    return _word(rec, 2), _word(rec, 10), bool(rec[25] & 2), rec[33:33 + rec[32]]


def _tree(track: _Track, pvd: bytes, session: int) -> dict[str, tuple[int, DiscFile]]:
    codec = "utf-16-be" if pvd[0] == 2 else "ascii"
    if _word(pvd, 128, 2) != BLOCK:
        raise DiscError("Unsupported ISO sector size")
    root, size, is_dir, ident = _record(pvd, 156)
    if not is_dir or ident != b"\0" or not 34 <= size <= MAX_METADATA:
        raise DiscError("Invalid ISO root directory")
    # GD extents may be absolute LBAs or relative to the high-density session.
    # Verify the root's self-reference before applying any correction.
    choices = (session, -track.start, 0, -GD_START,
               session - GD_START, session - 150, -track.start - 150)
    for bias in dict.fromkeys(choices):
        if 0 <= root + bias < track.sectors:
            sector = track.read(root + bias, BLOCK)
            if sector[0] >= 34 and sector[32:34] == b"\1\0":
                if _record(sector, 0) == (root, size, True, b"\0"):
                    break
    else:
        raise DiscError("No matching ISO root extent")
    stack = [(root, size, "", 0)]
    visited = set()
    names = set()
    files = {}
    budget = MAX_METADATA
    while stack:
        lba, length, prefix, depth = stack.pop()
        if depth > 24 or lba in visited or length < 34 or length > budget:
            raise DiscError("ISO directory loop or excessive metadata")
        visited.add(lba)
        budget -= length
        data = track.read(lba + bias, length)
        i = 0
        while i < len(data):
            if not data[i]:
                i = (i // BLOCK + 1) * BLOCK
                continue
            start, n, directory, raw = _record(data, i)
            i += data[i]
            if raw in (b"\0", b"\1"):
                continue
            leaf = re.sub(r";[0-9]+$", "", raw.decode(codec))
            if not directory and leaf.endswith("."):
                leaf = leaf[:-1]
            path = prefix + _name(leaf)
            folded = path.casefold()
            if folded in names or len(names) >= 65536 or len(path) > 1024:
                raise DiscError(f"Duplicate or excessive ISO entry {path!r}")
            names.add(folded)
            if directory:
                stack.append((start, n, path + "/", depth + 1))
            else:
                sector = start + bias if n else 0
                track.check(sector, n)
                files[path] = (n, DiscFile(track, sector, n))
    return files


def _tracks(source: Path):
    if source.suffix.lower() != ".gdi":
        yield source, 0, 0, 0, MAX_SECTORS
        return
    if source.stat().st_size > 65536:
        raise DiscError("Oversized GDI descriptor")
    lines = [s for s in source.read_text(encoding="utf-8-sig").splitlines() if s.strip()]
    if not lines or not 1 <= int(lines[0]) == len(lines) - 1 <= 99:
        raise DiscError("Incorrect GDI track count")
    tracks = []
    for i, line in enumerate(lines[1:], 1):
        if "\\" in line:
            raise DiscError("GDI tracks must use simple filenames")
        number, lba, control, stride, filename, offset = shlex.split(line)
        lba, stride, offset = int(lba), int(stride), int(offset)
        if (int(number) != i or not 0 <= lba < MAX_SECTORS or
                (tracks and lba <= tracks[-1][1]) or offset < 0):
            raise DiscError("Invalid GDI track layout")
        path = source.parent / _name(filename)
        if path.is_symlink() or path.suffix.lower() not in (".bin", ".iso", ".raw"):
            raise DiscError("GDI tracks must be adjacent regular BIN, ISO or RAW files")
        tracks.append((path, lba, stride, offset, bool(int(control) & 4)))
    # When a GD descriptor names high-density data, never silently fall back
    # to the low-density audio/boot session.
    hd = any(t[4] and t[1] >= GD_START for t in tracks)
    for i, (path, lba, stride, offset, data) in enumerate(tracks):
        if data and (not hd or lba >= GD_START):
            if stride not in (2048, 2352):
                raise DiscError(f"Unsupported GDI sector stride {stride}")
            limit = tracks[i + 1][1] if i + 1 < len(tracks) else MAX_SECTORS
            yield path, lba, stride, offset, limit - lba


def _volume(track, bases):
    sectors = track.sectors
    for base in bases:
        primary = None
        for pos in range(base + 16, min(base + 48, sectors)):
            descriptor = track.read(pos, BLOCK)
            if descriptor[1:7] != b"CD001\1":
                # A standalone export may keep only descriptor 17.
                if pos == base + 16:
                    continue
                break
            if descriptor[0] == 255:
                break
            if descriptor[0] == 1 and primary is None:
                primary = descriptor
            if descriptor[0] == 2 and descriptor[88:91] in (b"%/@", b"%/C", b"%/E"):
                return _tree(track, descriptor, base)
        if primary is not None:
            return _tree(track, primary, base)
    return None


def _mount(source: Path, stack: ExitStack):
    for path, lba, stride, offset, limit in _tracks(source):
        if not path.is_file():
            raise DiscError(f"Missing data track {path.name}")
        f = stack.enter_context(path.open("rb"))
        length = f.seek(0, 2) - offset
        for width in ((stride,) if stride else (BLOCK, 2352)):
            sectors = min(limit, length // width)
            for lead in ((0,) if width == BLOCK else (16, 24)):
                track = _Track(f, width, offset, lead, sectors, lba)
                # Check the high-density session, the embedded filesystem in
                # a readable GDS-0033 game image, and standalone ISO volumes.
                bases = (0, 150) if stride else (GAME_START, GD_START, GD_START + 150, 0, 150)
                files = _volume(track, bases)
                if files is not None:
                    return files
    raise DiscError("No readable ISO 9660 volume on a GD data track")


@contextmanager
def open_disc(source: Path) -> Iterator[dict[str, tuple[int, DiscFile]]]:
    """Map normalized ISO paths to (size, reader). CHD decompression is temporary."""
    source = Path(source).absolute()
    with ExitStack() as stack:
        try:
            if not source.is_file():
                raise DiscError("Expected a regular disc image")
            if source.suffix.lower() == ".chd":
                if chd.library():
                    gd = stack.enter_context(chd.GD(source))
                    for entry in gd.info["tracks"]:
                        if entry["lba"] >= GD_START and entry["type"] == "MODE1_RAW":
                            track = _Track(gd, 2448, entry["frame"]*2448, 16,
                                           entry["frames"], entry["lba"])
                            files = _volume(track, (0, 150))
                            if files is not None:
                                break
                    else:
                        raise DiscError("No readable ISO 9660 on GD high-density track")
                else:
                    files = _chdman(source, stack)
            else:
                files = _mount(source, stack)
        except DiscError:
            raise
        except (OSError, ValueError, KeyError, subprocess.SubprocessError) as exc:
            raise DiscError(f"Cannot load disc image: {exc}") from exc
        yield files


def _chdman(source, stack):
    tool = shutil.which("chdman")
    if not tool:
        raise DiscError("CHD input needs chdman (MAME tools) on PATH")
    with source.open("rb") as f:
        if f.read(8) != b"MComprHD":
            raise DiscError("Invalid CHD signature")
    folder = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix="gd-")))
    descriptor = folder / "disc.gdi"
    # Decompress only the standard optical container in a fresh directory.
    subprocess.run([str(Path(tool).absolute()), "extractcd", "-i", str(source),
                    "-o", descriptor.name], cwd=folder, check=True,
                   stdin=subprocess.DEVNULL, timeout=1800)
    return _mount(descriptor, stack)
