# Initial D GBA Tour ROM Builder

This is the source for an offline desktop utility for the 0.8.0 night lighting build. It targets Windows x64 and macOS 12 or later on Apple silicon and Intel. This directory contains no release binaries, disc image, ROM or encrypted package.

## Using a packaged build

1. Extract the entire ZIP into one folder. Keep `InitialD-080.tour` alongside the app and EXE.
2. Open **InitialDRomBuilder.exe** on Windows or **InitialDRomBuilder.app** on macOS.
3. Select your original `gds-0033.chd`, then choose a new .gba filename. If prompted, locate `InitialD-080.tour` in the extracted folder.
4. Wait for the confirmation that the new ROM was verified. Keep existing saves backed up and use 128 KiB Flash.

The utility reads the complete GD image locally. It checks the file and uses its bytes to open a separate authenticated package of the fan port. It never decrypts the arcade program, reads individual disc files or uploads anything. It checks the ROM before writing and reads the saved file back. A different CHD compression or revision may have a different checksum.

| Input or output | Bytes | SHA-256 |
| --- | ---: | --- |
| gds-0033.chd | 236,940,011 | `9be8db03c0f75415373937545786ac6f6b9d12627f0f0584ff9f2f5cd414cf8e` |
| Lighting fix candidate | 33,554,432 | `d3658cc01eb6baaf254b0c62a611e7043784cc9708e3b6a08ee5a6e532393350` |

## Building the desktop tools

Use Go 1.22 or later and Python 3.9 or later. There are no third-party Go dependencies. From this directory, run `make check` for tests with synthetic input and `make windows` for the Windows GUI. On a Mac with Xcode command line tools, `make macos` builds a universal app and checks its ad hoc signature. This local build has no Developer ID signature or notarization.

The [source build guide](../BUILDING.md) covers a separate way to build the game. The ROM Builder utility needs the matching package for the exact release above. The original v0.8.0 tag and the earlier nameplate build have different hashes.

Run `python3 desktop_check.py windows` on Windows with the Windows build in `dist/`. The macOS target calls the equivalent check automatically. Each check runs the tests and launches the desktop binary with an invalid input. It saves a record of the exact sources and binaries that passed. Keep `windows-check.json` and `macos-check.json` in `dist/` with the desktop builds for the packaging step. These records stay out of the end-user ZIP.

## Private release checks

Only the maintainer needs this step. Keep the original files and the output ZIP outside the repository. After building both desktop targets in `dist/`, use a private workstation to run the following command with the verified inputs.

```sh
python3 release_check.py /private/gds-0033.chd /private/verified.gba /private/InitialDRomBuilder-0.8.0.zip
```

This checks the source and binary hashes against both desktop test records, then checks a local round trip, rejects a modified package, checks for overwrites and verifies the ZIP contents. The round trip uses the actual desktop binary on Windows or macOS and a host build on Linux. Test both native file pickers on their target systems before announcing a release. Never commit the package or use real game files in CI.
