"""Assemble a desktop release on a private host, using only explicit inputs."""
import hashlib
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent
DIST = ROOT / 'dist'
APP = 'InitialDRomBuilder.app/Contents/'
EXE = 'InitialDRomBuilder.exe'
PKG = 'InitialD-080.tour'
FILES = (EXE, APP + 'Info.plist', APP + 'MacOS/InitialDRomBuilder',
         APP + '_CodeSignature/CodeResources')
NOTES = """Initial D GBA Tour | ROM Builder 0.8.0

Extract the whole ZIP into one folder.
Windows x64       Open InitialDRomBuilder.exe
macOS 12 or newer Open InitialDRomBuilder.app (Apple silicon or Intel)

Select your own original gds-0033.chd. Choose a new .gba filename.
If asked for InitialD-080.tour, choose the file in this folder.
Wait for confirmation that the ROM was created and verified.
The utility works offline. Back up your saves. Save type is Flash 128 KiB.

Source and credits
https://github.com/bangooh/initiald-gba
"""


def check(ok, msg):
    if not ok:
        raise RuntimeError(msg)


def digest(file):
    h = hashlib.sha256()
    with file.open('rb') as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def run(*args, reject=False):
    p = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
    if reject:
        check(p.returncode == 1, 'negative restore did not fail as expected')
    else:
        check(p.returncode == 0, p.stderr or 'command failed')


def assemble(disc, rom, target):
    check(target.suffix.lower() == '.zip' and not target.exists(), 'choose a new ZIP')
    check(ROOT.parent not in target.resolve().parents, 'keep the ZIP outside the repository')
    for name in FILES:
        f = DIST / name
        check(f.is_file() and not f.is_symlink() and DIST.resolve() in f.resolve().parents,
              'missing desktop build or unexpected link: ' + name)
    check((DIST / EXE).read_bytes()[:2] == b'MZ', 'bad Windows executable')
    check((DIST / FILES[2]).read_bytes()[:4] == bytes.fromhex('cafebabe'), 'expected a universal app')
    run('go', 'test', '-count=1', './...')
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        pkg, fresh = work / PKG, work / 'test.gba'
        native = work / ('check.exe' if os.name == 'nt' else 'check')
        run('go', 'build', '-o', native, '.')
        run('go', 'run', './cmd/pack', disc, rom, pkg)
        run(native, '--restore', disc, pkg, fresh)
        reference = digest(rom)
        check(digest(fresh) == reference, 'round trip mismatch')
        fresh.write_bytes(b'keep existing file')
        run(native, '--restore', disc, pkg, fresh, reject=True)
        check(fresh.read_bytes() == b'keep existing file', 'overwrote an existing file')
        bad = work / 'bad.tour'
        damaged = bytearray(pkg.read_bytes())
        damaged[-1] ^= 1
        bad.write_bytes(damaged)
        missing = work / 'rejected.gba'
        run(native, '--restore', disc, bad, missing, reject=True)
        check(not missing.exists(), 'rejected package left output')

        paths = {name: DIST / name for name in FILES}
        paths[PKG] = pkg
        sums = ''.join(f'{digest(path)}  {name}\n' for name, path in paths.items())
        details = NOTES + '\nExpected ROM SHA-256\n' + reference + '\n'
        scratch = work / 'checked.zip'
        with zipfile.ZipFile(scratch, 'x', zipfile.ZIP_DEFLATED) as z:
            for name, path in paths.items():
                info = zipfile.ZipInfo(name)
                info.create_system = 3
                info.compress_type = zipfile.ZIP_DEFLATED
                mode = 0o755 if name in (EXE, FILES[2]) else 0o644
                info.external_attr = (stat.S_IFREG | mode) << 16
                z.writestr(info, path.read_bytes())
            z.writestr('README.txt', details)
            z.writestr('SHA256SUMS.txt', sums)
        with zipfile.ZipFile(scratch) as z:
            check(z.testzip() is None, 'bad archive CRC')
            check(set(z.namelist()) == set(paths) | {'README.txt', 'SHA256SUMS.txt'}, 'unexpected file')
            check(z.getinfo(FILES[2]).external_attr >> 16 & 0o111, 'macOS executable bit missing')
            for name, path in paths.items():
                check(hashlib.sha256(z.read(name)).hexdigest() == digest(path), 'archive mismatch')
        with target.open('xb') as f:
            f.write(scratch.read_bytes())
        check(digest(target) == digest(scratch), 'ZIP readback mismatch')
        print('Verified ROM', reference)
        print('Verified ZIP', digest(target), target)


if __name__ == '__main__':
    if len(sys.argv) != 4:
        sys.exit('Usage: release_check.py gds-0033.chd verified.gba output.zip')
    assemble(*(Path(s).absolute() for s in sys.argv[1:]))
