#!/usr/bin/env python3
"""Compile the five Tour HUD and time-attack sections directly from GDS-0033."""

import argparse
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
if not __package__:
    sys.path.insert(0, str(HERE.parent))
from course import lz


def build_tool(name, work):
    binary = work / name
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2",
                    "-ffp-contract=off", HERE / f"pack_{name}.cpp",
                    "-lz", "-o", binary], check=True)
    return binary


def index_tiles(raw):
    # Keep the palette, font, static panels and the extension banner inline.
    # Each 8x8 4bpp tile of the variable displays gets a 16-bit dictionary ID.
    if len(raw) != 951360:
        raise ValueError("Invalid HUD layout")
    ids = {}
    encoded = bytearray(raw[:5312])
    for offset in range(5312, len(raw) - 896, 32):
        tile = raw[offset:offset + 32]
        encoded += struct.pack("<H", ids.setdefault(tile, len(ids)))
    encoded += raw[-896:]
    return bytes(encoded), b"".join(ids)


def extract(hostfs, program, work):
    ta = build_tool("ta", work)
    subprocess.run([ta, hostfs, work / "ta.bin"], check=True)
    subprocess.run([ta, hostfs, work / "timeup", "timeout"], check=True)
    subprocess.run([build_tool("loading", work), hostfs, work / "frames", program],
                   check=True)
    subprocess.run([build_tool("hud", work), hostfs, work / "tiles"], check=True)
    frames = (work / "frames").read_bytes()
    if len(frames) != 11 * 240 * 160 * 2:
        raise ValueError("Invalid loading frame count")
    tiles, dictionary = index_tiles((work / "tiles").read_bytes())
    return {
        "build/r17/taArt.bin": (work / "ta.bin").read_bytes(),
        "build/world/timeup.bin": (work / "timeup").read_bytes(),
        "build/r17/taLoading.bin": lz.pack(frames, 240 * 160 * 2),
        "build/r17/v3Tiles.bin": tiles,
        "build/r17/hudDict.bin": dictionary,
    }


def scale_header(program):
    """Compute the optional stock car -> tachometer Q24 table for meters21."""
    types = struct.unpack_from("<35I", program, 0x2D4E48)
    lines = ["// Generated from the GDS-0033 stock tachometer table.",
             "static const struct { unsigned factor, base; } dialScale21[35]={"]
    for car, face in enumerate(types):
        rpm = (8000, 9000, 10000, 12000)[face]
        scale = ((1 << 31) + rpm - 1) // rpm
        if any((n * scale + (1 << 23)) >> 24 != (128*n + rpm//2)//rpm
               for n in range(rpm + 1)):
            raise ValueError("Tachometer rounding error")
        lines.append(f"    {{{scale},{129*face}}}, // {car} : {rpm} rpm")
    return ("\n".join(lines) + "\n};\n").encode("ascii")


def build(hostfs, output, program=None, scale_header_path=None):
    hostfs = hostfs.absolute()
    program = program or hostfs.parent.parent / "idas3_main_0C020000.bin"
    if not program.is_file() or program.stat().st_size != 4194304:
        raise ValueError(f"Expected a 4 MiB GDS-0033 main program at {program}")
    program_bytes = program.read_bytes()
    if hashlib.sha256(program_bytes).hexdigest() != (
            "efda831f1212db54cc2e4ba53424fe390f91b2daabb07e93c1e389c3736d0335"):
        raise ValueError("Unsupported GDS-0033 program")
    with tempfile.TemporaryDirectory(prefix="tour-hud-") as temp:
        assets = extract(hostfs, program, Path(temp))
    if scale_header_path:
        scale_header_path.parent.mkdir(parents=True, exist_ok=True)
        scale_header_path.write_bytes(scale_header(program_bytes))
    for name, data in assets.items():
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        print(f"{name} ({len(data)} bytes)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("hostfs", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--program", type=Path)
    parser.add_argument("--scale-header", type=Path,
                        help="optional generated meters21/scale.h path")
    args = parser.parse_args()
    try:
        build(args.hostfs, args.output, args.program, args.scale_header)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
