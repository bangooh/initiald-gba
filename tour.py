"""Tour R75: verify GD input, generate assets and link only a complete build."""
from __future__ import annotations

import argparse
from contextlib import contextmanager
from functools import partial
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

import chd
import rom
import stage_cache
from disc import DiscError, open_disc

HERE = Path(__file__).resolve().parent
CHD_SHA256 = "9be8db03c0f75415373937545786ac6f6b9d12627f0f0584ff9f2f5cd414cf8e"
PROGRAM = "idas3_main_0C020000.bin"
PROGRAM_SHA256 = "efda831f1212db54cc2e4ba53424fe390f91b2daabb07e93c1e389c3736d0335"
FILES_SHA256 = "60de7d8c08590319b4ff046ec36a58685333757b1c45e2fa8424c0818c05c501"
COUNT = 2194
TOTAL = 223473820
DISC_FILES = {
    "BHR.BIN": (256, "f27addcea702a862f0d6dd61d933fe46a2d39fc21934bb57262f908a68111fee"),
    "INID.BIN": (235878400, "1ee6e0b809e0be3b1186f39ae65ef9889984cb041530ab23ec6a3c0302ac9701"),
    "NAOMIGD.BIN": (12288, "852ced2d3572cc3642911ff0774a60e4376f48fa59734028e2a0ab8bc22317a7"),
}
STAGES = ("graphics", "hud", "course", "tables", "extras", "audio", "sky",
          "chassis", "landscape", "story", "packing")


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as f:
        while chunk := f.read(1024*1024):
            sha.update(chunk)
    return sha.hexdigest()


def write_json(path, data):
    with path.open("x", encoding="utf-8") as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.write("\n")


@contextmanager
def fresh(target):
    target = target.absolute()
    if target.exists() or target.is_symlink():
        raise FileExistsError(f"Choose a new output directory: {target}")
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent, prefix=".tour-") as temp:
        work = Path(temp) / "output"
        work.mkdir(mode=0o700)
        yield work
        if target.exists() or target.is_symlink():
            raise FileExistsError(f"Output appeared during conversion: {target}")
        work.rename(target)


class Sink:
    def __init__(self, output=None):
        self.output = output
        self.sha = hashlib.sha256()
        self.size = 0

    def write(self, data):
        self.sha.update(data)
        self.size += len(data)
        return self.output.write(data) if self.output else len(data)


def copy_entry(reader, size, target=None):
    if target is not None:
        target.parent.mkdir(parents=True, exist_ok=True)
        with target.open("xb") as f:
            sink = Sink(f)
            reader.copy_to(sink)
        if target.stat().st_size != size or digest(target) != sink.sha.hexdigest():
            raise DiscError("On-disk file does not match the source stream")
    else:
        sink = Sink()
        reader.copy_to(sink)
    if sink.size != size:
        raise DiscError("Short source stream")
    return sink.sha.hexdigest()


def check_input(source, verify=False):
    info = dict(name=source.name, size=source.stat().st_size, sha256=digest(source))
    if source.suffix.lower() == ".chd":
        if info["sha256"] != CHD_SHA256:
            raise DiscError("CHD SHA-256 does not match GDS-0033 Export")
        info["chd"] = chd.layout(source)
        if verify:
            with chd.GD(source) as gd:
                info["verified_raw_sha1"] = gd.verify()
    elif verify:
        raise DiscError("--verify-raw is only available for CHD")
    return info


def inventory(source, output=None, verify=False):
    result = {"input": check_input(source, verify), "files": []}
    with open_disc(source) as files:
        total = sum(n for n, _ in files.values())
        if total > 1400000000:
            raise DiscError("Excessive export size")
        for name, (n, reader) in sorted(files.items()):
            sha = copy_entry(reader, n, output / "disc" / name if output else None)
            result["files"].append(dict(path=name, size=n, sha256=sha))
    if source.suffix.lower() == ".chd":
        actual = {e["path"]: (e["size"], e["sha256"]) for e in result["files"]}
        if actual != DISC_FILES:
            raise DiscError("High-density ISO files do not match the verified GDS-0033 inventory")
    result.update(file_count=len(files), total_bytes=total, readback=output is not None)
    if output:
        write_json(output / "disc.json", result)
    return result


