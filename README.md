# Initial D GBA Tour · v0.8.0

[Download v0.8.0 source](https://github.com/bangooh/initiald-gba/releases/tag/v0.8.0) · [Release notes](RELEASES.md) · [Korean guide](README.ko.md)

Initial D GBA Tour is a Game Boy Advance port of *Initial D Arcade Stage Ver. 3*. Race on nine courses in both directions, switch between rear and bumper views, and save your times and ghosts to 128 KiB Flash.

**Build the ROM locally from two repositories.** This repository provides the GBA engine and conversion tools. The [pinned Reimagined revision](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd) supplies the PC source and resources that the converter reads. You can start from these two checkouts without a CHD, a separate arcade executable, or an existing GBA ROM.

This source release contains no game assets or playable ROM. Keep the source game data, converted graphics and audio, ROMs, and save files out of Git.

## Build from `main`

The current branch uses a **54° headlight fan** in both rear and bumper views at night. The [v0.8.0 tag](RELEASES.md) keeps the original beam and checksum.

### 1. Prepare the toolchain

Use a case-sensitive filesystem on Linux x86-64. Install Git, Python with `venv` and `pip`, the zlib development headers, and the tools below. These are the versions used to verify this release.

| Tool | Tested version |
| --- | --- |
| Python | 3.12 |
| NumPy, SciPy, Pillow | Pinned in [requirements.txt](requirements.txt) |
| GCC and G++ with C++20 support | 14.2.0 |
| FFmpeg | 7.1.6 |
| Zig | 0.15.2 (exact version required) |
| Arm GNU GCC and binutils | 14.2.1 and 2.44 |

Make sure `cc`, `c++`, `ffmpeg`, `arm-none-eabi-gcc`, `arm-none-eabi-nm`, and `arm-none-eabi-size` are on your `PATH`. Put `zig` on your `PATH` or set `ZIG` to the executable's full path.

### 2. Get both repositories

Start in an empty directory. The commands below check out the GBA `main` branch and only the parts of Reimagined needed for the build. If you already have a full checkout of Reimagined at the [same commit](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd), you can use it directly.

```sh
git clone --branch main --depth 1 https://github.com/bangooh/initiald-gba.git
git clone --filter=blob:none --no-checkout \
  https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined.git reimagined-pc
git -C reimagined-pc sparse-checkout set --cone \
  Native/src \
  Native/vendor/lz4 \
  Native/data/courses \
  Native/data/original_assets \
  Native/data/original_audio \
  Native/data/original_course_lighting \
  Native/data/original_frontend \
  Native/data/original_models \
  Native/data/original_physics \
  Native/data/original_rival \
  Native/data/original_tuning \
  Assets/Resources/Challenger \
  Assets/Scripts
git -C reimagined-pc checkout --detach 3a5788319d0fbbef699b0913a80d0639711026fd
```

### 3. Convert the resources and build the ROM

Run the following commands from the same directory. The optional `doctor` check reports the cross-compiler versions and manifest counts. A value of `false` for `native_audio` is expected here.

```sh
cd initiald-gba
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
env -u VER3_NATIVE python3 -B tour.py doctor
python3 -B build_pc.py ../reimagined-pc ../tour-r75
```

Run Python without `-O` or `-OO`. The first argument to [build_pc.py](build_pc.py) is the Reimagined root containing `Native/` and `Assets/`. The second is a **new output directory outside both repositories**. The builder creates it and refuses to overwrite an existing directory. It compiles and runs code from the verified PC checkout, so leave both source trees unchanged during the build.

### 4. Verify the ROM

Your ROM is **`../tour-r75/release/TR75RED6.gba`**. From the `initiald-gba` directory, verify the file with the generated checksum.

```sh
(cd ../tour-r75/release && sha256sum -c SHA256SUMS)
```

The 32 MiB ROM built from `main` has the following SHA-256 digest.

```text
e6e9e7c6062f01a9f65b5a368cdfadbd78e3e28ee3308c480b7627a0f1ef43e8
```

The filename retains the R75 build name. Look for `v 0.8.0` in the lower-left corner of the title screen.

## Build outputs

| Path under `tour-r75/` | Contents |
| --- | --- |
| `release/TR75RED6.gba` | 33,554,432-byte GBA ROM |
| `release/tour.elf` | ARM executable with debugging symbols |
| `release/SHA256SUMS` | ROM checksum |
| `verification.json` | Input hashes, conversion stages, and link checks |
| `Tour/` | Intermediate files generated during conversion |

## What the builder checks

1. [verify.py](reimagined/verify.py) checks the paths and contents of 16,101 files from the pinned PC revision.
2. Seven conversion stages generate screens, audio, course geometry and objects, driving physics, rival data, dialogue, credits, and car graphics.
3. The builder compares [268 ROM sections](r75.csv) and [72 additional inputs](inputs.csv) against their expected hashes. Three sections share a single file, so the build uses 338 distinct files.
4. [rom.py](rom.py) links the ARM code, verifies the embedded sections, checks memory limits and the save type, and compares the complete ROM with the expected SHA-256. The `release/` directory appears only after all checks pass.

On the tagged v0.8.0 build, both views completed Akina downhill in mGBA 0.10.5. Each run restored its saved result and a 12,673-frame ghost after a cold boot. This release has yet to be tested on a physical cartridge.

## Troubleshooting

- **Input verification failed.** Check the Reimagined commit and the directory named in the error. Missing files, local edits, and unresolved Git LFS pointers can all cause a mismatch.
- **Output directory already exists.** Choose a fresh path for the next build. This preserves the previous attempt’s verification report and intermediate files.
- **Conversion stopped.** Check the terminal output and `verification.json` in the output directory. If the compiler ran out of memory, close other builds and check the available space in both the working and temporary directories.
- **Using a GD image.** The separate disc inspection commands and their limitations are documented in the [GD research notes in Korean](DISC.ko.md).

To run the regression tests without game data, activate the virtual environment and run this command from the repository root.

```sh
python3 -B -m unittest discover
```
