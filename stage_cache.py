"""Reuse verified conversion stages after validating a fresh private input.

The per-stage hashes cover a sorted inventory including every relative name,
byte length and SHA-256. A previous run never supplies trusted digests or code.
"""
from pathlib import Path
import hashlib
import json
import os
import tempfile

# Deterministic outputs for this revision, including intermediate files.
EXPECTED = {
    'graphics': 'ccc7d0547f9dc4c4fd8f1280254c3bc21ef5ae0c985531b4faeb94e1b95cd72d',
    'hud': '82025f2525aba5dbe875d0d6956867695abeac1db94bd9d4e97081d0a3a5f88c',
    'course': '627d5171d7ec168437c32dac9880672d336da8989a51f9549f51f1bfa83d763b',
    'tables': '318ea8ea16eb4fbed2f702d40f97f6229c2ead64925bc9c12e6b7bc237ed13f1',
    'extras': 'e4709de15055c6e912a50a9a18db26127fee7bf4fa34b6579b05b38ada4fdc21',
    'audio': 'c1f20fc42ab7642fc7856fb5d7635d4fda47276ae7d1d9b497bc370d4f9e2b7f',
    'sky': '871172746d43e251d48816094b943addd6ead6c9e917529869a18ca328809c38',
    'chassis': 'a52e4121ce564d6d5b798aa5c2d3f6b52ca44a30faa096d2a34f1060e9a6d33a',
    'landscape': 'ad0ba4ed4c27a32b7e641100aa4e88a186a6a9732e7b05ba2306af25955bcacd',
    'story': '7eff17d807f3506317457f2059098f2804dcac920bf59401b29237cda40f6c1d',
    'packing': '4f78b508d21b6230914379091632311c739d02da6bdc5885a36904bde759789a',
    'packing_native': '2424b8b2cfe7c2c5309db35755ecf4605fce32541a6ae2d1e3a078459e8d6d48',
}

VERSION = 1


def fingerprint(records):
    return hashlib.sha256(json.dumps(records, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def entries(root):
    result = {}
    for p in sorted(root.rglob('*')):
        if p.is_symlink():
            raise ValueError('Symlink in generated output')
        if not p.is_dir():
            if not p.is_file():
                raise ValueError('Unexpected file in generated output')
            with p.open('rb') as f:
                result[p.relative_to(root).as_posix()] = [
                    p.stat().st_size, hashlib.file_digest(f, 'sha256').hexdigest()]
    return result


def read_index(previous, identity):
    if previous is None:
        return {}
    p = previous / 'conversion.json'
    try:
        if previous.is_symlink() or p.is_symlink() or not p.is_file() or p.stat().st_size > (1 << 20):
            return {}
        data = json.loads(p.read_bytes())
        if (isinstance(data, dict) and data.get('version') == VERSION and
                data.get('input') == identity and isinstance(data.get('stages'), dict)):
            return data['stages']
    except (ValueError, OSError, RecursionError):
        pass
    return {}


def restore(previous, destination, stage, records):
    """Copy to an isolated location. Publish only after checking every byte."""
    if previous is None or stage not in EXPECTED or not isinstance(records, dict):
        return False
    try:
        if fingerprint(records) != EXPECTED[stage]:
            return False
    except (RecursionError, ValueError):
        return False
    with tempfile.TemporaryDirectory(dir=destination.parent, prefix='.reuse-') as tmp:
        staging = Path(tmp)
        for name, (size, sha) in records.items():
            relative = Path(name)
            if (relative.is_absolute() or '..' in relative.parts or
                    relative.as_posix() != name or '\\' in name):
                return False
            target = destination / relative
            if target.exists() or target.is_symlink():
                raise ValueError('Overlapping stage output: ' + name)
            source = previous
            try:
                for part in ('Tour', *relative.parts):
                    source = source / part
                    if source.is_symlink():
                        return False
                if not source.is_file() or source.stat().st_size != size:
                    return False
                with source.open('rb') as f:
                    data = f.read(size + 1)
            except OSError:
                return False
            if len(data) != size or hashlib.sha256(data).hexdigest() != sha:
                return False
            p = staging / relative
            p.parent.mkdir(parents=True, exist_ok=True)
            with p.open('xb') as f:
                f.write(data)
        for name in records:
            to = destination / name
            to.parent.mkdir(parents=True, exist_ok=True)
            os.rename(staging / name, to)
    return True


class Conversion:
    def __init__(self, output, previous, identity):
        self.root = output / 'Tour'
        self.root.mkdir()
        self.previous = previous
        self.index = read_index(previous, identity)
        self.data = dict(version=VERSION, input=identity, stages={})
        self.mode = {}
        self.files = {}

    def run(self, name, command):
        requested = self.index.get(name)
        reused = restore(self.previous, self.root, name, requested)
        if not reused:
            command()
        current = entries(self.root)
        if any(current.get(k) != v for k, v in self.files.items()):
            raise ValueError('A conversion changed an earlier output: ' + name)
        added = {k: v for k, v in current.items() if k not in self.files}
        self.files = current
        if fingerprint(added) == EXPECTED.get(name):
            self.data['stages'][name] = added
        elif name in EXPECTED:
            raise ValueError('Unexpected stage output, including intermediate files: ' + name)
        else:
            # A new, unpinned converter may change inputs to all later stages.
            self.index.clear()
        self.mode[name] = 'reused' if reused else 'generated'
