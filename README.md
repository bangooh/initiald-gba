# Initial D GBA Tour · v0.8.0

[릴리즈 노트](RELEASES.md) · [PC판 지정 커밋](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd)

**Source release.** Build locally on Linux x86-64 with the two repositories and the tools listed below. The output is `release/TR75RED6.gba`. The title screen shows `v 0.8.0` in the lower left. No game assets or ROM are distributed here.

R75 기반의 첫 소스 릴리즈입니다. 타이틀 왼쪽 아래에 `v 0.8.0`을 표시합니다. 버전 표시가 추가되어 이전 R75와 ROM 해시가 다릅니다. 저장 형식과 게임 코드는 그대로 유지했습니다.

두 저장소에서 **TR75RED6.gba**를 재현합니다. 이 저장소는 GBA 엔진과 변환 코드를 제공하고, [Reimagined의 지정 커밋](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd)에서 PC판 코드와 자료를 읽습니다. 변환과 빌드는 사용자의 컴퓨터에서 실행됩니다. CHD, 별도 게임 프로그램, 기존 GBA ROM, 이전 변환 폴더는 필요하지 않습니다.

## 준비

Linux x86-64에서 두 저장소의 소스를 준비합니다. 표의 버전으로 빌드를 검증했습니다.

| 도구 | 검증 버전 |
| --- | --- |
| Python | 3.12 |
| NumPy · SciPy · Pillow | [requirements.txt](requirements.txt) |
| C · C++20 | GCC · G++ 14.2.0 |
| FFmpeg | 7.1.6 |
| Zig | 0.15.2 |
| Arm GNU GCC · binutils | 14.2.1 · 2.44 |

Git, Python 가상 환경, 호스트용 C/C++ 컴파일러와 zlib 개발 파일, FFmpeg, Zig와 Arm 도구를 설치합니다. `zig`, `arm-none-eabi-gcc`, `arm-none-eabi-nm`, `arm-none-eabi-size`를 PATH에서 찾을 수 있어야 합니다. Zig의 경로는 환경 변수 `ZIG`로 지정해도 됩니다. 대소문자를 구분하는 파일 시스템에서 실행하세요.

## 두 저장소로 빌드

비어 있는 작업 폴더에서 시작합니다. PC판 저장소는 필요한 폴더만 체크아웃합니다. 두 번째 저장소를 이미 전체 체크아웃했다면 같은 커밋의 루트를 입력으로 지정할 수 있습니다.

```sh
git clone --depth 1 https://github.com/bangooh/initiald-gba.git
git clone --filter=blob:none --no-checkout https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined.git reimagined-pc
git -C reimagined-pc sparse-checkout set --cone Native/src Native/vendor/lz4 Native/data/courses Native/data/original_assets Native/data/original_audio Native/data/original_course_lighting Native/data/original_frontend Native/data/original_models Native/data/original_physics Native/data/original_rival Native/data/original_tuning Assets/Resources/Challenger Assets/Scripts
git -C reimagined-pc checkout --detach 3a5788319d0fbbef699b0913a80d0639711026fd

cd initiald-gba
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
python3 -B tour.py doctor
python3 -B build_pc.py ../reimagined-pc ../tour-r75
```

두 폴더를 이미 준비했다면 마지막 한 줄만 실행하면 됩니다. 첫 인수는 `Native`와 `Assets`가 있는 폴더이고, 두 번째는 두 저장소 밖에 새로 만들 출력 폴더입니다. 성공한 다음 아래 명령으로 ROM을 한 번 더 검사할 수 있습니다.

```sh
(cd ../tour-r75/release && sha256sum -c SHA256SUMS)
```

| 출력 | 내용 |
| --- | --- |
| `release/TR75RED6.gba` | 33,554,432바이트, FLASH 128 KiB |
| `release/tour.elf` | 같은 빌드의 심벌을 포함한 실행 파일 |
| `release/SHA256SUMS` | 최종 ROM 검사용 해시 |
| `verification.json` | PC 입력 묶음별 해시, 변환 단계, 링크 검사 결과 |
| `Tour/` | 이 빌드에서 생성한 중간 파일 |

**v0.8.0 ROM의 SHA-256**은 `0f5c8361720db585f0be54a4560e4898ea46366759cabbe7e246937534138bf8`입니다.

## 검증 방식

1. [입력 검사](reimagined/verify.py)가 지정한 PC판의 경로와 내용 16,101개를 묶음별로 확인합니다. 체크아웃한 PC 소스를 호스트에서 컴파일하고 실행하므로, 검사에 통과한 소스만 사용하고 빌드 도중 두 폴더를 수정하지 마세요.
2. 화면, 주행 및 메뉴 오디오, 대전 후 음악, 18개 코스 경로와 오브젝트, 물리와 상대차, 대사와 엔딩, 차량 그래픽을 순서대로 생성합니다. 스태프롤은 PC판에서 그린 원본 글자를 인식해 GBA 글꼴로 조판합니다.
3. [링크 섹션 268개](r75.csv)와 [추가 입력 72개](inputs.csv)를 대조합니다. 세 섹션이 한 파일을 공유하므로 실제 파일 수는 338개입니다.
4. 모든 항목이 일치하면 [ARM 빌드](rom.py)가 ROM 내부의 각 섹션, 메모리 범위, 저장 형식과 전체 SHA-256을 다시 검사합니다. 마지막 검사까지 통과해야 `release/`가 생성됩니다.

빌더는 두 소스 폴더 외부의 이전 게임 파일을 검색하지 않습니다. 출력과 원본 데이터는 개인 환경에 보관하세요. 이 저장소에는 원본 게임 파일, 변환한 그래픽·음원, 실행 ROM과 저장 파일을 넣지 않습니다.

## 문제가 발생할 때

- 입력 확인 단계에서 실패하면 PC판 커밋과 오류가 가리키는 폴더가 모두 체크아웃됐는지 확인하세요. Git LFS 포인터만 남아 있거나 파일 일부가 빠지면 검사가 실패합니다.
- 기존 출력 경로를 덮어쓰지 않습니다. 실패한 실행의 기록을 보존하려면 새 이름을 지정하세요. 변환을 시작한 뒤에는 출력 폴더의 `verification.json`과 터미널 로그에서 중단 위치를 확인할 수 있습니다.
- 메모리가 부족하면 다른 빌드를 종료하고 작업 폴더와 임시 폴더의 여유 공간을 확인하세요. 코스 오브젝트 변환기는 각 단계가 끝날 때마다 해당 프로세스를 종료해 메모리를 반환합니다.
- 디스크 형식을 연구하는 기존 `tour.py` 명령과 시험 결과는 [GD 판독 기록](DISC.ko.md)에 정리했습니다. `doctor`의 `native_audio` 필드는 해당 디스크 경로의 선택 설정이며 두 저장소 빌드에는 영향을 주지 않습니다.

게임 자료가 없는 환경에서는 `python3 -B -m unittest discover`로 입력 검증, 변환기 동작, 링크 차단과 출력 보호를 검사할 수 있습니다.
