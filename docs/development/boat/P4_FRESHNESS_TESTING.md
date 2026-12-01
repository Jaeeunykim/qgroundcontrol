# Boat P4 수신 만료·방향 표시 검증

- 작성일: 2026-12-01
- 브랜치: `feat/boat-telemetry-freshness`
- 기준: `a4b32e240` (PX4 Boat 가상 조이스틱 중립 수정)
- 정책: 사용자가 승인한 개발용 표시 기준. 실선·펌웨어 failsafe 기준의 확정이 아님.

## 1. 개발용 수신 만료 기준

| 표시 그룹 | 갱신 입력 | 만료 |
| --- | --- | --- |
| 자세 | 선택된 ATTITUDE 또는 ATTITUDE_QUATERNION | 2초 |
| 선박 위치 | 채택된 GLOBAL_POSITION_INT 또는 기존 위치 fallback | 3초 |
| 대지속도 | VFR_HUD | 3초 |
| GPS/GPS 2 | 각각 GPS_RAW_INT/GPS2_RAW | 5초 |
| 항로 상태 | NAV_CONTROLLER_OUTPUT | 5초 |

QGC의 로컬 단조 시계로 마지막 수신 이후 시간을 계산한다. 검사는 250ms 간격이며 UI 이벤트 처리 지연이
추가될 수 있다. heartbeat나 다른 stream의 수신이 개별 데이터의 만료를 연장하지 않는다.
한 번도 받지 않은 선택 stream은 만료 경고를 만들지 않는다.
타이머는 Boat에서 데이터가 도착한 후에만 실행하고, 모든 stream 만료·세션 초기화·타입 변경 시 중지한다.

이는 원천 센서의 측정 시각을 보증하지 않는다. PX4가 오래된 값을 새 패킷으로 반복 보내는 경우의
원천 age/valid 계약은 계속 별도다. 저주기/고지연 링크 및 실선 환경에는 실측 후 정책 재검토가 필요하다.

## 2. 만료와 복구

- 자세 만료: roll/pitch/Heading 및 각속도를 NaN으로 전환한다.
- 속도 만료: 대지속도와 그 값에 의존하는 복귀 예상시간을 무효화한다.
- 위치 만료: 마지막 지도 좌표는 보존하되 Home 거리·방향·복귀 예상시간 계산에 사용하지 않는다.
  Home 변경만으로 이전 좌표가 다시 최신 값이 되지 않는다.
- GPS 만료: 해당 GPS stream의 위치·COG·yaw·정확도 표시를 무효화하고 fix/count를 미가용 상태로 전환한다.
  독립 GNSS integrity 메시지의 상태나 고지연 메시지가 새로 갱신한 위치/정확도는 이 타이머로 덮어쓰지 않는다.
- 항로 상태 만료: 다음 WP 거리·방향을 무효화한다.
- 새 데이터로 해당 그룹만 복구한다. 같은 좌표·속도 0·Heading 0도 유효한 새 샘플이다.
- quaternion stream 만료 후 새로운 Euler 자세를 허용하고, GLOBAL_POSITION_INT 만료 후 새 GPS fallback을 허용한다.
  우선순위 때문에 사용하지 않은 샘플은 선택 stream의 수명을 연장하지 않는다.
- 위치 fallback의 no-fix/알 수 없는 fix 및 잘못된 위치는 즉시 거리 계산에서 제외한다.

기본 Boat 자세·속도·GPS·항로 stream은 해당 기체의 FC component에서 수신한 패킷으로만 갱신한다.
다른 system/component의 메시지로 표시가 복구되지 않는다. 외부 센서 component가 직접 게시하는 구성은
현재 FC 소유 stream 프로필과 별도로 검토해야 한다.
Rover·Multirotor·FixedWing·VTOL의 기존 입력·표시 경로는 유지한다.

## 3. 화면 표시

Fly View에 만료된 데이터 그룹과 새 수신 대기 상태를 표시한다.
표시 문구는 번역 가능한 QML 문자열과 기존 QGC 팔레트를 사용하며 모드 전환·arm/disarm 명령을 보내지 않는다.
좁은 화면에서는 문구를 줄바꿈하고 기존 좌우 도구 영역을 피하도록 폭을 제한한다.

