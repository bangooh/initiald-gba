"""Build Initial D GBA v0.8.3 from a local copy of the pinned Reimagined repository."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

import rom
from reimagined import verify

HERE = Path(__file__).resolve().parent
STAGES = ('screens','sounds','after','tracks','physics','ending','vehicles')


def check_paths(root, output):
    root = root.resolve(strict=True)
    if not root.is_dir():
        raise ValueError('Specify the directory containing Native and Assets')
    if output.is_symlink() or output.exists():
        raise FileExistsError(f'Choose a new output directory: {output}')
    target = output.resolve()
    for source in (root, HERE):
        if target.is_relative_to(source):
            raise ValueError('The output directory must be outside both checkouts')
    return root, target


def save(target, state):
    draft = target/'verification.tmp'
    draft.write_text(json.dumps(state, indent=2, ensure_ascii=False)+'\n', encoding='utf-8')
    draft.replace(target/'verification.json')


def run_stage(stage, native, output):
    if stage not in STAGES:
        raise ValueError(f'Unknown converter {stage}')
    # Each subprocess releases its temporary memory before the next conversion.
    env = dict(os.environ, PYTHONPATH=str(HERE), OMP_NUM_THREADS='1',
               OPENBLAS_NUM_THREADS='1', PYTHONDONTWRITEBYTECODE='1')
    for key in ('VER3_NATIVE','TOUR_NATIVE','PYTHONOPTIMIZE','IDAS3_MUSIC_BAND_LIMITED'):
        env.pop(key,None)
    cmd = ('from pathlib import Path\nimport sys\n'
           f'from reimagined.{stage} import build\n'
           'build(Path(sys.argv[1]), Path(sys.argv[2]))')
    subprocess.run([sys.executable,'-B','-P','-c',cmd,native,output], cwd=output,
                   check=True, env=env, stdout=sys.stderr)


def build(root, target):
    root, target = check_paths(root, target)
    if sys.version_info < (3,11) or not __debug__:
        raise RuntimeError('Use Python 3.11 or later without -O')
    _, versions = rom.tools()
    for tool in (os.getenv('CXX','c++'), os.getenv('CC','cc'), 'ffmpeg'):
        if shutil.which(tool) is None:
            raise FileNotFoundError(f'Missing build tool: {tool}')
    print('Checking Reimagined sources and resources...', file=sys.stderr, flush=True)
    verified = verify.verify(root)
    target.mkdir(parents=True, mode=0o700, exist_ok=False)
    data = target/'Tour'
    data.mkdir()
    state = dict(revision=verify.REVISION, sources=verified, tools=versions,
                 target_sha256=rom.REFERENCE, stages=[], rom_built=False)
    save(target,state)
    try:
        for step, name in enumerate(STAGES,1):
            print(f'[{step}/{len(STAGES)}] {name}', file=sys.stderr, flush=True)
            start = time.monotonic()
            run_stage(name,root/'Native',data)
            results = rom.report(data)
            state['stages'].append(dict(name=name, seconds=round(time.monotonic()-start,2),
                                        counts={k:v["counts"] for k,v in results.items()}))
            save(target,state)
        state['inputs'] = rom.report(data)
        if not rom.ready(state['inputs']):
            bad = [r['name'] for section in state['inputs'].values()
                   for r in section['files'] if r['status']!='match']
            raise ValueError('Missing or different R75 inputs: '+', '.join(bad))
        print('Verified 268 sections and 72 runtime inputs. Linking...',file=sys.stderr,flush=True)
        state['link'] = rom.link(data, target/'release', root/'Native')
        state['rom_built'] = True
    except Exception as error:
        state['error'] = str(error)
        raise
    finally:
        save(target,state)
    return state


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reimagined', type=Path, help='PC repository root, containing Native and Assets')
    parser.add_argument('output', type=Path, help='new directory outside both repositories')
    args = parser.parse_args()
    try:
        result = build(args.reimagined,args.output)
        print(result['link']['rom_sha256'],args.output.resolve()/'release'/rom.TARGET)
    except (OSError,ValueError,RuntimeError,subprocess.CalledProcessError) as error:
        print(f'v0.8.3 build stopped: {error}',file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
