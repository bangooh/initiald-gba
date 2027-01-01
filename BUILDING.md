# Building Initial D GBA

[Project overview](README.md) · [한국어 빌드 가이드](BUILDING.ko.md) · [Release notes](RELEASES.md)

**Build the ROM locally from two repositories.** This repository provides the GBA engine and conversion tools. The [pinned Reimagined revision](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd) supplies the PC source and resources that the converter reads. You can start from these two checkouts without a CHD, a separate arcade executable, or an existing GBA ROM.

This source release contains no game assets or playable ROM. Keep the source game data, converted graphics and audio, ROMs, and save files out of Git.

## Current build

The commands below build `v0.8.4`. Use Arm GNU G++ as well as GCC for the wireless adapter. The final link now renders both opponent views from the same verified Native models. The ARM link stage updates the road, mountain background, roadside vegetation, projection tables and version label on a copy of verified conversion outputs. This version was tested with a pre-existing conversion cache. The [original build guide](https://github.com/bangooh/initiald-gba/blob/7776b083b01032a64786aaf07581e01f1588559f/README.md) and [release checksum](RELEASES.md#local-build-output) refer to the earlier release.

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

Make sure `cc`, `c++`, `ffmpeg`, `arm-none-eabi-gcc`, `arm-none-eabi-g++`, `arm-none-eabi-nm`, and `arm-none-eabi-size` are on your `PATH`. Put `zig` on your `PATH` or set `ZIG` to the executable's full path.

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

Your ROM is **`../tour-r75/release/InitialD-GBA-v0.8.4.gba`**. From the `initiald-gba` directory, verify the file with the generated checksum.

```sh
(cd ../tour-r75/release && sha256sum -c SHA256SUMS)
```

The 32 MiB ROM built from `main` has the following SHA-256 digest.

```text
3f46745d13f25153f41d8ce06df6a0344500cd484896b05c9f2f694773bdab25
```

To check the driver plate in game, enter a driver name and start a race in chase view. The first three characters should appear on the rear plate.

## Build outputs

| Path under `tour-r75/` | Contents |
| --- | --- |
| `release/InitialD-GBA-v0.8.4.gba` | 33,554,432-byte GBA ROM |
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

## Verification for v0.8.4

Use the complete conversion folder. The final link reads 75 foliage images under `build/actors/trees/art`, the `levels.csv` and `slots.csv` tables under `build/objects70`, and the `tiles.bin` and `tiny64.bin` sign banks under `sign63`. A cache containing only the two original manifests is incomplete. Keep the same Native directory available for the car hulls, course surfaces and fence posts.

The release check used verified conversion intermediates, regenerated the camera and terrain tables, compiled the ARM code and verified all 264 packed sections and the final image. It did not repeat the full PC conversion.

## Verification for v0.8.3

The 268 source sections are checked before packing. Shared banks are included once. The final build verifies the packed sections and the entire 32 MiB image. The two opponent views are built from the pinned PC models at a distance of 9 m. Use a Linux system with room for intermediate files. Generated tables are temporary and must stay out of Git. Verification used the existing conversion cache, not a repeat of all seven conversion stages.

## Verification for v0.8.2

An independent ARM rebuild from verified conversion files matched the full ROM tested in mGBA. All 268 linked sections passed verification. We did not rerun the full PC conversion. See the [release notes](RELEASES.md) for test coverage.

## Verification for v0.8.1

Two ARM builds from 338 verified conversion files produced identical ROMs. All 268 linked sections matched their expected hashes. The complete PC conversion was not repeated for this update. On Linux, 91 unit tests and 26 shared builder checks passed. Windows and macOS packages passed static checks. See [the release notes](RELEASES.md) for the driving, audio and save tests.

## Tests on earlier builds

### Audio and rival cars

We rebuilt twice from 338 verified conversion files. Both builds produced the same ROM. We also used the original GD image to test both desktop packages with the shared builder code on Linux. Both yielded that same ROM. We have not tested the native Windows or macOS interfaces.

We checked the first 600 race frames of all 36 course, direction and camera combinations in each emulator. In VBA Next 1.0.2 the number of frames with audio went from zero to 21,600. In mGBA 0.10.5 it stayed at 21,600. Neither core reported a buffer underrun. Automatic music selection changed in four VBA Next runs. Those cases also passed with the same track selected manually. Both cores completed a full Myogi chase-view run at the same frame as their respective baselines.

In 898 frames with a visible rival across both views, the number of frames with unequal horizontal and vertical scaling fell from 676 to zero. These results cover the tested emulators. Audio on physical GBA hardware and flash cartridges still needs verification.

### Earlier lighting checks

For the lighting fix, we rebuilt the game from 338 previously converted files after checking their hashes. We did not repeat the full PC conversion. The [offline desktop builder](builder/README.md) uses a separate encrypted package and a matching GD image.

In mGBA we replayed identical inputs on the driver plate build and this revision. Both completed all 36 runs across nine courses, two directions and two camera views. Finish times, ghost lengths, 128 KiB saves and cold-boot results matched. Across 439,036 frames, 61 of 62 fields matched exactly. The timer period differed by one tick on 50,376 frames. We recorded no missed frames or audio underruns.

We checked a further 3,856 night frames in both views. All 175,046 affected pixel samples matched the expected lighting. In eight frames during a Bunta pass on Irohazaka, the rival sprite held a different angle. Camera position and driving state matched.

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