Boat의 Heading이 미수신/무효/만료이면:

- 계기판의 방향 화살표를 숨기고 숫자는 `—`로 표시한다.
- 지도에서는 Boat의 북향 화살표 대신 방향 없는 `?` 위치 표식을 제공한다.
- nose-up 기준 방위를 알 수 없으면 그 기준에 의존하는 보조 방향 표시를 숨긴다.
- 유효하지 않은 COG/속도로 COG 화살표가 표시되지 않는다.
- Heading 0도가 새로 도착하면 북향을 정상 표시한다. COG를 Heading의 대체값으로 사용하지 않는다.

## 4. 자동 검증

`BoatTelemetryFreshnessTest`에서 다음을 검사한다.

- PX4/APM × Boat/Rover/Multirotor/FixedWing/VTOL의 독립 만료·기존 값 보존·복구.
- 정확한 만료 경계, 사용하지 않은 Euler 샘플의 quaternion 수명 연장 방지와 fallback.
- 위치 만료 후 동일 좌표 복구, no-fix/알 수 없는 fix, Home 변경 시 캐시 재사용 방지.
- 다른 component/system·다른 Vehicle 객체의 입력 분리, 세션 초기화.
- 새 패킷이 없어도 실제 QTimer가 만료시키는 동작.
- 만료 안내의 좁은 화면/가로 화면/데스크톱 폭, 복구·null Vehicle.
- 실제 compass/map QML의 만료·복구·기체 종류별 표시 회귀.

```bash
cmake --build build/boat-p3 --config Debug --parallel 6
ctest --test-dir build/boat-p3 -R '^BoatTelemetryFreshnessTest$' --output-on-failure
ctest --test-dir build/boat-p3 -L Unit --output-on-failure --parallel 4
```

## 5. 실행 결과

- macOS 26.7.3 arm64, Qt 6.11.1, Debug, PX4/APM 포함, GStreamer 비활성.
- 빌드: 통과. 사라진 임시 Qt 경로를 `.cache/qt/6.11.1/macos`로 복구했다.
- 전체 Unit: **201개 모두 통과** (`ctest -L Unit`, 약 56초).
- 관련 Integration: **16개 모두 통과** (약 116.7초).
- 합계 **217개 회귀 통과**. 새 테스트는 실제 수신 타이머와 offscreen QML 표시를 포함한다.
- 새 컴포넌트 기본 qmllint, Markdown, CMake, 금지 assert/고정 qWait/QTest ignore,
  공백·충돌 검사 및 변경 C++ 구간 clang-format 22.1.5: 통과.
- 기존 QML 파일에는 상속된 unqualified 경고가 있다. 이를 제외한 타입/속성 검사는 통과했다.
  전체 QML lint 통과로 표기하지 않는다.
- 전체 pre-commit은 npm `EALLOWGIT` 환경 설치 오류로 중단됐다.
  `vehicle-null-check`의 기존 Vehicle 경고 2건은 기준 커밋에도 존재하며 새 경고는 없다.
  전체 lint·CI 통과는 미완료다.

실행 로그는 `build/boat-p3/p4-freshness-build-sources.log`, `p4-unit-sources.log`,
`p4-integration-final.log`, `p4-precommit.log`, `p4-hooks.log`, `p4-cmake-lint.log`,
`p4-qmllint-final.log`에 남겼다. 이 결과는 실제 선박·Android 인수를 대체하지 않는다.

## 6. P4 완료 범위와 남은 인수

이 변경은 P4의 개별 수신 만료와 방향 미확인 표시 구현이다. P4 전체의 실선 인수를 뜻하지 않는다.
사용자 승인 개발 기준의 실측 조정, 원천 데이터 age/valid, 물리 조이스틱·RC·제어권,
선박 장비별 점검·임계값, Android 실제 기기와 장기간 저장 설정 시험은 별도로 남는다.
이번 변경 검증을 위해 사용자 요청으로 종료한 Ubuntu 시뮬레이션을 다시 실행하거나 arm하지 않는다.