def matches_program_directory(stream):
    """Only identify the layout this reader supports. This is not a filesystem test."""
    stream.seek(0x360)
    return stream.read(12) == struct.pack("<III", 0x500, 0x0c020000, 0x00400000)


def extract_program(source, destination):
    with source.open("rb") as f:
        if not matches_program_directory(f):
            raise DiscError("Readable GDS-0033 program directory not present")
        f.seek(0x500)
        program = f.read(0x400000)
    if hashlib.sha256(program).hexdigest() != PROGRAM_SHA256:
        raise DiscError("Program SHA-256 mismatch")
    with (destination / PROGRAM).open("xb") as f:
        if f.write(program) != len(program):
            raise OSError("Short program write")
    if digest(destination / PROGRAM) != PROGRAM_SHA256:
        raise OSError("Program readback failed")


def extract_plain(source, destination):
    destination.mkdir(mode=0o700)
    extract_program(source, destination)
    host = destination / "driveA" / "HOSTFS"
    records = []
    with open_disc(source) as files:
        if len(files) != COUNT or sum(n for n, _ in files.values()) != TOTAL:
            raise DiscError("Unexpected file count or total size")
        for name, (n, reader) in sorted(files.items()):
            records.append((name, n, copy_entry(reader, n, host / name)))
    aggregate = hashlib.sha256(json.dumps(records, separators=(",", ":")).encode()).hexdigest()
    if aggregate != FILES_SHA256:
        raise DiscError("GDS-0033 file manifest mismatch")
    write_json(destination / "files.json", records)
    return host


def verify_native(native):
    from packing.menus import verify_code
    with tempfile.TemporaryDirectory(prefix=".source-check-") as tmp:
        verify_code(native, Path(tmp))


def generate(host, output, link, info, reuse=None):
    identity = dict(image=info["sha256"], volume=info.get("volume", {}).get("sha256"),
                    program=PROGRAM_SHA256, files=FILES_SHA256)
    cache = stage_cache.Conversion(output, reuse, identity)
    folder = cache.root
    env = dict(os.environ, OPENBLAS_NUM_THREADS="1", OMP_NUM_THREADS="1", PYTHONOPTIMIZE="0")
    for stage in STAGES:
        args = [sys.executable, "-B", HERE / stage / "convert.py", host, folder]
        if stage == "hud":
            args += ["--scale-header", folder / "meters21" / "scale.h"]
        key = stage
        if stage == "packing" and env.get("VER3_NATIVE"):
            # Reuse only audio made with the exact, independently verified sequencer.
            native = Path(env["VER3_NATIVE"]).resolve()
            verify_native(native)
            env["VER3_NATIVE"] = str(native)
            key = "packing_native"
        cache.run(key, partial(subprocess.run, args, check=True, env=env,
                               cwd=output, stdout=sys.stderr))
    # Always check the intermediate streams, even when the audio stage was reused.
    subprocess.run([sys.executable, "-B", HERE / "audio/verify.py", folder, "--strict"],
                   check=True, env=env, cwd=output, stdout=sys.stderr)
    write_json(output / "conversion.json", cache.data)
    state = rom.report(folder)
    sections = state["assets"]["files"]
    for row in sections:
        row["symbol"] = row.pop("name")
    report = dict(input=info, program_sha256=PROGRAM_SHA256, manifest_sha256=FILES_SHA256,
                  file_count=COUNT, source_bytes=TOTAL, stages=list(cache.mode), rom_built=False,
                  counts=state["assets"]["counts"], sections=sections,
                  runtime_inputs=state["includes"], complete=rom.ready(state),
                  audio_intermediates_verified=True, stage_actions=cache.mode)
    if report["complete"] and link:
        report["link"] = rom.link(folder, output / "release")
        report["rom_built"] = True
    elif not report["complete"]:
        report["stop"] = "incomplete_conversion"
    write_json(output / "verification.json", report)
    return {k: v for k, v in report.items() if k not in ("sections", "runtime_inputs")} | {
        "include_counts": state["includes"]["counts"]}


