# 원본 GD 판독 시험과 변환기 기록

이 문서는 `tour.py`의 디스크 입력 경로만 다룹니다. 두 저장소로 `main`을 빌드하는 방법은 [빌드 가이드](BUILDING.ko.md)에 있습니다. **현재 GDS-0033 CHD 한 파일만으로 실행 가능한 ROM을 만들 수 없습니다.** 디스크 파일 추출, 개별 데이터 변환, ARM 컴파일과 최종 링크를 각각 검사할 수 있도록 구성했습니다.

| 검사 대상 | 확인한 결과 |
| --- | --- |
| 원본 CHD | 3개 트랙과 고밀도 영역의 파일 3개를 검증했습니다. `INID.BIN`의 프로그램 디렉터리가 변환기에서 지원하는 형식과 일치하지 않아 중지합니다. |
| 보관 자료로 구성한 시험 이미지 | 4 MiB 게임 프로그램과 2,194개 파일을 검증했습니다. 기본 설정에서 링크 섹션 221/268개와 추가 입력 47/72개가 일치했습니다. |
| 같은 시험 이미지와 오디오 소스 코드 | 메뉴 음악까지 변환하면 링크 섹션 223/268개와 추가 입력 49/72개가 일치합니다. 45개 섹션과 23개 추가 입력이 남습니다. |
| 별도 비공개 링크 시험 | 미생성 입력을 기존 R75 프로젝트에서 보충했을 때 최종 ROM이 기준본과 일치했습니다. 이 보충 과정은 저장소의 빌드 명령에 없습니다. |

ROM, 원본 디스크, 게임 데이터, 완성된 리소스, 생성된 게임 데이터 헤더, 저장 파일은 포함하지 않습니다. 엔진의 글꼴과 수학 표, 화면 배치, GBA용 설정은 소스 코드에 있습니다.

## 원본 디스크 검사

