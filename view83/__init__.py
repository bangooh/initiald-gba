"""Render both opponent cameras from a local Native installation.

Only generator code is distributed. Generate the private sprite and projection headers after
staging the verified player, lamp and layout resources, before ARM compilation.
"""
from pathlib import Path
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile


EXPECTED = {
    "table20.h": "ce5caee503f7a098c4ffd7302833387727e2265a99876b0f2e979b7f72e540ff",
    "asset9.h": "5b06dca0a1103e1bc54a71ef01afb9abcc6ba104b4918ac1902b1bc96b3c0b47",
    "wheel7.h": "d8d8b2335ae7933aaa3f42c511947c8ae620ba2c9a7db0522a4330a567826863",
    "lowpoints.h": "e67c8af7ec89bebdd2c4cc00e8a1e3fa97847a83f0c0c829919ee2e630130929",
    "lowmap.h": "70dcb97c5e0045f580268c6fa86c9358cf4fd8f63f9d0382215cc6707a9f47c3",
    "lowdata.h": "55bccb5f9bdd6b8c321783e1df15975cd29dc1bddd36cf1b681e88a77fbff9d4",
}


def generate(native, work):
    """Generate the header set in work/share46. No intermediate is cached."""
    native = Path(native).resolve(strict=True)
    work = Path(work).resolve(strict=True)
    destination = work / "share46"
    def target(filename):
        return work / "common51" / filename if filename == "table20.h" else destination / filename
    if any(target(filename).exists() for filename in EXPECTED):
        raise FileExistsError("Render into a fresh stage without generated vehicle headers")
    script = Path(__file__).with_name("render.py").resolve()
    with tempfile.TemporaryDirectory(prefix=".view83-", dir=work) as scratch:
        env = dict(os.environ, OPENBLAS_NUM_THREADS="1", OMP_NUM_THREADS="1",
                   TMPDIR=scratch, PYTHONDONTWRITEBYTECODE="1")
        subprocess.run([sys.executable, "-B", str(script), str(native), str(work), scratch],
                       cwd=scratch, env=env, check=True)
        for filename, expected in EXPECTED.items():
            path = Path(scratch) / filename
            if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
                raise ValueError(f"Vehicle render mismatch in {filename}")
        for filename in EXPECTED:
            target(filename).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(Path(scratch) / filename, target(filename))
    return tuple(EXPECTED)
