"""Regenerate byte-identical Tour vehicle banks from Reimagined's Native tree.

The course and tuning generators must already have populated course.json and
grip21/data.h and tune22/shop_data.h. All render intermediates are local to a temporary tree.
"""
import csv
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
INPUTS = ('grip21/data.h', 'tune22/shop_data.h')
OUTPUTS = (
    'build/s30/cars19.bin', 'build/s30/poseWords30.bin', 'build/poses19.h',
    'common51/gain.h', 'common51/mean51.h',
    'camera39/measures.h', 'sight44/fit.h', 'rigid45/shape.h',
    'motion41/geometry.bin', 'ride42/surfaces.bin',
    'build/p23/player23.h', 'build/p23/preview20.bin', 'build/p23/playerArt20.bin',
    'build/p23/playerWords20.bin', 'build/p23/playerQuad23.bin', 'coach43/tables.h',
    'color46/plate/plate46.h', 'color46/words.bin', 'color46/quad.bin',
    'color46/lamps.bin', 'color46/trueno.bin', 'color46/turn.bin',
    'compact46/layout.bin', 'corner43/contact.bin', 'garage/catalog.h',
    'garage/turn22/turn.bin', 'garage/wheels25/spin.bin', 'lamp34/lights.bin',
    'lamp34/offsets.h', 'look24/look.bin', 'rival/car18.h', 'rival24/data.h',
    'roof48/lights.bin', 'share46/clear46.h', 'share46/layout46.h',
    'share46/tire46.h', 'share46/upload46.h', 'spin44/rear.bin',
)
ENGINE = ('spin44/rear.h', 'garage/turn22/turn.h', 'garage/wheels25/spin.h',
          'lamp34/lamp.h', 'tune22/tune.h')


def _manifest():
    expected = {}
    for table in ('inputs.csv', 'r75.csv'):
        with (ROOT/table).open(encoding='ascii', newline='') as stream:
            for row in csv.DictReader(stream):
                if row['path'] in OUTPUTS + INPUTS:
                    part = (int(row.get('offset', 0)), int(row['size']), row['sha256'])
                    expected.setdefault(row['path'], []).append(part)
    return {key: sorted(parts) for key, parts in expected.items()}


def _check(folder, key, expected):
    data = (folder/key).read_bytes()
    # surfaces.bin is referenced by three ROM symbols. Check all contiguous
    # ranges independently and reject extra bytes before or after each part.
    end = 0
    for offset, size, sha in expected[key]:
        if end != offset or hashlib.sha256(data[offset:offset+size]).hexdigest() != sha:
            raise ValueError(f'R75 vehicle data mismatch for {key} at {offset}')
        end += size
    if len(data) != end:
        raise ValueError(f'R75 vehicle size mismatch for {key}')
    return data


def _publish(work, output, targets=OUTPUTS):
    expected = _manifest()
    # Verify every target before copying the first file to the shared stage.
    checked = [(key, _check(work, key, expected)) for key in targets]
    for key, data in checked:
        path = output/key
        if path.exists() and path.read_bytes() != data:
            raise FileExistsError(f'Conflicting output {path}')
    for key, data in checked:
        path = output/key
        if not path.exists():
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open('xb') as stream:
                stream.write(data)
    return tuple(key for key, _ in checked)


def _prepare(work, output):
    from extras.palette import CAR_PALETTE, dark, rgb, rgb565

    # Copy only converter code. Never allow a previous run's output into a bake.
    for path in HERE.rglob('*'):
        if path.name in ('__init__.py', 'test_vehicles.py'):
            continue
        if path.is_file() and path.suffix in ('.c', '.cpp', '.s', '.py'):
            dest = work/path.relative_to(HERE)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, dest)
    for name in ENGINE:
        (work/name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT/'engine'/name, work/name)
    shutil.copyfile(output/'course.json', work/'course.json')
    expected = _manifest()
    for key in INPUTS:
        (work/key).parent.mkdir(parents=True, exist_ok=True)
        (work/key).write_bytes(_check(output, key, expected))

    # Only the first 48 OBJ colours are used by these converters.
    day = rgb565(list(map(rgb, CAR_PALETTE)))
    night = dark(day.ljust(512, b'\0'), 'obj')[:len(day)]
    (work/'build').mkdir()
    (work/'build/game-car.pal').write_bytes(day)
    (work/'build/moon-car.pal').write_bytes(night)


