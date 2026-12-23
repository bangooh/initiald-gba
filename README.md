# Initial D GBA Tour · R75

GBA 엔진과 변환 도구의 개발 저장소입니다. **현재 GDS-0033 CHD 한 파일만으로 실행 가능한 ROM을 만들 수 없습니다.** 디스크 파일 추출, 개별 데이터 변환, ARM 컴파일과 최종 링크를 각각 검사할 수 있도록 구성했습니다.

| 검사 대상 | 확인한 결과 |
| --- | --- |
| 원본 CHD | 3개 트랙과 고밀도 영역의 파일 3개를 검증했습니다. `INID.BIN`의 프로그램 디렉터리가 변환기에서 지원하는 형식과 일치하지 않아 중지합니다. |
| 독립적인 변환 시험 | 기존에 보관한 4 MiB 프로그램과 2,194개 파일로 구성한 시험 이미지에서 링크 섹션 220/268개, 추가 입력 31/72개를 생성했습니다. |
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

## 빌드 명령

Linux x86-64에서 Python 3.12, C++17, zlib 개발 파일, FFmpeg 7.1.6, Zig **0.15.2**, Arm GNU GCC 14.2.1 및 binutils 2.44로 검사했습니다. Python 패키지 버전은 [requirements.txt](requirements.txt)에 있습니다. `zig`는 PATH 또는 `ZIG` 환경 변수에서, `arm-none-eabi-gcc`, `arm-none-eabi-nm`, `arm-none-eabi-size`는 PATH에서 찾습니다.

```sh
python3 -m pip install -r requirements.txt
python3 -B tour.py doctor
python3 -B tour.py build /path/to/gds-0033.chd /private/new-build --verify-raw
```

`doctor`는 교차 컴파일 도구의 버전과 두 입력 목록을 점검합니다. 원본과 모든 출력은 저장소 밖의 개인 폴더에 두세요. 자동으로 다른 추출본을 찾거나 이전 ROM을 읽는 경로는 없습니다.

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

### 데이터 변환과 최종 링크

1. 직접 읽을 수 있는 게임 볼륨이 있을 때만 프로그램 해시와 2,194개 파일의 경로, 크기, SHA-256을 검증합니다. `assets` 명령은 변환과 대조까지만 실행합니다.
2. `graphics`, `hud`, `course`, `tables`, `extras`, `audio`, `sky` 순서로 변환합니다. 시작 시간, 분타 속도, 상대차 경로, 차량별 기어비, 조향, 튜닝, 배수로와 노면 판정도 원본 프로그램과 코스 파일에서 생성합니다.
3. [r75.csv](r75.csv)의 268개 링크 섹션과 [inputs.csv](inputs.csv)의 72개 추가 입력을 모두 검사합니다. 추가 입력은 컴파일에 필요한 헤더와 인클루드 71개, 엔진에서 직접 포함하는 효과음 1개입니다. 전체 340개 항목은 서로 크기가 다릅니다. 개수의 비율은 완성률을 의미하지 않습니다.
4. 모두 일치할 때만 [rom.py](rom.py)가 격리된 작업 폴더에서 [engine](engine) 소스와 저장 드라이버를 컴파일하고 ARM7TDMI 코드를 링크합니다. ROM에 들어간 섹션별 바이트, 메모리 범위, FLASH1M 서명, 부팅 헤더와 전체 SHA-256을 확인합니다.
5. 최종 해시가 `1b4a3cf6fe58dd2ce7bb417c1faa5dc028b7fb80b95af239505bc4c6fade44d8`일 때만 `release/`에 `TR75RED6.gba`, `tour.elf`, `SHA256SUMS`를 내보냅니다.

### 남은 변환 작업

- 코스 배경과 노면 가장자리, 18개 경로의 오브젝트, 우천 팔레트
- 차량 선택 및 주행용 그래픽, 바퀴와 램프, 차량별 투영과 접지 데이터
- 레전드 대사, 크레딧, 결과 화면 등 컴파일용 데이터
- TYPE·SELECT·RESULT 렌더링, 공유 rANS 표와 최종 오디오 뱅크 패킹

음악 중간 파일 13곡과 효과음 23개는 R75와 바이트 단위로 일치했습니다. [오디오 검증 범위](audio/README.ko.md)에 세부 결과와 남은 패킹 작업을 기록했습니다.

## 게임 파일 없이 실행하는 테스트

```sh
python3 -B -m unittest discover
python3 -B -m unittest discover -s audio
python3 -B -m unittest discover -s extras
python3 -B -m unittest discover -s sky
```

합성 입력으로 디스크 경로 검증, 잘린 파일, 변조, 출력 충돌, 덜 만들어진 결과의 링크 차단, GBA 헤더, 오디오 및 그래픽 변환을 검사합니다.
