# GDS-0033 사운드 변환

저장소 루트에서 실행합니다. Python 3, NumPy, SciPy, FFmpeg, C++17 컴파일러가 필요합니다. 변환기는 별도 ROM이나 변환된 사운드 파일을 읽지 않습니다. 입력 폴더는 추출된 GD의 `driveA/HOSTFS`이고 같은 추출 작업에서 나온 `idas3_main_0C020000.bin`이 `driveA` 폴더 옆에 있어야 합니다. 출력 경로는 원본 폴더 바깥으로 지정합니다. 다른 내용의 기존 파일은 덮어쓰지 않습니다.

```sh
python3 -B audio/convert.py /path/to/driveA/HOSTFS out
python3 -B audio/verify.py out --strict
python3 -B -m unittest discover -s audio
```

원본 R75 프로젝트가 있으면 변환 후 별도 검증 단계에서만 `python3 -B audio/verify.py out --reference /path/to/Tour`로 바이트 차이와 루프 위치를 확인할 수 있습니다. 스트림 한 바이트라도 다를 때 실패로 처리하려면 검증 명령에 `--strict`를 추가합니다.

| 출력 | 내용 |
| --- | --- |
| `build/s30/engineSamples21.bin`, `build/s30/loops.h` | PCM 1,732,722바이트와 루프 143칸. PACK11의 중복 루프 11개는 원본 PCM16 전체를 대조한 뒤 주소를 공유합니다. |
| `sound22/voices.bin`, `sound22/layout.h` | 차종 35종, 패키지 5개, 튜닝 5단계에 해당하는 프로필 875개를 181개 설정으로 묶습니다. 각 설정에 가속과 감속을 적용하고 800~12,000 rpm에서 32 rpm 간격으로 351개 구간을 계산합니다. |
| `build/title_v3/audio/effects.bin` | 23개 효과음과 엔진 클립의 중간 데이터입니다. |
| `build/title_v3/audio/streams.bin` | WIN과 02~13번 음악을 44샘플씩 묶어 24바이트 패킷으로 저장합니다. |
| `boost23/data.h` | PACK10의 가속 보조음, 반복 구간, 101단계 음량과 피치 표를 생성합니다. |
| `audio27/result.bin`, `audio27/data.h` | 결과 화면 효과음 6개를 생성합니다. 카운터 소리는 3틱 간격으로 20회 또는 21회 겹칩니다. |
| `clear25/music.bin`, `clear25/music.h` | 코스 제패 음악과 스테레오 위치가 다른 PACK21 효과음 2개를 생성합니다. |
| `chime53/chime.bin`, `chime53/length.h` | PACK20의 3번 효과음에서 84프레임을 변환하고 마지막 6프레임에 페이드를 적용합니다. |
| `build/title_v3/audio/LOSE.dpcm`, `TIMEUP.dpcm`, `cues24.pcm` | 패배·시간 초과 음악과 효과음 3개의 압축 전 중간 데이터입니다. |
| `build/title_v3/audio/components.json` | 각 파일의 해시, 파일 시작점 기준 오프셋, 루프와 길이를 기록합니다. |

## R75와 대조한 범위

Linux x86-64, FFmpeg 7.1.6, NumPy 2.3.5, SciPy 1.17.0에서 기존에 보관한 GD 추출본을 입력으로 시험했습니다. 엔진 데이터, 터보 보조음, 결과 화면, 코스 제패, 시작 효과음과 이들의 헤더가 R75에 일치했습니다. 효과음 23개와 WIN을 포함한 음악 13개도 오프셋, 길이, 루프, 실제 바이트가 모두 일치했습니다. 음악 중간 데이터 15,073,728바이트의 차이는 0바이트입니다.

22,050 Hz 음악은 호스트의 SIMD 명령에 따라 반올림 결과가 달라질 수 있습니다. 변환할 때마다 FFmpeg에 단위 임펄스를 주어 876개 위상별 필터 계수를 구합니다. C++에서 네 누산기에 융합 곱셈·덧셈을 적용하고 두 개씩 더해 R75의 합산 순서를 재현합니다. 곡별 보정값이나 교체용 샘플은 사용하지 않습니다.

`--reference` 검증은 R75의 공유 rANS 표로 기준 패배·시간 초과 음악을 메모리에서 풀어 생성된 DPCM과 비교합니다. 효과음 3개까지 모두 일치했습니다. 검증기는 원본 프로젝트에 파일을 쓰지 않습니다.

[최종 오디오 패킹](../packing/README.ko.md) 단계에서 TYPE, SELECT, RESULT를 렌더링하고 공유 rANS 표를 생성합니다. `audioBank.bin`과 `cues24/data.bin`을 함께 검증합니다. 대전 후 뱅크 `after.bin`은 아직 생성하지 않습니다. `audio/verify.py --strict`는 이 단계에 전달하는 중간 데이터와 개별 뱅크까지 검증합니다.
