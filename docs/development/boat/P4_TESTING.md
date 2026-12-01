# Boat P4 기본 표시·사용자 배치 구현·테스트 기록

- 작성일: 2026-11-23
- 브랜치: `feat/boat-ui`
- 기준: P3 `35c837609`, Stable v5.1.5 기반
- 상태: 기본 표시 범위 로컬 구현·자동 검증 완료. P4 전체 인수 완료가 아님
- 환경: macOS 26.6.2 arm64, AppleClang 21, Qt 6.11.1, Debug, PX4/APM 포함, GStreamer 비활성

## 1. 구현한 기능

| 항목 | Boat 처리 | 기존 기체·사용자 설정 |
| --- | --- | --- |
| 지도 아이콘 | 선수 방향이 위인 Boat opaque/outline SVG 제공. 기존 Heading 회전 경로 사용 | 기본 FirmwarePlugin의 비Boat 아이콘과 커스텀 플러그인의 virtual override 유지 |
| 타입 변경 | `Vehicle.vehicleImageOpaque/Outline`에 `vehicleTypeChanged` 알림 적용 | Rover↔Boat 변경 시 QML 바인딩이 실제 리소스로 갱신 |
| 새 기본 계기판 | 대지속도·Heading·GPS COG·Home 거리·다음 WP 거리·복귀 예상시간 | Rover·Multirotor·FixedWing·VTOL의 기존 기본 구성 유지 |
| 기체 카드 | 대지속도·Heading 두 항목 | 기존 Rover·항공기 카드 구성 유지 |
| 사용자 배치 | Boat 전용 저장 키, 기존 공용 Rover/Boat 배치 최초 1회 복사 | 기존 공용 배치는 삭제·수정하지 않으며 이후 Boat 편집은 별도 저장 |
| 기본값 초기화 | Boat 배치만 기본값으로 초기화 | Rover·드론 배치 보존, 이전 배치를 매번 다시 가져오지 않음 |
| 공통 체크리스트 | Boat 초기 점검·출항·수상 항로 문구, 기체/타입 변경 시 점검 상태·지연 콜백 초기화 | 기존 Rover 점검 항목·임계값과 다른 기체의 모델 선택 유지 |
| 상단 상태 | Boat가 `flying/landing` 플래그를 보고해도 `Armed`로 표시, 공중 상태로 해석하지 않음 | Rover·드론 기존 문구·조건 유지, 단절/복구·기체 없음 표시 유지 |

`Armed`는 PX4의 armed 상태다. 실제 이동·엔진 시동·추진 정지를 새로 추정하지 않는다.
Heading과 GPS COG는 별도 Fact로 표시한다. Heading은 기존 ATTITUDE 경로, COG는 기본 GPS Fact의
`GPS_RAW_INT.cog` 경로를 사용한다. COG 미지원 sentinel은 기존 GPS 처리대로 NaN이며 실제 0도는 유효 값이다.
수신 만료 정책은 후속 범위다.

## 2. 저장 설정 이관

기존 키는 `<settingsGroup>-<vehicleClass>`이고 Rover와 Boat가 같은 클래스를 사용했다.
다른 기체의 기존 키는 유지하며 Boat만 다음 키를 사용한다.

```text
기존 Rover/Boat 공용 배치
  <settingsGroup>-<VehicleClassRoverBoat>
                 |
                 | Boat 최초 사용: 기존 사용자 배치가 있으면 복사
                 v
Boat 배치: <settingsGroup>-Boat
초기화 이력: <settingsGroup>-BoatInitialized

Rover: 기존 키 유지
Boat:  새 키로 편집·저장·복원
```

- 이미 Boat 배치가 있으면 기존 공용 배치로 덮어쓰지 않는다.
- 사용자가 저장한 배치는 고도 항목을 포함하더라도 강제로 교체하지 않는다.
- 새 Boat 기본 구성을 원하면 Boat를 선택한 상태에서 계기판의 기본값 초기화를 사용한다.
- 이관 후 Boat만 초기화하면 다음 실행/기체 전환 시 옛 공용 배치를 다시 복사하지 않는다.
- 기체 카드들은 각 기체가 읽어야 할 배치 키를 사용한다. Boat 카드 편집으로 Rover·드론 배치가 바뀌지 않는다.

## 3. 검증