def _previews(work):
    """Deduplicate R19 rival banks and retain pose two of each menu preview."""
    from reimagined.screens.panels import merge

    raw = (work/'arcade/cars/cars.bin').read_bytes()
    frame = 64*32
    bank = 9*frame
    if len(raw) != 31*bank:
        raise ValueError('Bad rival pose count')
    unique = {}
    indices = [unique.setdefault(raw[i:i+bank], len(unique)) for i in range(0, len(raw), bank)]
    header = 'static const u8 bank19[31]={' + ','.join(map(str, indices)) + '};\n'
    (work/'build/poses19.h').write_text(header, encoding='ascii', newline='\n')
    selected = b''.join(item[2*frame:3*frame] for item in unique)
    index, pool = merge(struct.iter_unpack('<4I', selected))
    ids = b''.join(struct.pack('<H', index[key]) for key in struct.iter_unpack('<4I', selected))
    words = struct.pack(f'<{len(pool)}I', *pool)
    if selected != b''.join(words[k*4:k*4+16] for k, in struct.iter_unpack('<H', ids)):
        raise ValueError('Rival menu pixel mismatch')
    out = work/'build/s30'
    out.mkdir(exist_ok=True)
    (out/'cars19.bin').write_bytes(ids)
    (out/'poseWords30.bin').write_bytes(words)


def _run(work, native):
    workers = 2
    env = dict(os.environ, OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1',
               PYTHONDONTWRITEBYTECODE='1')
    env.pop('PYTHONOPTIMIZE', None)

    def run(*args, stdout=None):
        subprocess.run(args, cwd=work, env=env, check=True, stdout=stdout)

    def python(script, *args):
        run(sys.executable, '-B', script, *map(str, args))

    python('garage/catalog.py', native)
    python('rival/car18.py')
    python('rival24/generate.py', native)
    _previews(work)
    python('coach43/tables.py', native)
    python('camera39/bake.py', native)
    python('motion41/geometry.py')
    python('sight44/fit.py', '--out', 'sight44')
    python('rigid45/ratios.py')
    python('ride42/bake.py', native, 'measures', workers)
    python('garage/render/make.py', native, '--jobs', workers)
    python('garage/words.py')
    python('garage/preview/preview.py', native)
    python('pack.py')
    python('corner43/bake.py', native)
    python('garage/render/trueno.py', native)
    python('garage/turn22/build.py', native, workers)
    python('garage/wheels25/bake.py', native, workers)
    python('lamp34/generate.py', native, native/'src')
    python('color46/generate.py')
    python('color46/plate/generate_plate.py')
    python('color46/reset.py')
    python('roof48/pack.py')
    python('spin44/bake44.py', native, 'spins', workers)
    python('spin44/pack44.py', 'spins')

    # Union the decoded body, steering, lamp and wheel states on the host.
    cc = os.environ.get('CC', 'cc')
    cxx = os.environ.get('CXX', 'c++')
    run(cc, '-O3', '-std=c11', '-I.', 'compact46/mask.c', 'compact46/banks.s',
        '-lm', '-o', 'compact46/mask')
    with (work/'compact46/mask.bin').open('wb') as stream:
        run(str(work/'compact46/mask'), stdout=stream)
    python('compact46/bake.py')
    python('share46/layout_small.py', '.', 'share46')
    python('share46/clear.py')
    python('share46/uploads.py', 'share46')
    python('share46/tire.py', '.', 'share46')

    # Invoke Reimagined's own stock part assembler for the tuning preview.
    sources = ('car_material_rebuild', 'car_assembly', 'car_visibility',
               'car_appearance_config', 'car_wheel_offsets', 'car_render_frame', 'matrix')
    tmp = work/'tuning'
    tmp.mkdir()
    link = ['-fuse-ld=lld', '-Wl,-Xlink=/force:unresolved'] if os.name == 'nt' else []
    run(cxx, '-std=c++20', '-O0', '-ffp-contract=off', '-fno-fast-math',
        '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', *link, '-I.',
        '-I'+str(native/'src'), 'look24/source.cpp',
        *(native/'src'/f'original_{s}.cpp' for s in sources), '-o', tmp/'produce')
    python('look24/generate.py', native, tmp)
    python('common51/bake.py')
    python('common51/ride51.py', 'common51/mean51.h')


def build(native: Path, output: Path):
    """Write only validated R75 targets into the shared output directory."""
    native, output = Path(native).resolve(), Path(output).resolve()
    if not (native/'data/original_models/car_catalog.json').is_file():
        raise FileNotFoundError('Expected a Native directory with original_models')
    with tempfile.TemporaryDirectory(prefix='tour-vehicles-', ignore_cleanup_errors=os.name == 'nt') as name:
        work = Path(name)
        _prepare(work, output)
        _run(work, native)
        return _publish(work, output)
