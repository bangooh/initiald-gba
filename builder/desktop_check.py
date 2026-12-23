"""Bind each native smoke test to the exact desktop sources and output files."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
DIST = ROOT / 'dist'
APP = 'InitialDRomBuilder.app/Contents/'
EXE = 'InitialDRomBuilder.exe'
MAC = APP + 'MacOS/InitialDRomBuilder'
TARGETS = {'windows': (EXE,), 'macos': (MAC, APP + 'Info.plist', APP + '_CodeSignature/CodeResources')}
FILES = TARGETS['windows'] + TARGETS['macos']


def check(ok, msg):
    if not ok:
        raise RuntimeError(msg)


def digest(file):
    h = hashlib.sha256()
    with file.open('rb') as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def source_id():
    # Normalize checkout line endings so Windows and macOS agree.
    files = [ROOT / name for name in ('go.mod', 'Info.plist', 'Makefile', 'desktop_check.py')]
    for pat in ('*.go', '*.m', '*.h', 'internal/**/*.go', 'cmd/**/*.go'):
        files.extend(ROOT.glob(pat))
    h = hashlib.sha256()
    for path in sorted(files, key=lambda p: p.relative_to(ROOT).as_posix()):
        h.update(path.relative_to(ROOT).as_posix().encode() + b'\0')
        h.update(path.read_bytes().replace(b'\r\n', b'\n') + b'\0')
    return h.hexdigest()


def record(platform):
    files = {}
    for name in TARGETS[platform]:
        f = DIST / name
        check(f.is_file() and not f.is_symlink() and DIST.resolve() in f.resolve().parents,
              'missing desktop build or unexpected link: ' + name)
        files[name] = digest(f)
    return {'source': source_id(), 'sha256': files}


def proof(platform):
    return DIST / (platform + '-check.json')


def verify_all():
    for platform in TARGETS:
        check(json.loads(proof(platform).read_text()) == record(platform),
              platform + ' desktop files or sources changed after testing')


def smoke(platform):
    expected = {'windows': 'win32', 'macos': 'darwin'}
    check(sys.platform == expected[platform], 'run on the target operating system')
    subprocess.run(['go', 'test', '-count=1', './...'], cwd=ROOT, check=True)
    before = record(platform)
    binary = DIST / TARGETS[platform][0]
    if platform == 'macos':
        app = DIST / 'InitialDRomBuilder.app'
        subprocess.run(['codesign', '--verify', '--strict', app], check=True)
        subprocess.run(['lipo', '-verify_arch', 'arm64', 'x86_64', binary], check=True)
        with tempfile.TemporaryDirectory() as tmp:
            for arch in ('arm64', 'x86_64'):
                thin = Path(tmp) / arch
                subprocess.run(['lipo', binary, '-thin', arch, '-output', thin], check=True)
                check(before['source'].encode() in thin.read_bytes(), 'stale macOS build: ' + arch)
    subprocess.run([binary, '--check-build', before['source']], timeout=20, check=True)
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / 'rejected.gba'
        p = subprocess.run([binary, '--restore', 'missing.chd', 'missing.tour', out],
                           cwd=tmp, timeout=20, capture_output=True)
        check(p.returncode == 1 and not out.exists(), 'invalid package was accepted')
    check(record(platform) == before, 'files changed during the desktop test')
    proof(platform).write_text(json.dumps(before, sort_keys=True) + '\n')
    print('Desktop checks passed', platform, before['source'])


if __name__ == '__main__':
    if sys.argv[1:] == ['--source-id']:
        print(source_id())
    elif len(sys.argv) == 2 and sys.argv[1] in TARGETS:
        smoke(sys.argv[1])
    else:
        sys.exit('Usage: desktop_check.py --source-id | windows | macos')
