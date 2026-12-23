# Building Initial D GBA Tour

[Project overview](README.md) · [한국어 빌드 가이드](BUILDING.ko.md) · [Release notes](RELEASES.md)

**Build the ROM locally from two repositories.** This repository provides the GBA engine and conversion tools. The [pinned Reimagined revision](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd) supplies the PC source and resources that the converter reads. You can start from these two checkouts without a CHD, a separate arcade executable, or an existing GBA ROM.

This source release contains no game assets or playable ROM. Keep the source game data, converted graphics and audio, ROMs, and save files out of Git.

## Current build

The commands below build `main`, which adds 54° headlights and three-character driver plates. The title still shows `v 0.8.0`. For the original release, follow the [tagged build instructions](https://github.com/bangooh/initiald-gba/blob/7776b083b01032a64786aaf07581e01f1588559f/README.md) and use the [release checksum](RELEASES.md#local-build-output).

### 1. Prepare the toolchain

Use a case-sensitive filesystem on Linux x86-64. Install Git, Python with `venv` and `pip`, the zlib development headers, and the tools below. The table lists the tested toolchain.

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
b7f9b2cbdc33e488012d25d8476ab3aee57a0677ffcb2785d68aa482f9e613f5
```

To check the driver plate in game, enter a driver name and start a race in chase view. The first three characters should appear on the rear plate.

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
4. [plates.py](plates.py) locates the rear plate in each of the 1,855 car poses before compilation. It checks that the plate fits within the sprite strips.
5. [rom.py](rom.py) links the ARM code, verifies the embedded sections, checks memory limits and the save type, and compares the complete ROM with the expected SHA-256. The `release/` directory appears only after all checks pass.

## What was tested

The driver plate build used previously converted inputs checked against the manifests. We did not repeat the full PC conversion for this change. Host tests covered 35 cars at 53 angles, including short names and suspension movement.

In mGBA, the plate read `BAN` for driver `BANGO` in all 3,298 chase-view frames from the 11 recorded clips. The other 558 frames used the bumper view. Compared with the previous 54° build, driving state matched in all clips and there were no missed frames. The opponent sprite used a different angle in 19 frames of a Bunta pass. These checks cover the recorded sections only.

On the tagged v0.8.0 build, both views completed Akina downhill in mGBA 0.10.5. Each run restored its saved result and a 12,673-frame ghost after a cold boot. Physical cartridge testing is pending.

## Troubleshooting

- **Input verification failed.** Check the Reimagined commit and the directory named in the error. Missing files, local edits, and unresolved Git LFS pointers can all cause a mismatch.
- **Output directory already exists.** Choose a fresh path for the next build. This preserves the previous attempt’s verification report and intermediate files.
- **Conversion stopped.** Check the terminal output and `verification.json` in the output directory. If the compiler ran out of memory, close other builds and check the available space in both the working and temporary directories.
- **Using a GD image.** The separate disc inspection commands and their limitations are documented in the [GD research notes in Korean](DISC.ko.md).

To run the regression tests without game data, activate the virtual environment and run this command from the repository root.

```sh
python3 -B -m unittest discover
```
