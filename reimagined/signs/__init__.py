"""Create route-dependent signs from the Native course meshes and textures."""
import os
from pathlib import Path
import subprocess
import sys


def build(native: Path, output: Path):
    env = dict(os.environ, TOUR_NATIVE=str(native.resolve()), OPENBLAS_NUM_THREADS='1',
               PYTHONOPTIMIZE='0', PYTHONPATH=str(Path(__file__).resolve().parents[2]))
    subprocess.run([sys.executable, '-B', '-m', __name__], cwd=output, env=env, check=True)