| 테스트 | 검증 내용 |
| --- | --- |
| `BoatPresentationTest` | Boat/Rover/Multirotor/FixedWing/VTOL × 기본 바/기체 카드 10행 |
| 같은 테스트 | Boat/기존 아이콘 경로·SVG 렌더링, 타입 변경 알림과 실제 QML 바인딩 갱신 |
| 같은 테스트 | 기존 배치·폰트 이관, 원본 보존, 기존 Boat 배치 우선, 재생성·전환·Boat만 초기화 |
| 같은 테스트 | Boat·Rover·드론 카드 동시 표시 시 Fact·사용자 편집의 기체 간 분리 |
| 같은 테스트 | 기존 Fact의 NaN과 유효한 대지속도 0·Heading 0 구분. 수신 만료 검증을 대신하지 않음 |
| `BoatTelemetryTest` | 실제 VFR_HUD/ATTITUDE/GPS_RAW_INT 파싱으로 초기 미수신·무효 속도·유효한 0, Heading≠COG와 GPS sentinel 검증 |
| 같은 테스트 | m/ft·m/s/knots와 무관한 복귀 예상시간, 무효 거리/속도 후 이전 예상값 제거·회복, 기존 Rover·드론 경로 유지 |
| `BoatChecklistTest` | 실제 체크리스트의 Boat/Rover/Multirotor/FixedWing/VTOL/Sub 전환, 통과 상태 분리·지연 콜백 취소·동일 객체 타입 변경·null 처리 |
| `BoatStatusTest` | 실제 MainStatusIndicator에서 Boat armed/flying/landing, Rover·멀티로터·고정익·VTOL, 단절/복구·null 상태 |

최종 기본 표시·텔레메트리·공통 점검 변경에서 전체 Unit 200개를 포함한 관련 CTest 217개가 통과했다.
최종 `ctest -L Unit` 단독 실행도 200개 모두 통과했다.
원본 로그와 목록은 로컬 `build/boat-p3/boat-p4-validation/`과
`build/boat-p3/boat-telemetry-validation/`, `build/boat-p3/boat-checklist-validation/`에 보관한다.

- Mac 앱·테스트 빌드 통과.
- 변경 생산 C++ 3개 Clang-Tidy 종료 코드 0. 기존 경고는 남아 있으며 분석용 compile database에서 AppleClang PCH를 제외했다.
- 변경 QML/하네스는 공식 Qt qmllint 종료 코드 0, 기존 경고 유지.
- 기본 표시 범위의 CMake lint, Q_ASSERT·로그·null·번역·테스트 대기/메시지 정책 검사 통과.
  텔레메트리 보완 범위의 null 검사에는 `Vehicle.cc`의 기존 `getParameter()` 경고 2개가 남으며 기준 코드에서도 재현했다.
  나머지 해당 정책 검사와 CMake lint는 통과했다.
- 새 C++ 테스트는 clang-format 검사 통과. 기존 파일 전체 포맷 위반 등으로 전체 lint/CI 통과로 기록하지 않는다.
- SVG는 Qt로 렌더링해 형태·방향·두 스타일을 시각적으로 확인했다.
- GStreamer 비활성 테스트 내부 skip은 영상 기능을 검증한 결과가 아니다.

### 추가 보완: 미수신·무효 값과 방향 분리

- Boat 생성 또는 타입 11 진입 시 Heading·대지속도·다음 WP 거리·복귀 예상시간을 미수신 NaN으로 초기화한다.
  Home 거리는 현재 좌표와 Home의 유효성으로 다시 계산한다. Rover·드론의 기존 초기값은 유지한다.
- Boat의 VFR_HUD 대지속도가 NaN·무한대·음수이면 0으로 채우지 않고 NaN으로 표시한다.
  대지속도는 크기 값이므로 음수를 기어/역추진 상태로 해석하지 않는다.
- 대지속도 0은 유효한 정지 속도다. 이때 복귀 예상시간은 계산하지 않으며 NaN이다.
- 복귀 예상시간은 현재 대지속도로 Home까지 직선 이동한다고 가정한 시간이다.
  raw 거리(m)/raw 속도(m/s)로 계산하므로 화면의 feet·knots 선택이 시간을 바꾸지 않는다.
- 거리 또는 속도가 무효하면 이전 추정값을 지우며, 유효한 샘플을 다시 받으면 계산을 재개한다.
- 기본 계기판의 GPS Course Over Ground와 Heading을 서로 덮어쓰거나 대신하지 않는다.
- 이 보완은 명시적인 미수신/무효 상태 처리다. 메시지별 타임아웃·지연·단절 후 값 만료의 전체 구현은 아니다.

### 추가 보완: 공통 체크리스트와 기체 전환