def convert(source, output, link=False, verify=False, reuse=None):
    if source.suffix.lower() in (".chd", ".gdi"):
        disc = inventory(source, output, verify)
        # Record only observed facts. A directory mismatch cannot identify the format.
        candidates = []
        checked = []
        for entry in disc["files"]:
            if entry["size"] < TOTAL:
                continue
            member = output / "disc" / entry["path"]
            with member.open("rb") as f:
                matches = matches_program_directory(f)
            checked.append(dict(path=entry["path"], matches=matches))
            if matches:
                candidates.append(member)
        if len(candidates) != 1:
            if not checked:
                reason = "no_member_large_enough"
            elif not candidates:
                reason = "program_directory_not_recognized"
            else:
                reason = "multiple_program_directories"
            result = dict(input=disc["input"], disc_files=disc["file_count"],
                          stop="no_unique_readable_game_volume", stages=[], complete=False,
                          rom_built=False, file_count=0, reason=reason,
                          stopped_at="program_directory", directory_checks=checked,
                          program_hash_checked=False, inner_filesystem_checked=False)
            write_json(output / "verification.json", result)
            return result
        source = candidates[0]
        info = {**disc["input"], "volume": check_input(source)}
    else:
        info = check_input(source, verify)
    host = extract_plain(source, output / "source")
    return generate(host, output, link, info, reuse)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    cmds = parser.add_subparsers(dest="cmd", required=True)
    cmds.add_parser("doctor", help="check R75 cross compiler and manifest versions")
    for action in ("inspect", "extract", "assets", "build"):
        cmd = cmds.add_parser(action)
        cmd.add_argument("image", type=Path)
        if action != "inspect":
            cmd.add_argument("output", type=Path)
        if action in ("assets", "build"):
            cmd.add_argument("--reuse", type=Path, help="Read verified stages from an earlier output")
        cmd.add_argument("--verify-raw", action="store_true",
                         help="verify the entire logical CHD via libchdr")
    args = parser.parse_args(argv)
    try:
        if args.cmd == "doctor":
            _, versions = rom.tools()
            native = os.environ.get("VER3_NATIVE")
            if native:
                from importlib.metadata import version, PackageNotFoundError
                try:
                    versions['unicorn'] = version('unicorn')
                except PackageNotFoundError as exc:
                    raise DiscError("Install unicorn 2.1.4 for Native audio") from exc
                if versions['unicorn'] != '2.1.4':
                    raise DiscError("Expected unicorn 2.1.4 for Native audio")
                verify_native(Path(native).resolve())
            print(json.dumps(dict(toolchain=versions, sections=len(rom.manifest("r75.csv")),
                                  runtime_inputs=len(rom.manifest("inputs.csv")),
                                  native_audio=bool(native)), indent=2))
            return 0
        source = args.image.absolute()
        if not source.is_file():
            raise DiscError("Expected a regular image file")
        if args.cmd == "inspect":
            result = inventory(source, verify=args.verify_raw)
        else:
            previous = getattr(args, "reuse", None)
            if previous is not None:
                previous = previous.absolute()
                if not previous.is_dir() or previous.is_symlink():
                    raise DiscError("Choose a previous output directory without a symlink")
                if args.output.resolve().is_relative_to(previous.resolve()):
                    raise DiscError("Keep the previous output separate from the new output")
            if args.output.resolve().is_relative_to(HERE):
                raise DiscError("Use a private output directory outside the repository")
            with fresh(args.output) as work:
                if args.cmd == "extract":
                    result = inventory(source, work, args.verify_raw)
                else:
                    result = convert(source, work, args.cmd == "build", args.verify_raw, previous)
        print(json.dumps(result, indent=2, ensure_ascii=False))
        if result.get("complete") is False:
            cause = result.get("reason", result["stop"])
            print(cause + ". See verification.json. No ROM written.", file=sys.stderr)
            return 2
        return 0
    except (ValueError, OSError, KeyError, subprocess.CalledProcessError) as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
