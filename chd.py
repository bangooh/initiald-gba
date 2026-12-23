"""Read a GD-ROM CHD v5 with a stock libchdr. Keep just one decoded hunk."""
import ctypes as c
from ctypes.util import find_library
import hashlib
import os
import struct


def library():
    return os.environ.get("LIBCHDR_PATH") or find_library("chdr")


def layout(source):
    with source.open("rb") as f:
        h = f.read(124)
        if len(h) != 124 or h[:16] != struct.pack(">8sII", b"MComprHD", 124, 5):
            raise ValueError("Expected a v5 CHD")
        logical, _, pos, hunk, unit = struct.unpack_from(">3Q2I", h, 32)
        if (unit != 2448 or not unit <= hunk <= 2**20 or hunk % unit
                or logical % unit or not 0 < logical <= 900000 * unit):
            raise ValueError("Unsupported optical layout")
        tracks = []
        visited = set()
        start = frame = 0
        while pos:
            if pos in visited or len(visited) >= 256:
                raise ValueError("Invalid CHD metadata chain")
            visited.add(pos)
            f.seek(pos)
            raw = f.read(16)
            if len(raw) < 16:
                raise ValueError("Truncated CHD metadata")
            tag, length, pos = struct.unpack(">4sIQ", raw)
            if tag != b"CHGD":
                continue
            size = length & 0xffffff
            if not 1 <= size <= 1024:
                raise ValueError("Invalid track metadata size")
            meta = f.read(size)
            if len(meta) != size:
                raise ValueError("Truncated track metadata")
            fields = dict(t.split(":", 1) for t in meta.rstrip(b"\0").decode("ascii").split())
            frames = int(fields["FRAMES"])
            if (int(fields["TRACK"]) != len(tracks) + 1 or frames < 1
                    or int(fields["PREGAP"]) or int(fields["POSTGAP"])):
                raise ValueError("Unsupported GD track or gap")
            tracks.append(dict(number=len(tracks)+1, type=fields["TYPE"], lba=start,
                               frame=frame, frames=frames))
            start += frames
            frame += (frames + 3) & ~3
        if frame * unit != logical:
            raise ValueError("Track lengths disagree with the CHD header")
        return dict(tracks=tracks, logical_bytes=logical, hunk_bytes=hunk, unit_bytes=unit,
                    raw_sha1=h[64:84].hex())


class GD:
    def __init__(self, source):
        self.info = layout(source)
        path = library()
        if not path:
            raise OSError("libchdr not found")
        lib = self.lib = c.CDLL(path)
        lib.chd_open.argtypes = [c.c_char_p, c.c_int, c.c_void_p, c.POINTER(c.c_void_p)]
        lib.chd_read.argtypes = [c.c_void_p, c.c_uint32, c.c_void_p]
        lib.chd_close.argtypes = [c.c_void_p]
        lib.chd_close.restype = None
        lib.chd_error_string.argtypes = [c.c_int]
        lib.chd_error_string.restype = c.c_char_p
        self.handle = c.c_void_p()
        self.length = self.info["logical_bytes"]
        self.size = self.info["hunk_bytes"]
        self.buf = c.create_string_buffer(self.size)
        self.current = None
        self.pos = 0
        self.check(lib.chd_open(os.fsencode(source), 1, None, c.byref(self.handle)))

    @property
    def closed(self):
        return not self.handle.value

    def check(self, status):
        if status:
            raise OSError(self.lib.chd_error_string(status).decode("ascii", "replace"))

    def __enter__(self):
        return self

    def __exit__(self, *_):
        if not self.closed:
            self.lib.chd_close(self.handle)
            self.handle.value = None

    def seek(self, pos):
        if not 0 <= pos <= self.length:
            raise ValueError("CHD seek out of range")
        self.pos = pos

    def read(self, length):
        if self.closed or length < 0 or self.pos + length > self.length:
            raise ValueError("Invalid CHD read")
        data = bytearray()
        while length:
            number, offset = divmod(self.pos, self.size)
            if self.current != number:
                self.check(self.lib.chd_read(self.handle, number, self.buf))
                self.current = number
            n = min(length, self.size - offset)
            data.extend(self.buf[offset:offset+n])
            self.pos += n
            length -= n
        return bytes(data)

    def verify(self):
        digest = hashlib.sha1()
        self.seek(0)
        while self.pos < self.length:
            digest.update(self.read(min(self.size, self.length - self.pos)))
        if digest.hexdigest() != self.info["raw_sha1"]:
            raise ValueError("CHD decompressed data checksum mismatch")
        return digest.hexdigest()
