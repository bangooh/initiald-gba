"""Rebuild the Tour course-clear cards, fonts, roadside OBJ art and road banks."""
import argparse
import csv
import hashlib
import os
import subprocess
import tempfile
import sys
from pathlib import Path

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from extras import announce, bake, challenger, road
from hud.convert import build_tool, index_tiles

HERE = Path(__file__).resolve().parent


def hud_art(host, output):
    # Reuse only exact palettes from this build. Standalone invocation can
    # produce them from the same GD textures without a previous HUD stage.
    def get(name, tool, work):
        path = output / "build/r17" / name
        if not path.exists():
            path = work / name
            subprocess.run([build_tool(tool, work), host, path], check=True)
            if tool == "hud":
                path.write_bytes(index_tiles(path.read_bytes())[0])
        if hashlib.sha256(path.read_bytes()).hexdigest() != hashes[name]:
            raise ValueError("Incorrect generated HUD palette bank: " + name)
        return path

    with (HERE.parent / "r75.csv").open(newline="", encoding="utf-8") as f:
        hashes = {Path(row["path"]).name: row["sha256"] for row in csv.DictReader(f)
                  if row["path"] in {"build/r17/taArt.bin", "build/r17/v3Tiles.bin"}}
    with tempfile.TemporaryDirectory(prefix="tour-water-") as tmp:
        work = Path(tmp)
        ta = get("taArt.bin", "ta", work)
        hud = get("v3Tiles.bin", "hud", work)
        exe = work / "cup"
        dest = work / "cup.h"
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-ffp-contract=off",
                        HERE / "cup.cpp", "-lz", "-o", exe], check=True)
        subprocess.run([exe, host, hud, dest], check=True)
        return {"cup34/art.h": dest.read_bytes(),
                "announce26/art26.h": announce.generate(host, ta.read_bytes()[:24])}


def build(host, output):
    host = host.resolve()
    program = (host.parent.parent / "idas3_main_0C020000.bin").read_bytes()
    if hashlib.sha256(program).hexdigest() != (
            "efda831f1212db54cc2e4ba53424fe390f91b2daabb07e93c1e389c3736d0335"):
        raise ValueError("Unsupported course-clear program")
    pictures, header = bake.convert(bake.render(host), program)
    outputs = {
        **road.generate(host),
        **hud_art(host, output),
        "challenge53/banner.h": challenger.generate(host),
        "clear25/graphics.bin": pictures,
        "clear25/graphics.h": header,
    }
    for name, data in outputs.items():
        target = output / name
        if target.exists() and target.read_bytes() != data:
            raise FileExistsError(f"Existing output differs: {name}")
    for name, data in outputs.items():
        target = output / name
        target.parent.mkdir(parents=True, exist_ok=True)
        if not target.exists():
            with target.open("xb") as f:
                f.write(data)
        print(name, len(data), hashlib.sha256(data).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("hostfs", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args.hostfs, args.output)