- Rover/Boat 공통 점검 모델을 계속 재사용하며 Boat 제목·출항·수상 항로 확인 문구를 구분한다.
  기존 배터리/GPS/RC 점검 기준을 임의로 바꾸거나 새로운 선박 장비의 자동 점검을 가정하지 않는다.
- 기체 포인터 또는 타입이 바뀌면 이전 점검 통과 상태를 해제하고 현재 타입의 모델을 선택·초기화한다.
- 이전 그룹의 통과 지연 타이머를 중지하고 빈 모델·전환 중 생성되지 않은 그룹을 통과로 처리하지 않는다.
- 연결 기체가 없어도 체크리스트 상태를 null 기체에 쓰지 않는다.
- 같은 기체의 화면을 다시 여는 기존 흐름과 다른 기체의 모델 선택은 유지한다.

### 추가 보완: 통신 단절 후 데이터 복구 — 2026-11-24

작업 브랜치는 `feat/boat-link-recovery`이며 기본 표시 커밋 `4c7ee8c00`에서 분기했다.

- 기존 `VehicleLinkManager.communicationLost`가 전체 통신 단절을 판정하면 Boat의 대지속도,
  Heading, GPS/보조 GPS COG, 다음 WP 거리, Home 거리·방위와 복귀 예상시간을 미수신 NaN으로 전환한다.
- 마지막 지도 좌표와 Home 위치, 저장된 계획·사용자 배치는 유지한다. 마지막 지도 좌표를 새 실시간 거리로 사용하지 않는다.
- heartbeat 또는 Home 갱신만으로 이전 계기 값을 복원하지 않는다. 새 위치가 와야 Home 거리를 계산한다.
  위치 값이 단절 전과 같아도 새로 받은 유효 샘플이면 복구한다.
- 복구한 각 stream은 해당 필드만 갱신한다. Heading과 COG, 속도와 다음 WP 거리를 서로 대신하지 않는다.
- Boat의 위치·자세 소스 우선순위 이력을 단절 시 해제한다. 다시 들어온 GLOBAL_POSITION_INT를 우선하며,
  아직 해당 stream이 없으면 유효한 3D GPS 위치를 재사용할 수 있다. quaternion을 받았던 이전 연결 때문에
  새 ATTITUDE stream이 무시되지 않게 한다. 기존 Rover·항공기의 소스 선택은 유지한다.
- Home 거리 또는 대지속도 변경 시 복귀 예상시간을 함께 다시 계산한다. 어느 쪽이 먼저 도착해도 복구하고,
  거리 무효 또는 속도 0이면 이전 예상시간을 지운다.

이는 전체 연결 단절·복구 처리다. 일부 센서 stream만 멈추거나 PX4가 오래된 원천 값을 반복 송신하는 경우의
만료를 검증하지 않는다. 항목별 timeout은 D04의 실제 발행 주기 확인 후 결정한다.
고지연 링크·다중 링크의 단절 판정 기준도 기존 LinkManager를 따른다.

`BoatLinkRecoveryTest`는 실제 MockLink 연결·전체 단절 판정과 Vehicle의 수신 경로를 사용한다.
PX4/ArduPilot × Boat/Rover/Multirotor/FixedWing/VTOL 10조합에서 단절·heartbeat 복구,
Boat의 값별 재수신·같은 위치·GPS fallback·quaternion→Euler 재학습·유효한 0을 검증한다.
`BoatTelemetryTest`에는 새 속도 없이 거리만 바뀌는 경우의 예상시간 갱신·무효화 검증을 추가했다.

```bash
ctest --test-dir build/boat-p3 --output-on-failure --parallel 2 \
    -R '^(BoatLinkRecoveryTest|BoatTelemetryTest|VehicleLinkManagerTest|BoatNavigationTest)$'
```

로컬 빌드·검사 로그는 `build/boat-p3/boat-link-recovery-validation/`에 저장한다.
Mac Debug 빌드, `BoatLinkRecoveryTest` 10조합, 확장한 `BoatTelemetryTest`,
전체 Unit 200개가 통과했다. 최종 단일 CTest 실행에서도 전체 Unit과 Boat·계획·QML·링크를 포함한
213개가 모두 통과했다. 변경 생산 C++ 2개 Clang-Tidy는 기존 경고를 남기고 종료 코드 0이었다.
변경 문서 markdownlint, 새 테스트 clang-format, Q_ASSERT·로그·고정 대기·테스트 메시지·번역·CMake 정책 검사를 통과했다.
전체 pre-commit은 기존 npm `EALLOWGIT` 도구 설치 오류로 실행을 완료하지 못했다.
Vehicle null 검사에는 기준 코드의 `getParameter()` 경고 2개가 남아 있다. 전체 lint/CI 통과로 표기하지 않는다.
SITL 수동 인수에서는 전체 MAVLink 송신 중단→단절→heartbeat만 재개→각 stream 재개를 나누어 확인한다.
재연결 자체를 새 센서 값 또는 명령 재실행의 근거로 사용하지 않는다.

