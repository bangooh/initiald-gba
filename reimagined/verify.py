"""Identify PC inputs by their content, including an exported tree without .git."""
import hashlib
from pathlib import Path

REVISION = "3a5788319d0fbbef699b0913a80d0639711026fd"
SOURCES = ("Native/src", "Native/vendor/lz4",
           "Assets/Scripts/Idas3ChallengerAnimation.cs", "Assets/Resources/Challenger")
DATA = tuple("Native/data/" + item for item in (
    "courses", "original_assets", "original_audio", "original_course_lighting",
    "original_frontend", "original_models", "original_physics", "original_rival",
    "original_tuning"))
TEXT = {".h",".cpp",".inc",".inl",".cs",".hpp",".c",".json",".md",".txt",".shader",".meta",".csv"}


def included(path):
    if path.startswith("Native/data/original_audio/streams/"):
        return path.count('/') == 4
    if path.startswith("Native/data/original_assets/rival_dialog/"):
        short = path.split("rival_dialog/",1)[1]
        return short in ("dialog.idasdialog","bunta.idasdialog") or (
            short.startswith("banks/rival_bg") and short.endswith("/textures/textures.idastex"))
    return True


def tree_hash(root, paths):
    """Hash paths as well as bytes. Ignore untracked platform metadata."""
    h = hashlib.sha256()
    count = 0
    for name in paths:
        src = root/name
        if not src.exists() or src.is_symlink() or not src.resolve().is_relative_to(root):
            raise ValueError(f"Missing or unsafe PC input {name}")
        for path in sorted(src.rglob('*'), key=lambda p: p.relative_to(root).parts) if src.is_dir() else [src]:
            if path.is_symlink():
                raise ValueError(f"Unexpected symbolic link in {name}")
            key = path.relative_to(root).as_posix()
            if path.name in (".DS_Store","Thumbs.db") or path.name.startswith("._"):
                continue
            if path.is_dir() or not included(key):
                continue
            if not path.is_file():
                raise ValueError(f"Invalid PC resource {key}")
            if path.suffix.lower() in TEXT:
                sha = hashlib.sha256(path.read_bytes().replace(b'\r\n',b'\n'))
            else:
                with path.open('rb') as f:
                    sha = hashlib.file_digest(f,'sha256')
            h.update(key.encode('utf-8') + b'\0' + sha.digest())
            count += 1
    return count, h.hexdigest()
EXPECTED = {
    'Native/src': (461, 'b93218b5e8c2d560ce04d71a3610e66ae824d426d8c24e4b8f88a6744d064fc7'),
    'Native/vendor/lz4': (6, 'e56bddcd4a7d49d9d4d02671ea3ffba8a432f76382d4f38ba94fb186dac740f9'),
    'Assets/Scripts/Idas3ChallengerAnimation.cs': (1, 'c0ce56544e882d5116c08edbb278cb6372215569a57d9a720b44b1143af45834'),
    'Assets/Resources/Challenger': (16, '0fdbe3d3238d3f6606ac9f79748682c873ca1b819ca844bac368263e04eca26d'),
    'Native/data/courses': (25, '5cc76252d1df7080c9f99973e788d6851685fdf71accc02794b6f39b87c4db50'),
    'Native/data/original_assets': (7104, 'bd775bf1cb672b3ea2d8ae6a0c659069327f5dc759bee8a888dbf09ad4892986'),
    'Native/data/original_audio': (298, '7839441b9f06c1b0cb4fb79b01f67d86c8e49f634642f13aada54a871d945a5d'),
    'Native/data/original_course_lighting': (8, '9efebde79a8ed9c29412c1e5adaf9b88a478028a45c9be91ea602855700e72f8'),
    'Native/data/original_frontend': (1, 'ace1711037364d8107535034f894feeb97efa06f1c95c9a8bdad15be5481c3ba'),
    'Native/data/original_models': (8121, '7df707b8235b2c0cf19ee05e59c2d52798a2208f050af81595bbc46fda9601b5'),
    'Native/data/original_physics': (36, 'f77db83d39d3c7ef040adb04ac5d1eaddd2fe2da63fe732bdd43cbd3963652c6'),
    'Native/data/original_rival': (22, '6660daa760f0b7f076fa0802a7a8e1ad65335107bf678c9935f17ec883f3e8fc'),
    'Native/data/original_tuning': (2, '2a769dd51fabbd4566f01e767503b52355442c5c1e95d8f815ef4fd479081506'),
}


def verify(root):
    root = Path(root).resolve(strict=True)
    results = {}
    for name, expected in EXPECTED.items():
        count, sha = tree_hash(root, [name])
        if (count,sha) != expected:
            raise ValueError(f"Reimagined {REVISION} needed. Check {name} "
                             f"({count} files, expected {expected[0]}).")
        results[name] = {"files": count, "sha256": sha}
    return results
