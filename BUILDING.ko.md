# Initial D GBA 빌드 가이드

[프로젝트 소개](README.ko.md) · [English build guide](BUILDING.md) · [릴리스 노트](RELEASES.md)

아래 명령은 타이틀에 `v0.8.4`을 표시하는 버전을 빌드합니다. ARM 링크 시 검증된 변환 캐시의 복사본에 도로와 산악 배경, 갓길 식생, 투영표와 버전 표기를 적용합니다. 이번 검증에는 기존 변환 캐시를 사용했습니다. [첫 릴리스의 빌드 안내](https://github.com/bangooh/initiald-gba/blob/7776b083b01032a64786aaf07581e01f1588559f/README.ko.md)와 [첫 릴리스 해시](RELEASES.md#local-build-output)는 이전 버전용입니다.

두 저장소에서 **InitialD-GBA-v0.8.4.gba**를 재현합니다. 이 저장소는 GBA 엔진과 변환 코드를 제공하고, [Reimagined의 지정 커밋](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd)에서 PC판 코드와 자료를 읽습니다. 변환과 빌드는 사용자의 컴퓨터에서 실행됩니다. CHD, 별도 게임 프로그램, 기존 GBA ROM, 이전 변환 폴더는 필요하지 않습니다.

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

cd initiald-gba
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
env -u VER3_NATIVE python3 -B tour.py doctor
python3 -B build_pc.py ../reimagined-pc ../tour-r75
```

이미 두 저장소와 빌드 도구를 준비했다면 가상 환경을 활성화하고 마지막 명령을 실행하세요. 첫 인수는 `Native`와 `Assets`가 있는 폴더이고, 두 번째는 두 저장소 밖에 새로 만들 출력 폴더입니다. 성공한 다음 아래 명령으로 ROM을 한 번 더 검사할 수 있습니다.

```sh
(cd ../tour-r75/release && sha256sum -c SHA256SUMS)
```

| 출력 | 내용 |
| --- | --- |
| `release/InitialD-GBA-v0.8.4.gba` | 33,554,432바이트, FLASH 128 KiB |
| `release/tour.elf` | 같은 빌드의 심벌을 포함한 실행 파일 |
| `release/SHA256SUMS` | 최종 ROM 검사용 해시 |
| `verification.json` | PC 입력 묶음별 해시, 변환 단계, 링크 검사 결과 |
| `Tour/` | 이 빌드에서 생성한 중간 파일 |

**`main`에서 빌드한 ROM의 SHA-256**은 `f55f2a8cf60f19373bb7d423c30afc31eefccb703160f1309645dc7ae33e1323`입니다.

## 검증 방식

1. [입력 검사](reimagined/verify.py)가 지정한 PC판의 경로와 내용 16,101개를 묶음별로 확인합니다. 체크아웃한 PC 소스를 호스트에서 컴파일하고 실행하므로, 검사에 통과한 소스만 사용하고 빌드 도중 두 폴더를 수정하지 마세요.
2. 화면, 주행 및 메뉴 오디오, 대전 후 음악, 18개 코스 경로와 오브젝트, 물리와 상대차, 대사와 엔딩, 차량 그래픽을 순서대로 생성합니다. 스태프롤은 PC판에서 그린 원본 글자를 인식해 GBA 글꼴로 조판합니다.
3. [링크 섹션 268개](r75.csv)와 [추가 입력 72개](inputs.csv)를 대조합니다. 세 섹션이 한 파일을 공유하므로 실제 파일 수는 338개입니다.
4. [번호판 변환기](plates.py)가 차량 35대, 각도 53개에 해당하는 총 1,855개 차체 이미지에서 번호판 위치와 표시 범위를 검사합니다.
5. 모든 항목이 일치하면 [ARM 빌드](rom.py)가 ROM 내부의 각 섹션, 메모리 범위, 저장 형식과 전체 SHA-256을 다시 검사합니다. 마지막 검사까지 통과해야 `release/`가 생성됩니다.

빌더는 두 소스 폴더 외부의 이전 게임 파일을 검색하지 않습니다. 출력과 원본 데이터는 개인 환경에 보관하세요. 이 저장소에는 원본 게임 파일, 변환한 그래픽·음원, 실행 ROM과 저장 파일을 넣지 않습니다.

## v0.8.4 검증

기존 두 매니페스트에 적힌 파일과 함께 변환 중 생성한 수목 이미지 75개(`build/actors/trees/art`), 배치표 2개(`build/objects70/levels.csv`, `slots.csv`), 표지판 자료 2개(`sign63/tiles.bin`, `tiny64.bin`)가 필요합니다. 차량 외곽과 코스 표면, 철망 기둥을 계산할 때도 같은 Native 경로를 사용합니다. 변환 작업 폴더를 통째로 유지하세요.

기존 변환 자료를 검증한 뒤 차량 투영표와 지형 자료를 다시 만들었습니다. ARM 빌드 후 압축한 264개 구역과 전체 ROM의 해시를 확인했습니다. PC 자료 전체의 변환을 처음부터 반복하지는 않았습니다.

## v0.8.3 검증

무선 어댑터 모듈을 위해 arm-none-eabi-g++도 설치하세요. 변환된 입력 섹션 268개를 검증한 뒤 중복 자료를 공유하고, 두 시점의 상대차를 지정된 PC 원본 모델에서 9m 거리로 렌더링합니다. 빌드 중 생성한 차량 데이터는 Git에 올리지 마세요. 마지막에 압축 후 섹션과 32 MiB 전체 ROM의 해시를 검사합니다. 이번 검증에는 기존 변환 캐시를 사용했습니다.

## v0.8.2 검증

검증된 캐시에서 ARM 코드를 다시 빌드해 268개 섹션과 전체 ROM을 확인했습니다. mGBA에서 주행한 파일과 모든 바이트가 일치했습니다. PC 자료 전체 변환은 이번에 다시 실행하지 않았습니다. [릴리스 노트](RELEASES.md#v082-한국어)에 검증 범위를 정리했습니다.

## v0.8.1 검증

검증된 변환 파일 338개에서 ARM 코드를 두 차례 빌드해 동일한 ROM을 얻었습니다. 링크한 268개 섹션의 해시가 모두 일치했습니다. 이번에는 PC 자료의 전체 변환 단계를 다시 실행하지 않았습니다. Linux에서 단위 테스트 91개와 빌더 공통 코드 검사 26개를 통과했습니다. Windows와 macOS 패키지는 정적 검사로 확인했습니다. 주행·오디오·저장 시험 결과는 [릴리스 노트](RELEASES.md#v081-한국어)에 있습니다.

## 이전 버전 검증 범위

### 오디오와 상대차 표시

해시를 확인한 변환 파일 338개로 두 번 빌드해 동일한 ROM을 얻었습니다. Linux에서 생성기 공통 코드와 원본 GD 이미지를 사용해 Windows와 macOS 패키지를 각각 검사했습니다. 양쪽에서 복원한 ROM이 소스 빌드와 일치했습니다. Windows와 macOS의 실제 사용자 화면은 테스트하지 않았습니다.

두 에뮬레이터에서 코스, 방향, 시점을 조합한 36개 조건의 첫 600프레임씩을 검사했습니다. 소리가 출력된 프레임은 VBA Next 1.0.2에서 0개에서 21,600개로 늘었고 mGBA 0.10.5에서는 21,600개로 유지됐습니다. 두 코어 모두 오디오 버퍼 부족은 없었습니다. VBA Next에서 자동 선곡이 달라진 네 조건은 같은 곡을 지정해 다시 통과했습니다. 각 코어에서 묘기 리어뷰 한 경기를 완주한 프레임은 해당 코어의 기존판과 같았습니다.

두 시점에서 상대차가 보인 898프레임 중 가로와 세로 배율이 달랐던 프레임은 676개에서 0개로 줄었습니다. GBA 실기와 플래시 카트리지의 오디오 검증은 남아 있습니다.

### 이전 노면 밝기 검증

노면 밝기 수정판은 기존에 변환한 파일 338개의 해시를 확인한 뒤 다시 빌드했습니다. PC판 전체 변환은 이번에 반복하지 않았습니다. [데스크톱 생성기](builder/README.md)는 별도 암호화 패키지와 일치하는 GD 이미지를 사용합니다.

mGBA에서 기존 번호판 빌드와 수정판에 같은 입력을 넣어 9개 코스의 양방향, 두 시점 총 36개 조건을 각각 완주했습니다. 완주 기록, 고스트 길이, 128 KiB 저장 파일과 전원을 다시 켠 뒤의 복원 결과가 일치했습니다. 439,036프레임에서 62개 항목 중 61개가 같았습니다. 50,376프레임에서 타이머 주기만 한 틱 차이가 났습니다. 프레임 누락과 오디오 버퍼 부족은 없었습니다.

두 시점의 야간 주행 3,856프레임에서는 문제가 있던 픽셀 표본 175,046개가 모두 예상 밝기와 일치했습니다. 이로하자카 분타전 추월 구간 8프레임에서 상대차의 표시 각도가 달랐습니다. 카메라 위치와 주행 상태는 같았습니다. 실기 검증은 남아 있습니다.

## 문제가 발생할 때

- 입력 확인 단계에서 실패하면 PC판 커밋과 오류가 가리키는 폴더가 모두 체크아웃됐는지 확인하세요. Git LFS 포인터만 남아 있거나 파일 일부가 빠지면 검사가 실패합니다.
- 기존 출력 경로를 덮어쓰지 않습니다. 실패한 실행의 기록을 보존하려면 새 이름을 지정하세요. 변환을 시작한 뒤에는 출력 폴더의 `verification.json`과 터미널 로그에서 중단 위치를 확인할 수 있습니다.
- 메모리가 부족하면 다른 빌드를 종료하고 작업 폴더와 임시 폴더의 여유 공간을 확인하세요. 코스 오브젝트 변환기는 각 단계가 끝날 때마다 해당 프로세스를 종료해 메모리를 반환합니다.
- 디스크 형식을 연구하는 기존 `tour.py` 명령과 시험 결과는 [GD 판독 기록](DISC.ko.md)에 정리했습니다. `doctor`의 `native_audio` 필드는 해당 디스크 경로의 선택 설정이며 두 저장소 빌드에는 영향을 주지 않습니다.

게임 자료가 없는 환경에서는 `python3 -B -m unittest discover`로 입력 검증, 변환기 동작, 링크 차단과 출력 보호를 검사할 수 있습니다.