### 추가 보완: Boat 가상 조이스틱 입력 세션 — 2026-11-24

작업 브랜치는 `feat/boat-virtual-joystick`이며 연결 복구 커밋 `e93ca99fc`에서 분기했다.

- Boat에서는 초기 연결 완료·통신 정상·조이스틱 설정 켜짐·컨트롤 표시/활성 상태를 모두 확인하고,
  해당 상태에서 새 터치를 시작한 뒤에만 기존 25Hz 입력 송신을 시작한다.
- Boat 간 전환, Boat 진입/이탈, 기체 없음, 연결 단절, 화면 숨김/비활성화, 초기 연결 상태와
  조이스틱 설정·좌우 배치·자동 복귀 옵션 변경 시 이전 입력 세션을 취소한다.
- 취소는 축 값 0과 터치 추적 해제를 뜻한다. 뒤늦게 도착한 이전 터치의 release/cancel 또는
  화면 크기 변경이 새 기체의 축 값을 다시 바꾸지 못하게 한다. 재연결·재표시 자체로 송신을 재개하지 않는다.
- 새 Boat 조작이 시작된 뒤의 자동 복귀/스로틀 유지, 좌우 배치와 축 배율은 기존 설정을 따른다.
  사용자 설정을 저장·덮어쓰지 않는다. Boat를 거치지 않는 기존 Rover·항공기의 입력 흐름은 유지한다.
- C++의 Boat 가상 입력 진입점도 비활성 기체·초기 연결 중·통신 단절 상태를 거부한다.
  네 축 중 하나라도 NaN/무한대 또는 정규화 범위 `[-1, 1]` 밖이면 전체 입력을 보내지 않는다.
  기존 물리 조이스틱 우선순위와 MANUAL_CONTROL 축 매핑은 유지한다.

새 `BoatVirtualJoystickTest`는 실제 VirtualJoystick·JoystickThumbPad와 QML 타이머를 사용한다.
Boat/Rover/Multirotor/FixedWing/VTOL × 좌우 배치 × 자동 복귀의 20조합,
단절/표시/활성/초기 연결/설정 변경, 기체 전환과 같은 객체 타입 변경, 취소된 터치의 release·resize를 검증한다.
송신 대상은 기록용 QML endpoint이며 물리 선박 동작을 모사하지 않는다.
`BoatNavigationTest`에는 MockLink로 실제 MANUAL_CONTROL 축 배율·기체 ID,
잘못된 축·비활성 Boat·통신 단절 시 미송신과 복구 후 새 호출을 검증하는 항목을 추가했다.
미송신 검증은 뒤따르는 PING 수신을 송신 큐 처리 완료의 근거로 사용한다.

```bash
ctest --test-dir build/boat-p3 --output-on-failure --parallel 2 \
    -R '^(BoatVirtualJoystickTest|BoatNavigationTest)$'
```

검사 로그는 `build/boat-p3/boat-virtual-joystick-validation/`에 저장한다.
Mac Debug 빌드와 최종 단일 CTest 실행의 215개가 통과했다. 전체 Unit 200개, Boat·MissionManager·
기존 Joystick 테스트와 TopLevelViews/PlanView/링크 회귀를 포함한다.
변경 QML 3개 qmllint와 생산 C++ Clang-Tidy는 기존 경고를 남기고 종료 코드 0이었다.
변경 테스트 clang-format, 문서 markdownlint와 Q_ASSERT·고정 대기·테스트 메시지·CMake 검사를 통과했다.
전체 pre-commit은 npm 도구 설치/캐시 오류로 완료하지 못했으며 기존 전체 lint 제한은 남아 있다.
이는 가상 입력의 대상·세션 보호다. 정규화 축 0이 실제 추진 중립/정지를 보장하거나,
음수 thrust가 실제 역추진을 지원한다고 판단하지 않는다. 입력 송신 중단 후 PX4의 동작과
물리 조이스틱·제어권·중립·역추진은 실제 펌웨어·선박/SITL에서 별도로 인수해야 한다.

