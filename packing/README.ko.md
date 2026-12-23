# R75 메뉴 음악과 사운드 뱅크

이 단계는 `audio`에서 만든 음악과 효과음을 사용합니다. `VER3_NATIVE`가 없으면 원본 음량 곡선에서 `music25/gain.h`만 생성합니다. 나머지 4개 입력을 만들려면 [Reimagined의 기준 커밋](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd)의 `Native` 경로를 지정합니다. 추가 의존성은 Python의 Unicorn 2.1.4, C11과 C++20 컴파일러입니다.

```sh
python3 -m pip install unicorn==2.1.4
export VER3_NATIVE=/path/to/Initial-D-Arcade-Stage-3-Reimagined/Native
python3 -B -m unittest discover -s packing
```

`tour.py`가 읽을 수 있는 원본 게임 볼륨을 검증한 뒤 이 단계를 호출합니다. 위 환경 변수는 오디오용 소스의 위치만 지정합니다. CHD에서 내부 볼륨을 여는 과정에는 영향을 주지 않습니다.

1. `native.sha256` 목록에 있는 소스 31개를 확인하고 임시 폴더에 복사합니다. 이전에 변환된 음악, PC 설치 폴더, Native의 데이터 폴더는 사용하지 않습니다.
2. 원본의 사운드 드라이버와 압축된 악기 뱅크에서 TYPE, SELECT, RESULT의 시퀀스와 DSP 설정을 만듭니다. 곡별로 독립된 폴더에서 반복 시점과 음표를 검사합니다.
3. 스테레오 44,100 Hz 음원을 144탭 필터와 네 개의 누산기로 변환합니다. 곡의 도입부와 반복 구간을 각각 44샘플 패킷에 맞춥니다.
4. 16곡과 효과음의 공유 rANS 표를 새로 생성합니다. 압축한 패킷의 바이트를 다시 확인한 뒤 패배 및 시간 초과 음악과 추가 효과음을 묶습니다. 각 출력은 R75 기준 크기와 SHA-256이 모두 맞아야 기록합니다.

기존에 보관한 GDS-0033 추출본을 이용한 검사에서 음악 713,310패킷, 효과음 902블록을 검증했습니다. `build/s31/audioBank.bin` 15,187,157바이트와 `cues24/data.bin` 191,958바이트, 헤더 3개가 R75와 일치했습니다. 이 검사는 CHD 단독 빌드나 대전 후 대화 뱅크의 변환을 포함하지 않습니다.
