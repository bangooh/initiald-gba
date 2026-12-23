# Initial D GBA Tour v0.8.0

[Build instructions / 빌드 안내](https://github.com/bangooh/initiald-gba/blob/7776b083b01032a64786aaf07581e01f1588559f/README.md) · [Reimagined source revision](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined/tree/3a5788319d0fbbef699b0913a80d0639711026fd)

## English

This first source release brings the R75 build to GitHub. It includes the GBA engine, local conversion tools, and verification tests. Build on Linux x86-64 using the pinned Reimagined checkout. No ROM or game data is included.

- Drive 9 courses in both directions with rear and bumper views.
- The lower-left title label reads `v 0.8.0` and stays visible while `PRESS START` blinks.
- The ROM differs from R75 only in the title label. Gameplay and the 128 KiB Flash save format are unchanged.
- Both views completed Akina downhill in mGBA 0.10.5. Save data and ghost playback length were verified after a cold boot. Hardware testing is pending.

## 한국어

R75를 기반으로 한 첫 소스 릴리즈입니다. GBA 엔진, 변환 도구와 검증 코드를 제공합니다. Linux x86-64에서 위에 연결된 PC판 커밋을 사용해 직접 빌드합니다. 원본 게임 데이터와 완성 ROM은 배포 파일에 포함하지 않습니다.

- 9개 코스에서 양방향 주행과 리어뷰·범퍼뷰를 지원합니다.
- 타이틀 왼쪽 아래에 `v 0.8.0`을 표시합니다. `PRESS START`가 깜빡일 때도 버전은 계속 보입니다.
- R75와 비교해 버전 표시만 바뀌었습니다. 주행 코드와 128 KiB 플래시 저장 형식은 같습니다.
- mGBA 0.10.5에서 두 시점 모두 아키나 내리막을 완주했습니다. 재부팅 후 저장 기록과 고스트 길이도 확인했습니다. 실기 검증은 아직 진행하지 않았습니다.

## Local build output

`release/TR75RED6.gba` · 32 MiB · SHA-256

```text
0f5c8361720db585f0be54a4560e4898ea46366759cabbe7e246937534138bf8
```
