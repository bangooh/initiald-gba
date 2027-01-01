# Initial D GBA desktop builder 0.8.4

This offline utility follows the workflow of Bangoo’s Diablo GBA ROM Builder. To use a packaged build, see [English](README-EN.txt) or [한국어](README-KO.txt). The source tree contains no GD image, encrypted package or ROM. To build the game itself, follow the [source build guide](../BUILDING.md).

The Windows program reads a constant resource. The universal macOS application reads the same data in its Resources folder. The C core reads the GD as opaque input, authenticates the encrypted fan build using Zig's standard library, checks its SHA-256 and compares the written file with the verified bytes before publishing a new filename.

## Reproduce the local checks

Use a fresh directory on Linux with Zig 0.15.2, a C compiler, GNU binutils, Python 3.11 or newer, cryptography and macholib. The first command assumes the Zig executable is on PATH. Keep the owner's disc, verified private ROM and build outputs out of version control.

```sh
export ZIG="$(command -v zig)"
mkdir -p build dist/Windows
python3 -B package_data.py /private/gds-0033.chd /private/InitialD-GBA-v0.8.4.gba build/InitialD-084.idpkg
sh compile.sh host
sh compile.sh windows
sh compile.sh macos
cp build/InitialDRomBuilder-0.8.4.exe dist/Windows/
python3 -B tests/verify.py /private/gds-0033.chd /private/InitialD-GBA-v0.8.4.gba
python3 -B release_zip.py
```

The final command runs both static checks and writes a ZIP to dist/ using an explicit list of files. It verifies the ZIP contents and the macOS executable permission. The test reports stay in build/.

Fresh packaging creates a random salt and nonce. Compare the recovered ROM with the target hash in src/config.h. To reproduce the original data-dependent checks with the exact same package, copy the existing private app resource into the build directory in place of running package_data.py.

The Windows build uses read-only data in the EXE. The macOS UI uses the bundled AppleScript for native file selection and messages. The launcher passes arguments directly. After a successful build, you can reveal the new file in Finder. The builder never runs the ROM.

The tests in tests/ exercise both bundled resources through the Linux drivers. They check the launcher version, reject a package header from the previous release, verify both input files are unchanged, and inspect the Windows and macOS version metadata. These results do not certify security, signing by an identified publisher, notarization, or a native Windows or macOS launch.