Python 3.12와 공유 라이브러리 형태의 [libchdr](https://github.com/rtissera/libchdr)가 필요합니다. 라이브러리를 찾지 못하면 설치한 파일의 절대 경로를 환경 변수 `LIBCHDR_PATH`로 지정합니다. 시험한 libchdr 커밋은 `72db197125ab29f1ef3bec4066884ec0e10851c8`이며 원시 섹터, 서브코드, 블록 CRC 검사를 사용했습니다.

```sh
python3 -B tour.py inspect /path/to/gds-0033.chd --verify-raw
python3 -B tour.py extract /path/to/gds-0033.chd /private/new-extract --verify-raw
```

- `inspect`는 입력 SHA-256과 ISO 9660 파일별 SHA-256을 검사합니다. `--verify-raw`는 세 트랙 전체를 읽어 CHD 헤더의 원시 데이터 SHA-1과 비교합니다.
- `extract`는 새 출력 폴더의 `disc/`에 파일을 저장하고 다시 읽어 해시를 대조한 뒤 `disc.json`에 기록합니다. 이미 있는 출력 경로는 거부합니다.
- 검증한 GDS-0033 Export CHD의 SHA-256은 `9be8db03c0f75415373937545786ac6f6b9d12627f0f0584ff9f2f5cd414cf8e`입니다. BHR.BIN, INID.BIN, NAOMIGD.BIN의 합계는 235,890,944바이트입니다.
- 일반 ISO와 GDI의 목록과 추출도 지원합니다. libchdr가 없으면 `--verify-raw`를 생략한 일반 CHD 읽기에 한해 `chdman extractcd`를 시도합니다. 실제 디스크 검증은 libchdr를 사용했습니다.

## 디스크 입력 명령

Linux x86-64에서 Python 3.12, C++17, zlib 개발 파일, FFmpeg 7.1.6, Zig **0.15.2**, Arm GNU GCC 14.2.1 및 binutils 2.44로 검사했습니다. Python 패키지 버전은 [requirements.txt](requirements.txt)에 있습니다. `zig`는 PATH 또는 `ZIG` 환경 변수에서, `arm-none-eabi-gcc`, `arm-none-eabi-nm`, `arm-none-eabi-size`는 PATH에서 찾습니다.

```sh
python3 -m pip install -r requirements.txt
python3 -B tour.py doctor
python3 -B tour.py build /path/to/gds-0033.chd /private/new-build --verify-raw
```

`doctor`는 교차 컴파일 도구의 버전과 두 입력 목록을 점검합니다. 원본과 모든 출력은 저장소 밖의 개인 폴더에 두세요. 메뉴 음악까지 변환하려면 [오디오 소스 설정](packing/README.ko.md)을 먼저 확인하세요. 이 설정은 최초 디스크 판독에 영향을 주지 않습니다. 자동으로 다른 추출본을 찾거나 이전 ROM을 읽는 경로는 없습니다.

### GDS-0033 원본을 검사한 결과

원본 CHD로 위의 `build` 명령을 실행하면 `disc.json`에 파일 3개의 검증 결과를 저장합니다. 이어서 크기 조건을 만족하는 `INID.BIN` 한 개를 검사하고 종료 코드 **2**를 반환합니다. `verification.json`에는 기존 `stop` 값인 `no_unique_readable_game_volume`과 함께 중지 이유를 기록합니다.

| 항목 | 실제 값 | 의미 |
| --- | --- | --- |
| `reason` | `program_directory_not_recognized` | 현재 지원하는 프로그램 디렉터리 형식과 일치하지 않습니다. |
| `program_hash_checked` | `false` | 내부 프로그램의 SHA-256을 검사하기 전에 멈췄습니다. |
| `inner_filesystem_checked` | `false` | 이 빌드에서 내부 파일 목록을 읽는 단계에 진입하지 않았습니다. |
| `file_count` | `0` | 추출한 내부 파일 수입니다. 디스크에서 검증한 파일 수는 `disc_files`에 기록합니다. |

이 검사로 암호화 여부를 판정할 수 없습니다. 별도 시험에서 같은 ISO 9660 판독기로 `INID.BIN`을 직접 열었을 때도 볼륨을 인식하지 못했습니다. 보관 자료로 구성한 시험 이미지에서는 2,194개 파일을 읽었습니다. 이 시험 이미지에는 생성 단계에서 판독기에 맞는 프로그램 디렉터리와 ISO 파일 목록을 기록했습니다.

| 종료 코드 | 의미 |
| --- | --- |
| 0 | 요청한 명령의 검증 통과. `build`는 최종 R75 ROM 검증까지 끝나야 성공합니다. |
| 1 | 입력 무결성 오류, 잘못된 경로 또는 도구 실행 실패 |
| 2 | 내부 볼륨을 읽을 수 없거나 필수 입력이 누락 또는 불일치. 검사 결과를 보존하고 ROM 생성 전에 중지합니다. |

### 이전 변환 결과 재사용

같은 원본으로 다시 검사할 때 `assets` 또는 `build`에 `--reuse`와 이전 실행의 출력 폴더를 지정할 수 있습니다. 새 출력은 이전 폴더와 분리합니다.

```sh
python3 -B tour.py assets "$IMAGE" "$NEW_OUTPUT" --reuse "$PREVIOUS_OUTPUT"
```

- 원본에서 프로그램과 파일 2,194개를 다시 읽어 검증한 뒤에만 재사용을 시도합니다. 원본 디스크 단계에서 중지하면 캐시를 열지 않습니다.
- `conversion.json`에는 원본 식별값과 단계별 출력 경로·길이·SHA-256이 들어 있습니다. 도구에 고정된 단계별 해시와 각 파일의 실제 바이트가 모두 일치해야 재사용합니다. 심볼릭 링크, 위조된 목록, 누락 또는 변경이 발견되면 해당 단계를 다시 실행합니다.
- 이전 출력의 `source/`, `disc/`, `release/`는 복사하지 않습니다. 다른 폴더도 자동 탐색하지 않습니다. 생성 후 중간 파일을 포함한 단계별 출력이 예상 해시와 다르면 이후 변환을 중지합니다.
- `verification.json`의 `stage_actions`에는 새로 생성한 단계가 `generated`, 재사용한 단계가 `reused`로 기록됩니다. 변환 로그는 표준 오류로 보내며 명령의 요약 JSON은 표준 출력으로 보냅니다.
- 보관 시험 이미지로 기본 변환을 반복해 282개 파일이 모두 일치하는지 확인했습니다. 별도 복사본에서 바퀴 접지 표 한 바이트를 변경했을 때 `chassis`만 다시 생성해 282개가 모두 원래 값으로 복구됐습니다.

### 데이터 변환과 최종 링크

1. 직접 읽을 수 있는 게임 볼륨이 있을 때만 프로그램 해시와 2,194개 파일의 경로, 크기, SHA-256을 검증합니다. `assets` 명령은 변환과 대조까지만 실행합니다.
2. `graphics`, `hud`, `course`, `tables`, `extras`, `audio`, `sky`, `chassis`, `landscape`, `story`, `packing` 순서로 변환합니다. 시작 시간, 분타 속도, 상대차 경로, 차량별 기어비, 조향, 튜닝, 배수로와 노면 판정도 원본 프로그램과 코스 파일에서 생성합니다.
3. [r75.csv](r75.csv)의 268개 링크 섹션과 [inputs.csv](inputs.csv)의 72개 추가 입력을 모두 검사합니다. 추가 입력은 컴파일에 필요한 헤더와 인클루드 71개, 엔진에서 직접 포함하는 효과음 1개입니다. 전체 340개 항목은 서로 크기가 다릅니다. 개수의 비율은 완성률을 의미하지 않습니다.
4. 모두 일치할 때만 [rom.py](rom.py)가 격리된 작업 폴더에서 [engine](engine) 소스와 저장 드라이버를 컴파일하고 ARM7TDMI 코드를 링크합니다. ROM에 들어간 섹션별 바이트, 메모리 범위, FLASH1M 서명, 부팅 헤더와 전체 SHA-256을 확인합니다.
5. v0.8.3에서 상대차를 렌더링하려면 [빌드 안내](BUILDING.ko.md)의 지정된 PC 자료도 필요합니다. 원본 디스크 경로에서 링크할 때는 IDGBA_MODELS 환경 변수에 해당 Native 폴더 경로를 지정하세요.
6. `main`의 최종 ROM 해시가 `bc4311a5fa6963350996e117a295559d86aed2fd9a4f17bcd70ba0634a94625e`일 때만 `release/`에 `InitialD-GBA-v0.8.3.gba`, `tour.elf`, `SHA256SUMS`를 내보냅니다.

### 변환 항목과 남은 작업

- `chassis`는 차종 35개의 앞뒤 바퀴 접지점과 경사를 계산합니다. 타임 어택의 고스트 표시 타일도 이 단계에서 그립니다.
- `landscape`는 주행 경로 18개의 노변 지형, 철망, 전신주와 나무의 접지점을 생성합니다.
- `story`는 차량 목록과 도색 181개, 대전·분타 대사 694개, 후속 대사 434개와 엔딩 첫 화면 등을 생성합니다. GBA 전용 글꼴, 차량명 축약 규칙과 색상 표기는 이식판 코드에 포함합니다.
- `packing`은 기본 설정에서 엔딩 음량 표를 생성합니다. [오디오 소스 설정](packing/README.ko.md)을 완료하면 `packing_native`로 기록하며 음악 16곡과 효과음, 패배·시간 초과 음악을 묶습니다. 이미 생성된 오디오를 사용할 때도 지정된 소스 31개의 해시를 확인합니다.
- 남은 작업은 코스 배경과 18개 경로의 오브젝트·표지판·우천 팔레트, 차량 그래픽과 일부 투영·접지 데이터, 스태프롤, 결과 화면과 대전 후 데이터 뱅크입니다. 모든 미생성 항목은 `verification.json`에서 `missing`으로 표시됩니다.

## 게임 파일 없이 실행하는 테스트

```sh
python3 -B -m unittest discover
python3 -B -m unittest discover -s audio
python3 -B -m unittest discover -s extras
python3 -B -m unittest discover -s sky
python3 -B -m unittest discover -s landscape
python3 -B -m unittest discover -s story
python3 -B -m unittest discover -s packing
```

합성 입력으로 디스크 경로 검증, 잘린 파일, 변조, 출력 충돌, 덜 만들어진 결과의 링크 차단, GBA 헤더, 오디오 및 그래픽 변환을 검사합니다.
