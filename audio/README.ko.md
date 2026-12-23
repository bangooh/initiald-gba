# GDS-0033 사운드 변환

저장소 루트에서 실행합니다. Python 3, NumPy, SciPy, FFmpeg, C++17 컴파일러가 필요합니다. 변환기는 별도 ROM이나 변환된 사운드 파일을 읽지 않습니다. 입력 폴더는 추출된 GD의 `driveA/HOSTFS`이고 같은 추출 작업에서 나온 `idas3_main_0C020000.bin`이 `driveA` 폴더 옆에 있어야 합니다. 출력 경로는 원본 폴더 바깥으로 지정합니다. 다른 내용의 기존 파일은 덮어쓰지 않습니다.

```sh
python3 -B audio/convert.py /path/to/driveA/HOSTFS out
python3 -B audio/verify.py out
python3 -B -m unittest discover -s audio
```

원본 R75 프로젝트가 있으면 변환 후 별도 검증 단계에서만 `python3 -B audio/verify.py out --reference /path/to/Tour`로 바이트 차이와 루프 위치를 확인할 수 있습니다. 스트림 한 바이트라도 다를 때 실패로 처리하려면 검증 명령에 `--strict`를 추가합니다.

| 출력 | 내용 |
| --- | --- |
| `build/s30/engineSamples21.bin`, `build/s30/loops.h` | PCM 1,732,722바이트와 루프 143칸. PACK11의 중복 루프 11개는 원본 PCM16 전체를 대조한 뒤 주소를 공유합니다. |
| `sound22/voices.bin`, `sound22/layout.h` | 차종 35종, 패키지 5개, 튜닝 5단계에 해당하는 프로필 875개를 181개 설정으로 묶습니다. 각 설정에 가속과 감속을 적용하고 800~12,000 rpm에서 32 rpm 간격으로 351개 구간을 계산합니다. |
| `build/title_v3/audio/effects.bin` | 23개 효과음과 엔진 클립의 중간 데이터입니다. |
| `build/title_v3/audio/streams.bin` | WIN과 02~13번 음악을 44샘플씩 묶어 24바이트 패킷으로 저장합니다. |
| `build/title_v3/audio/components.json` | 각 파일의 해시, 파일 시작점 기준 오프셋, 루프와 길이를 기록합니다. |

## R75와 대조한 범위

Linux x86-64, FFmpeg 7.1.6, NumPy 2.3.5, SciPy 1.17.0에서 원본 GD 추출본으로 검사했습니다. 두 엔진 파일과 헤더 2개, 효과음 23개가 R75의 해당 데이터와 바이트 단위로 일치했습니다. 음악 13개의 패킷 수와 루프 위치가 모두 같았습니다. 7개는 바이트까지 일치했고 04, 05, 06, 08, 09, 12번은 총 15,073,728바이트 중 137바이트가 달랐습니다. 차이가 난 패킷은 16개입니다. FFmpeg의 CPU별 연산 경로에 따라 결과가 달라질 수 있습니다.

TYPE, SELECT, RESULT의 시퀀서 및 DSP 렌더링, 별도 결과 효과음 뱅크와 최종 R31 패킹은 구현되지 않았습니다. `streams.bin`이나 `effects.bin`을 `audio.bin` 또는 `audioBank.bin`으로 바꾸면 ROM의 데이터 구조와 맞지 않습니다.