### 추가 보완: GPS COG 입력 유효성 — 2026-11-24

작업 브랜치는 `feat/boat-gps-validity`이며 가상 입력 보완 `4c15c32f2`에서 분기했다.

- Boat의 GPS_RAW_INT와 GPS2_RAW COG에 동일한 검증을 적용한다.
  알려진 GPS fix `2D(2)`~`PPP(8)`와 COG `0`~`35999` cdeg를 함께 만족해야 수치로 표시한다.
  유효한 0은 북쪽 0도로 보존한다.
- GPS 없음/위치 fix 없음(0/1), 알 수 없는 fix 값, COG sentinel `65535`와 범위 밖 각도는 NaN으로 전환한다.
  이전 유효 값이 있어도 유지하지 않으며, 다음 정상 샘플로 복구한다.
- Heading은 변경하지 않으며 GPS와 보조 GPS도 서로 덮어쓰지 않는다. GPS2를 기본 COG로 자동 대체하지 않는다.
  2D fix의 유효 COG가 있어도 Vehicle의 기존 3D GPS 위치 fallback 조건을 완화하지 않는다.
- 기존 Rover·Multirotor·FixedWing·VTOL의 COG 처리와 Vehicle 문맥이 없는 FactGroup 사용은 유지한다.

이는 COG 값·fix enum의 표시 유효성이다. 정지/저속에서 COG가 얼마나 정확한지, 원천 수신 주기·만료,
좌표/속도/Heading의 품질과 동일한 판단으로 확장하지 않는다. 신규 GPS fix enum이 도입되면 표시 정책을 다시 검토한다.
규격 근거는 고정 XML `c409cf690454db6d3e004bd14173bc6c7ff1e0ff`와
[MAVLink GPS_RAW_INT](https://mavlink.io/en/messages/common.html#GPS_RAW_INT),
[GPS2_RAW](https://mavlink.io/en/messages/common.html#GPS2_RAW),
[GPS_FIX_TYPE](https://mavlink.io/en/messages/common.html#GPS_FIX_TYPE)다.

`BoatTelemetryTest`에 기체 5종 × GPS 2종 × 명시적 입력/기대 값 13종의 130행과
Vehicle 문맥 없음, 이전 값 무효화·0도 복구·Heading/보조 GPS 독립성 검증을 추가했다.
검사 로그는 `build/boat-p3/boat-gps-validity-validation/`에 저장한다.
Mac Debug 빌드와 전체 Unit 200개를 포함한 최종 회귀 215개가 통과했다.
생산 C++ 2개 Clang-Tidy는 기존 경고를 남기고 종료 코드 0이며, 새 코드의 implicit-bool 경고는 수정했다.
변경 테스트 clang-format·문서 markdownlint·Q_ASSERT·null·고정 대기·테스트 메시지 검사를 통과했다.
앞 절에 기록한 전체 pre-commit/CI 제한과 실제 Ubuntu/SITL·선박 인수 대기는 계속 남아 있다.

### 추가 보완: Boat 자세 quaternion의 무효 값 — 2026-11-24

작업 브랜치는 `feat/boat-attitude-validity`이며 SITL 문서 커밋 `d640ebd53`에서 분기했다.

- Boat의 ATTITUDE_QUATERNION에서 모두 0인 quaternion이 `atan2(0,0)`을 거쳐 북쪽 0도로 표시되지 않게 한다.
  유효한 무회전 표현 `(1,0,0,0)`은 실제 Heading 0도로 유지한다.
- 회전 quaternion/representation offset의 비유한 성분과, 변환할 quaternion norm의 0·underflow·overflow를
  사용할 수 없는 자세 입력으로 처리한다. 해당 메시지의 roll/pitch/Heading과 각속도 Fact를 NaN으로 전환한다.
- 다음 정상 quaternion은 자세 값과 각속도를 복구하며 GPS COG를 변경하지 않는다.
  유효한 입력의 기존 회전 변환·offset 적용 조건·quaternion 우선순위를 유지한다.
- 기존 Rover·항공기의 변환 경로는 유지한다. 공통 Euler/quaternion 처리에는 Vehicle 부재 방어를 추가했다.

이는 구조적으로 사용할 수 없는 quaternion 처리다. 유한 norm만으로 센서 정확도·항해 방향·원천 생존성을 보증하지 않는다.
규격의 quaternion 순서와 무회전 표현은
[MAVLink ATTITUDE_QUATERNION](https://mavlink.io/en/messages/common.html#ATTITUDE_QUATERNION)을 따른다.
`BoatTelemetryTest`에 기체 5종 × 입력 10종의 50행, 이전 값 제거·정상 0도 복구·COG 독립성과
Vehicle 부재 시 Euler/quaternion 무시 검증을 추가했다.
검사 로그는 `build/boat-p3/boat-attitude-validity-validation/`에 저장한다.
Mac Debug 빌드, 50행을 추가한 BoatTelemetryTest와 연결 복구 회귀,
최종 단일 CTest 실행의 전체 Unit 200개 포함 215개가 통과했다.
생산 C++ Clang-Tidy는 기존 경고를 남기고 종료 코드 0이며 새 null 가드의 implicit-bool 경고는 수정했다.
변경 테스트 clang-format·문서 markdownlint·Q_ASSERT·null·고정 대기·테스트 메시지 검사를 통과했다.
전체 lint/CI와 실제 Ubuntu/SITL·실선 검증의 미완료 상태는 유지한다.

## 4. 실행과 수동 확인

P4 로컬 검증은 기존 `build/boat-p3` 빌드 디렉터리를 재사용했다.
디렉터리 이름은 실행 파일의 구현 단계를 보장하지 않으므로 현재 브랜치와 빌드 결과를 함께 확인한다.

```bash
git branch --show-current
cmake --build build/boat-p3 --parallel 6
open -n build/boat-p3/Debug/QGroundControl.app --args --allow-multiple
ctest --test-dir build/boat-p3 --output-on-failure --parallel 2 \
    -R '^(BoatPresentationTest|BoatStatusTest|BoatGuidedActionsTest|BoatPlanEditorsTest|ToolbarIndicatorUITest)$'
```

1. Boat를 선택하고 기존 사용자 배치가 없을 때 대지속도·Heading·COG·거리·복귀 예상시간 중심의 기본값을 확인한다.
2. 기존 배치가 있다면 그대로 이관되는지 확인한다. Boat만 초기화한 뒤 Rover·드론 배치를 비교한다.
3. 기존 장비 연결에서 타입 11을 보고할 때 지도에 Boat가 표시되고 Heading으로 회전하는지 확인한다.
4. 미수신 값과 실제 0 속도/0도 Heading, 통신 단절과 복구를 각각 확인한다.
5. armed 상태를 실제 이동·시동·중립·정지 여부로 해석하지 않고 펌웨어·장비 상태와 별도로 대조한다.

## 5. 남은 P4 범위

- 원천별 유효성의 나머지 조건·수신 만료·복구 정책과 펌웨어 메시지 계약 확정.
- 실제 조이스틱의 조향·추진·중립·역추진·입력 상실과 제어권 검증.
- 선박·운용환경별 장비 점검 항목·임계값·체크리스트 인수와 나머지 화면 문구·접근성 검토.
- Android/좁은 화면, 실제 PX4/SITL·실선, 사용자 장기 저장 설정에 대한 수동 인수.

기본 표시의 자동 검증을 P4 전체 완료, 실제 선박 인수 또는 공식 QGC 지원 승인으로 기록하지 않는다.

## PX4 Boat 가상 입력 중립 매핑 — 2026-11-25

FirmwarePlugin을 통해 PX4 Boat의 중심 스틱을 MANUAL_CONTROL.z 500으로 변환한다.
기존 펌웨어·기체·물리 입력 보존과 실제 UDP SITL 검증의 범위·결과는
[중립 매핑·SITL 검증 기록](P4_NEUTRAL_TESTING.md)을 따른다.

## 개별 수신 만료·방향 미확인 표시 — 2026-12-01

전체 링크 단절과 별개로 선택 stream의 수신 만료·복구 및 방위 미확인 compass/map 표시를 보완한다.
사용자 승인 개발 프로필과 검증 범위는 [수신 만료 테스트 기록](P4_FRESHNESS_TESTING.md)을 따른다.

## PX4 Boat 물리 입력 중립 보완 — 2026-12-01

물리 조이스틱의 중앙 0 모드에서도 PX4 Boat 중립이 z 500이 되도록 펌웨어 hook을 추가한다.
전체 범위 모드·다른 기체/펌웨어·공통 송신기·가상 입력 값은 보존한다.
중앙 0 모드의 후진 제한과 USB 장비 시험 범위는 [별도 검증 기록](P4_PHYSICAL_JOYSTICK_TESTING.md)을 따른다.
