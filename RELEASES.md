# Initial D GBA v0.8.4

[한국어](#v084-한국어) · [Build guide](BUILDING.md) · [빌드 안내](BUILDING.ko.md)

## v0.8.4 hotfix

- Fixed a sharp cutoff in the headlight beam on sloping bends in chase and bumper views ([#6](https://github.com/bangooh/initiald-gba/issues/6)). Each scanline uses the road’s projected edges. The beam angle stays at 54°.
- The pause menu and telemetry now show the mode, course and direction of the current race. Practice also shows the section number. In a solo race, press **START** and turn **TELEMETRY** on to keep the details visible.
- Version and filename stay the same. Use the current source on `main` or download the updated Rom Generator again. For link play, use the same hotfix build on both systems.

- 리어뷰와 범퍼뷰에서 경사진 코너를 지날 때 헤드라이트가 도중에 잘리는 문제를 수정했습니다. 기존 54° 조사각을 유지하고 도로를 그릴 때 계산한 좌우 경계를 빛에도 적용했습니다.
- 일시정지 메뉴와 텔레메트리에 현재 게임 모드, 코스명, 주행 방향을 추가했습니다. 연습 모드에서는 구간 번호도 표시합니다. 1인 주행 중 **START**로 일시정지하고 **TELEMETRY**를 켜면 주행 중에도 확인할 수 있습니다.
- 버전과 파일명은 그대로입니다. `main`에서 빌드하거나 업데이트한 Rom Generator를 다시 받으세요. 링크 대전 시 양쪽 모두 같은 핫픽스 빌드를 사용하세요.

## v0.8.4 English

Watch the car in the next lane as you turn into a hairpin. In chase view, all 35 rivals now change size with the camera angle, their heading, distance and position across the road.

- Reused the 53 views per car from 0.8.3 and generated new projection tables from the 3D models. A camera swing no longer reverses the apparent width change in the Myogi side-by-side test.
- Fixed body colors flashing during tree palette updates and small gaps at the outside edge of the BNR34 and ER34.
- Updated road elevation and shoulder alignment. Reworked close-up trees, shrubs and the transition to distant foliage.
- Separated retaining walls from slopes and sampled fence posts from the course meshes. Joined sloped panels and extended the near edge of the fence as the camera turns.

Use v0.8.4 on both systems for Link Battle. Back up your save and start the new version from power-on.

## v0.8.4 한국어

헤어핀에서 옆 차를 보며 방향을 바꿔 보세요. 리어뷰에서 상대차 35종의 방향과 거리, 차선 안의 위치, 카메라 회전에 따라 차폭과 높이가 함께 달라집니다.

- 0.8.3의 차종별 53각도 원화를 유지하고 원본 3D 모델로 투영표를 다시 만들었습니다. 묘기에서 카메라를 돌릴 때 상대차 폭이 실제 투시와 반대로 변하던 현상을 수정했습니다.
- 나무 색상이 갱신될 때 상대차 지붕과 후면이 깜빡이던 현상과 BNR34·ER34 차체 가장자리의 틈을 수정했습니다.
- 고저가 있는 도로와 갓길의 접지를 조정하고 근거리 나무와 관목의 세부 표현과 거리별 명암 전환을 개선했습니다.
- 옹벽과 비탈을 구분하고 원본 코스의 철망 기둥 위치를 반영했습니다. 경사에 맞춰 철망 조각을 이어 붙이고 조향 중 가까운 쪽이 끊기던 현상을 줄였습니다.

대전할 때는 두 기기 모두 v0.8.4를 사용하세요. 기존 세이브를 백업하고 새 버전은 전원을 켜는 단계부터 시작하세요.

## v0.8.4 verification

- Hotfix in mGBA 0.10.5. At 6,000 controlled night positions across 18 routes in both views, the headlight window matched the projected shoulders on all 325,733 active scanlines. The pause and telemetry checks passed 92 times over 23 solo starts in five modes. The solo timing counters totaled 7 late updates, all on Myogi Reverse at night, down from 15 across the same tests on the original build.
- 핫픽스의 야간 조명은 18개 경로와 두 시점에서 위치를 지정해 6,000회 측정했습니다. 빛을 그린 325,733개 화면 줄 모두에서 조명 경계와 도로 경계가 일치했습니다. 5개 모드에서 23회 기동해 일시정지와 텔레메트리 표시 검사 92건을 통과했습니다. 이 시험에서 1인 주행 지연 카운터 합계는 기존 15회에서 7회로 줄었습니다. 남은 7회는 모두 묘기 역방향 야간에서 발생했습니다.
- mGBA 0.10.5 simulated wireless, 62 course and weather configurations across three elevation settings. All 186 start, view-switch and cancel tests passed. No missed ticks across 209,436 device ticks and no repeated frames in 140,988 consecutive moving-screen pairs.
- These tests end at tick 560. In an Akagi ER34 solo Quick Battle on the original v0.8.4 build, the timing counter flagged 29 late updates over 2,300 frames. A rival near the bottom of the screen can briefly retain an earlier angle. Physical GBA and adapter testing remains open.
- 모의 무선 대전 186조건에서 출발, 시점 전환, 560틱 취소와 종료를 확인했습니다. 대전 중 누락과 동일 화면 반복은 없었습니다. 첫 v0.8.4 빌드의 아카기 ER34 단독 퀵 배틀에서는 2,300프레임 중 지연 카운터가 29회 증가했습니다. 화면 하단에서 상대차 각도 전환이 잠시 늦어질 수 있습니다. 실기와 실제 어댑터는 미검증입니다.
- The shared builder passed 28 Linux integration checks. The Windows x64 and universal macOS packages passed static checks. Native GUI launches were not tested.

**v0.8.4 hotfix** · `InitialD-GBA-v0.8.4.gba` · 32 MiB · SHA-256

```text
f55f2a8cf60f19373bb7d423c30afc31eefccb703160f1309645dc7ae33e1323
```

Source and build tools only. Supply your own game data. / 소스와 빌드 도구만 공개합니다. 원본 게임 자료는 직접 준비하세요.

---

# Initial D GBA v0.8.3

[한국어](#v083-한국어) · [Link Battle controls](README.md#link-battle) · [링크 배틀 조작법](README.ko.md#링크-배틀) · [Build guide](BUILDING.md) · [빌드 안내](BUILDING.ko.md)

## v0.8.3 English

### Two-player racing

- Try automatic matching with two GBA Wireless Adapters. Both systems start looking for a match at **Select Mode**. To let a friend join while you race solo, leave entry enabled. **SELECT → Link Battle → L** toggles wireless entry.
- The GBA Link Cable still works. Press **SELECT** at **Select Mode**, then **A** to connect. For a cable challenge, the solo driver enables entry with **L** before starting and the challenger presses **R** in the lobby.
- Both players must press **START** at **MATCH FOUND**. Release a held START first. **B** backs out. Declining a wireless challenge resumes the solo run. A cable challenge ends the solo run after the banner, before confirmation.
- Use the same build on both systems. Link Battles start from the grid and do not change driver records. Either player can cancel with **START + SELECT**.

### Rival cars and scenery

- Re-rendered all 35 rival cars from 3D models at 53 angles per view. The 9 m reference distance sets the artwork’s perspective. Cars still change size with distance. Chase view uses depth information to correct the car’s proportions as it turns.
- Bumper view uses a 0.98 m camera height. A single sprite now rotates as one body, reducing the bend between the front and rear during a pass. Wheel contact points and road elevation guide placement. At very close range, the side and rear can still look stretched.
- Tall hills retain more of their ridgeline. Fences follow the top of a retaining wall or the shoulder, keeping the mesh out of the repeating top row. Trees and shrubs follow the slope more closely as the road rises and falls.
- Adjusted how the game schedules background updates, tire and collision effects, and audio mixing during Link Battles. Heavy scenes can defer a background update by one frame.

## v0.8.3 한국어

### 2인 대전

- GBA 무선 어댑터를 두 본체에 하나씩 장착하면 **모드 선택**부터 자동으로 상대를 찾습니다. 난입을 허용하면 1인 주행 중에도 뒤늦게 들어온 상대의 도전을 받을 수 있습니다. **SELECT → 링크 배틀 → L**로 무선 자동 매칭을 켜거나 끄세요.
- 기존 GBA 링크 케이블은 **모드 선택**에서 **SELECT**를 누른 뒤 **A**로 연결합니다. 유선 난입은 먼저 달릴 쪽이 출발 전 **L**로 허용하고 도전자가 로비에서 **R**을 누르면 됩니다.
- **MATCH FOUND**에서 두 사람 모두 **START**를 새로 눌러야 출발합니다. 누르고 있었다면 놓았다가 다시 누르세요. **B**로 거절할 수 있습니다. 무선은 거절하면 기존 주행을 이어갑니다. 유선은 난입 안내가 끝나면 양쪽 확인 전에 1인 주행이 종료됩니다.
- 두 본체에 같은 빌드를 사용하세요. 링크 배틀은 출발선에서 새로 시작하는 친선 경기로 드라이버 기록에 반영되지 않습니다. 대전 중 **START + SELECT**로 취소할 수 있습니다.

### 상대차와 배경

- 35차종의 상대차를 시점별로 53개 각도에서 3D로 다시 렌더링했습니다. 원화의 기준 거리는 9m이며 주행 중에는 실제 거리에 따라 크기가 달라집니다. 리어뷰에서는 3D 깊이 정보를 이용해 회전할 때 차체 비율을 보정합니다.
- 범퍼뷰는 카메라 높이를 0.98m로 맞췄습니다. 차체 전체를 스프라이트 하나로 회전시켜 추월할 때 앞뒤가 따로 꺾여 보이던 현상을 줄였습니다. 앞뒤 바퀴의 접지점과 노면 높이에 맞춰 배치합니다. 아주 가까운 거리에서는 옆면이나 후면이 길어 보일 수 있습니다.
- 높은 산의 능선이 일자로 잘려 보이는 현상을 줄였습니다. 철망이 화면 위로 늘어나지 않도록 배경의 맨 윗줄을 비우고 옹벽 윗선이나 갓길을 따라 배치했습니다. 경사가 바뀔 때 갓길 나무와 관목이 뜨지 않도록 밑동 높이도 보정했습니다.
- 링크 배틀에서 배경 갱신, 타이어와 충돌 효과음 처리, 오디오 믹싱 시점을 조정했습니다. 부하가 클 때는 배경 일부를 다음 프레임에 갱신합니다.

## v0.8.3 verification

**mGBA 0.10.5** · [Tested build / 기준 빌드](#v083-rom)

| Test / 시험 | Scope / 범위 | Result / 결과 |
| --- | --- | --- |
| Simulated wireless · bumper view / 모의 무선 범퍼뷰 추종 | 62 × 1,583 ticks | 98,146 synchronized ticks · 0 missed frames |
| Simulated wireless · camera changes / 모의 무선 시점 전환 | 62 × 563 ticks | 34,906 synchronized ticks · 0 missed frames |
| Rival art / 상대차 원화 | 35 models × 53 angles | 1,855 bumper sprites decoded · 0 mask differences |
| Solo Myogi / 묘기 1인 완주 | Street battle / 대전 · Time Attack Free Run / 프리런 | 11,246 / 11,138 ticks · win and time verified after reboot |

The 62 conditions cover legal weather and time combinations across nine courses in both directions. These were opening runs with two emulator instances, including countdown and cancellation. Across both sets, no consecutive race screens were identical in 220,472 comparisons. There were no extra synchronization waits after startup or audio tick discrepancies. A separate driving test covered one condition per car. In an extra tight-turn test at roughly 3 m, the projected rear contact point differed from the road by up to 2.64 px.

62조건은 9개 코스 양방향의 허용 날씨와 시간대 조합입니다. 두 에뮬레이터로 출발 카운트와 취소 처리를 포함한 초반 구간을 시험했습니다. 두 시험의 주행 화면을 연속으로 220,472쌍 대조해 완전히 같은 화면은 0쌍이었습니다. 초기 연결 후 추가 동기화 대기와 오디오 틱 차이는 모두 0회였습니다. 35차종은 별도로 한 조건씩 주행했습니다. 약 3m 거리에서 급회전한 추가 시험에서는 후륜 기준점과 노면의 세로 차이가 최대 2.64px 남았습니다.

**Hardware testing is pending.** Wireless is experimental. These results do not establish physical adapter performance, full races in all 62 conditions or every car and condition pairing. Back up your 128 KiB Flash save and boot from power-on.

**실기와 실제 무선 어댑터는 아직 검증하지 않았습니다.** 무선은 시험 기능입니다. 62조건을 모두 완주하거나 35차종을 모든 조건과 조합한 결과는 아닙니다. 업데이트 전 128 KiB 플래시 세이브를 백업하고 전원을 켠 상태부터 시작하세요.

### v0.8.3 ROM

`InitialD-GBA-v0.8.3.gba` · 32 MiB · SHA-256

```text
bc4311a5fa6963350996e117a295559d86aed2fd9a4f17bcd70ba0634a94625e
```

---

# Initial D GBA v0.8.2

[한국어](#v082-한국어) · [Build guide](BUILDING.md) · [빌드 안내](BUILDING.ko.md)

## v0.8.2 English

### Hills and the downhill camera

- The road now follows each course’s grades. The chase camera lifts and tilts forward on descents so you can see the next bend. Look for steep grade signs, brake glow and sparks when you brush the rail. Thanks to [@tbui0801](https://github.com/tbui0801) for [#9](https://github.com/bangooh/initiald-gba/pull/9).
- In **Saved Data → Card Options**, set **HILLS** to **NORMAL**, **OFF** or **STRONG**. **HILL SPEED** controls how slopes affect both cars in offline rival races. Time Attack and Link Battle keep their usual speed rules.
- New cards start at **NORMAL / ON**. Existing cards retain their settings. Check **HILL SPEED** if you are upgrading. Press **A** to save or **B** to cancel.

### Roadside scenery, loading and frame pacing

- Restored trunk details and ground contact for 4,562 roadside placements across the nine courses. Trees behind a crest now use the visible road depth. This fixes the pair of trees poking through the asphalt during the Usui night battle.
- Fixed the loading graphics when starting another battle after a win. Reworked road projection, rival graphics transfers and audio mixing to reduce repeated frames during steering and camera changes. [#6](https://github.com/bangooh/initiald-gba/issues/6)
- Back up your 128 KiB Flash save and start from power-on. Avoid restoring a save state from an older build.

## v0.8.2 한국어

### 도로 고저와 내리막 시야

- 각 코스의 경사에 맞춰 도로가 오르내립니다. 내리막에서는 리어뷰 카메라가 높아지고 앞쪽을 내려다봐 다음 코너를 더 일찍 볼 수 있습니다. 급경사 표지판과 브레이크등 효과, 가드레일 접촉 불꽃도 추가했습니다. [#9](https://github.com/bangooh/initiald-gba/pull/9)를 제안하고 구현한 [@tbui0801](https://github.com/tbui0801) 님께 감사드립니다.
- **Saved Data → Card Options**에서 **HILLS**를 **NORMAL / OFF / STRONG**으로 설정합니다. **HILL SPEED**를 켜면 오프라인 대전에서 두 차량의 속도가 경사에 따라 달라집니다. 타임어택과 통신 대전의 속도 계산은 그대로입니다.
- 새 카드는 **NORMAL / ON**으로 시작합니다. 기존 카드는 설정을 유지하므로 업데이트 후 **HILL SPEED**를 확인하세요. **A**로 저장하고 **B**로 취소합니다.

### 갓길 나무와 연속 대전

- 9개 코스의 나무 밑동을 복원하고 갓길 식생 4,562곳의 접지를 바로잡았습니다. 능선 뒤의 나무를 앞쪽 도로가 가리도록 수정해 우스이 야간 분타전에서 나무 두 그루가 아스팔트 위로 보이던 문제를 해결했습니다.
- 승리 후 다음 대전으로 넘어갈 때 로딩 화면이 깨지는 문제를 수정했습니다. 도로 투영표를 미리 계산하고 상대차 그래픽 전송과 오디오 처리를 조정해 조향과 시점 전환 중 화면 반복을 줄였습니다. [#6](https://github.com/bangooh/initiald-gba/issues/6)
- 업데이트 전 128 KiB 플래시 세이브를 백업하세요. 이전 버전의 에뮬레이터 상태 저장을 불러오지 말고 전원을 켠 상태부터 시작하세요.

### v0.8.2 verification / 검증

| mGBA 0.10.5 | Result / 결과 |
| --- | --- |
| Time Attack · 9 courses × 2 directions × 2 views | 439,036 frames · 0 missed · 0 repeated |
| Myogi · back-to-back wins | 2 wins · 306 loading frames checked · saves verified |
| Usui night · 1,248 input sequences per setting | HILL SPEED ON and OFF · 67,392 frames each · 0 missed frames, repeats or audio underruns |
| Card settings | 24 independent boots |

These are emulator results. Physical GBA and flash cartridge tests are pending. 실기와 플래시 카트는 이번 검증 범위에 포함되지 않습니다.

**ROM SHA-256** · 32 MiB

```text
00a2436b5bc1c92d5198d5607ff47d531d2b0a7d6e43f515174f4dcd3cfdcb9b
```

---

# Initial D GBA v0.8.1

[한국어](#v081-한국어) · [Build guide](BUILDING.md) · [빌드 안내](BUILDING.ko.md) · [Changes since v0.8.0](https://github.com/bangooh/initiald-gba/compare/v0.8.0...v0.8.1)

## v0.8.1 English

### Cars and camera

- **All 35 cars** keep their proportions in both camera views. Steering past a rival on a straight no longer makes the car lean with the camera.
- **Chase view** now tracks sharp turns in smaller steps across the existing 53 angles. During a pass, the renderer uses the rival’s heading and position to choose the visible side. Close-range placement takes both front and rear tire contact into account.
- **Driver plates** show the first three characters of your name on the rear of your car. The lettering moves with the suspension and stays together as the car turns.

### Scenery and night driving

- Mountain ridges mix different tree silhouettes and undergrowth. Staggered stone joints and shading break up repeating patterns on rocky slopes and distant retaining walls. The road surface has more varied grain across all nine courses, with the original markings and shoulders intact.
- Headlights now spread over **54°** in both views. Trees and roadside objects no longer cut holes in the lighting on the pavement.
- Fixed the black road and broken scanlines reproduced against Bunta at night on Usui. Late frames reuse completed road and lighting data. Distant scenery updates are spread across frames during chase-view battles. [#6](https://github.com/bangooh/initiald-gba/issues/6)

### Menus and audio

- **No more arcade selection countdowns.** Take your time choosing a car, transmission, tuning, driver name and game mode. Post-race choices also wait for input. The starting countdown, race clock and **L · TIME LIMIT** difficulty setting are unchanged.
- Browse music with **L/R**. **A** or **START** saves a changed selection once. **B** restores the previous track. A Flash write can still pause sound briefly. [#4](https://github.com/bangooh/initiald-gba/issues/4)
- Restored music, engine sounds and effects in VBA Next 1.0.2.

## v0.8.1 한국어

### 차량 그래픽과 카메라

- **35차종 모두** 리어뷰와 범퍼뷰에서 상대차의 가로·세로 비율이 유지됩니다. 직선에서 플레이어가 조향할 때 상대차까지 카메라를 따라 기울던 현상을 고쳤습니다.
- **리어뷰**에서 급회전할 때 기존 53방향 원화를 더 작은 각도 간격으로 전환합니다. 추월할 때는 상대차의 진행 방향과 위치에 맞춰 보이는 측면을 고르고, 근거리에서는 전후륜이 노면에 닿는 위치를 함께 고려합니다.
- **플레이어 차량의 뒤 번호판**에 드라이버 이름의 첫 세 글자가 표시됩니다. 차체가 회전하거나 서스펜션이 움직여도 글자가 갈라지지 않도록 조정했습니다.

### 산악 배경과 노면, 야간 조명

- 산 능선의 나무 모양과 수풀 배치를 다양하게 바꾸고, 암벽과 옹벽에 쓰이는 돌무늬의 줄눈과 명암을 조정했습니다. 9개 코스 모두 차선과 갓길은 유지하면서 노면의 반복 무늬를 줄였습니다.
- 두 시점 모두 헤드라이트가 **54도**로 넓게 퍼집니다. 나무와 도로변 물체가 노면에 비치는 빛을 끊던 현상도 고쳤습니다.
- 우스이 야간 분타전에서 도로가 검게 깨지고 가로줄이 생기던 문제를 수정했습니다. 화면 준비가 늦으면 직전 도로와 조명 정보를 다시 사용합니다. 리어뷰 대전에서는 원경 계산을 여러 프레임에 나눠 처리합니다. [#6](https://github.com/bangooh/initiald-gba/issues/6)

### 메뉴와 오디오

- **메뉴 선택 시간 제한을 없앴습니다.** 차량·변속기·튜닝·이름·모드를 고르거나 경기 후 재도전을 결정할 때 시간이 지나도 자동 선택되지 않습니다. 출발 카운트다운과 경기 시계, **L · TIME LIMIT** 난이도 설정은 유지합니다.
- **L/R**로 곡을 넘길 때는 저장하지 않습니다. **A**나 **START**로 변경한 곡을 확정할 때 한 번만 저장하며, **B**로 취소하면 이전 곡으로 돌아갑니다. 실제 저장 중에는 소리가 잠시 멈출 수 있습니다. [#4](https://github.com/bangooh/initiald-gba/issues/4)
- VBA Next 1.0.2에서 음악과 엔진음, 효과음이 들리지 않던 문제를 수정했습니다.

## Upgrading / 업데이트 방법

Back up your in-game save, set **Flash 128 KiB** and boot the new ROM from power-on. Avoid loading emulator states from an earlier build. This is a source release. No ROM, save files or game data are included.

게임 내 세이브를 백업하고 **Flash 128 KiB**로 설정한 뒤 전원을 켜서 시작하세요. 이전 버전의 에뮬레이터 상태 저장은 불러오지 마세요. 소스만 공개하며 ROM·세이브·게임 데이터는 포함하지 않습니다.

## Verification / 검증

| Test / 시험 | Result / 결과 |
| --- | --- |
| mGBA 0.10.5 time trials / 타임어택 | 9 courses × 2 directions × 2 views · 439,036 frames · 0 drops · 0 repeated screens |
| Save and ghost loading / 기록·고스트 불러오기 | 36/36 result cards matched v0.8.0 byte for byte and loaded after a cold boot |
| Transmission and mode menus / 변속기·모드 선택 | 7,200 idle frames per screen in each emulator · 0 automatic selections |
| Usui night battle / 우스이 야간 대전 | 1,248 input variations · 67,392 frames · 0 black-road cases · 174 repeated frames |
| mGBA and VBA Next audio / 주행 오디오 | 36 × 600 time-trial ticks and a separate 7,600-frame drive per core · 0 silent frames or buffer underruns |

All 174 repeated frames held the previous screen intact. Two separate battle stress inputs each triggered one internal audio underrun in mGBA without a silent output frame or missed callback. The second-race loading glitch was not reproduced. These checks cover emulators only.

남은 화면 반복 174회는 직전 정상 화면과 픽셀이 모두 같았습니다. 별도 대전 부하 시험 두 건에서는 mGBA 내부 오디오 버퍼 부족이 각 1회 기록됐지만 출력이 끊긴 프레임은 없었습니다. 두 번째 레이스 로딩 오류는 재현되지 않았습니다. 위 결과는 에뮬레이터에서 측정했습니다.

[Hardware audio / 실기 음향 #2](https://github.com/bangooh/initiald-gba/issues/2) · [Supercard SD #3](https://github.com/bangooh/initiald-gba/issues/3)

### v0.8.1 build checksum / 빌드 검증값

`release/TR75RED6.gba` · 32 MiB · SHA-256

```text
6c4ffff4389235f642503decfe071fe5282f52ab7cc302542652cbca62c8493f
```

---

# Initial D GBA v0.8.0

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
