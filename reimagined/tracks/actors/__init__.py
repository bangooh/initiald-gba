"""Fit the terrain contact, texture and sign data into each course's OBJ bank."""
from pathlib import Path
import os
import subprocess
import sys


def build(native: Path, output: Path):
    env = dict(os.environ, TOUR_NATIVE=str(native.resolve()), OPENBLAS_NUM_THREADS='1',
               OMP_NUM_THREADS='1', PYTHONOPTIMIZE='0',
               PYTHONPATH=str(Path(__file__).resolve().parents[3]))
    subprocess.run([sys.executable, '-B', '-m', __name__], cwd=output, env=env, check=True)
