"""Build the two-platform offline distribution from tested binaries and an explicit file list."""
import hashlib
import json
import platform
import stat
import subprocess
import sys
import zipfile
from pathlib import Path

if not __debug__:
    raise RuntimeError("Run checks without Python -O")
root = Path(__file__).resolve().parent
dist = root / "dist"
build = root / "build"
outfile = dist / "InitialD-GBA-ROM-Builder-0.8.4.zip"
windows = "Windows/InitialDRomBuilder-0.8.4.exe"
app = "macOS/Initial D GBA ROM Builder.app/Contents/"
mac = app + "MacOS/builder"
payload = app + "Resources/InitialD-084.idpkg"
contents = [windows, mac, payload] + [app + n for n in (
    "Info.plist", "PkgInfo", "Resources/Builder.applescript", "_CodeSignature/CodeResources")]
members = {name: dist / name for name in contents}
members.update({name: root / name for name in ("README-EN.txt", "README-KO.txt", "LICENSE-Zig.txt")})

def digest(buf):
    return hashlib.sha256(buf).hexdigest()

results = json.loads((build / "results.json").read_text())
assert results["passed"] == len(results["tests"]) >= 28
assert {"app-version", "previous-package-version", "concurrent-save"} <= {case["name"] for case in results["tests"]}
assert results["rom_sha256"] == "f55f2a8cf60f19373bb7d423c30afc31eefccb703160f1309645dc7ae33e1323"
assert results["gd_sha256"] == "9be8db03c0f75415373937545786ac6f6b9d12627f0f0584ff9f2f5cd414cf8e"
for platform_name in ("win", "mac"):
    check = subprocess.check_output([sys.executable, "-B", f"tests/{platform_name}_check.py"], cwd=root)
    (build / f"{platform_name}-check.json").write_bytes(check)
    assert json.loads(check)["check"] == "static-only"
expected = {}
for name, path in members.items():
    assert path.is_file() and not path.is_symlink()
    data = path.read_bytes()
    expected[name] = digest(data)
    if name in (windows, mac):
        assert bytes(root) not in data, "Local build path found in executable"
    if name.endswith(".txt") and name.startswith("README"):
        assert all(s.encode() in data for s in ("0.8.4", results["rom_sha256"], results["gd_sha256"]))
    if name == payload:
        assert len(data) == 33554500 and data.startswith(b"IDGT084\x01")
    else:
        for unwanted in ("Initial D GBA Tour", "InitialD-GBA-Tour", "INITIAL D GBA TOUR", "0.8.1", "0.8.2", "0.8.3"):
            if name == windows:
                assert unwanted.encode("utf-16-le") not in data
            else:
                assert unwanted.encode() not in data
    assert expected[name] not in (results["rom_sha256"], results["gd_sha256"])
assert expected[windows] == results["windows_sha256"]
assert expected[mac] == results["macos_binary_sha256"]
assert expected[payload] == results["package_sha256"]
with zipfile.ZipFile(outfile, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
    for name, path in members.items():
        entry = zipfile.ZipInfo(name)
        entry.create_system = 3
        permissions = 0o755 if name in (mac, windows) else 0o644
        entry.external_attr = (stat.S_IFREG | permissions) << 16
        archive.writestr(entry, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=6)
with zipfile.ZipFile(outfile) as archive:
    assert archive.testzip() is None and archive.namelist() == list(members)
    for name in members:
        assert digest(archive.read(name)) == expected[name]
        mode = archive.getinfo(name).external_attr >> 16
        assert stat.S_ISREG(mode) and bool(mode & 0o111) == (name in (windows, mac))
    assert archive.read(windows).count(archive.read(payload)) == 1
report = {
    "zip": outfile.name, "bytes": outfile.stat().st_size, "sha256": digest(outfile.read_bytes()),
    "members": expected, "host": platform.system(), "rom_sha256": results["rom_sha256"],
    "native_windows_ui": False, "native_mac_ui": False, "host_checks": results["passed"],
}
(build / "archive.json").write_text(json.dumps(report, indent=2) + "\n")
print(json.dumps(report, indent=2))
