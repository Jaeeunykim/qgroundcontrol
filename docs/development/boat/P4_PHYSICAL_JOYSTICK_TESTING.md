# Boat P4 물리 조이스틱 중립 매핑 검증

- 작성일: 2026-12-01
- 브랜치: `feat/boat-physical-joystick-neutral`
- 기준: `1d330666d` (수신 만료·방향 미확인 표시)
- 범위: QGC 물리 조이스틱 입력의 모드별 정규화. USB 장비·선박 인수는 별도.

## 1. 수정 이유와 입력 경로

PX4 Boat에서 전체 범위 모드는 스틱 중앙을 MANUAL_CONTROL.z 500으로 전송한다.
그러나 중앙 0 모드에서는 음수 추진 미지원 조건에 따라 아래쪽 입력을 0으로 제한한 뒤
z 0으로 전송하는 경로가 있었다. 앞선 가상 조이스틱 보완은 이 물리 입력 경로에 적용되지 않는다.

```text
보정·반전·deadband 적용 축 [-1, +1]
  → Joystick::_adjustThrottle
      → 기존 전체 범위 / 중앙 0 / 음수 추진 설정 적용
      → FirmwarePlugin::adjustJoystickThrottle
          → PX4 Boat + 중앙 0일 때만 중립 0.5 기준으로 변환
  → 기존 Vehicle MANUAL_CONTROL 송신기
      → throttle × 1000 → wire z
```

물리 입력에만 쓰는 펌웨어 hook을 추가한다. 공통 송신기와 가상 입력 hook을 다시 변환하지 않는다.
PX4 Boat의 기존 음수 추진 지원 여부와 사용자 설정은 변경하지 않는다.

## 2. PX4 Boat 동작

| 정규화 전 스틱 | 전체 범위 모드 z | 중앙 0 모드 z |
| --- | --- | --- |
| 아래 끝 -1 | 0 | 500 |
| 아래 절반 -0.5 | 250 | 500 |
| 중앙 0 | 500 | 500 |
| 위 절반 +0.5 | 750 | 750 |
| 위 끝 +1 | 1000 | 1000 |

중앙 0 모드는 기존 음수 추진 제한을 보존하므로 아래쪽 구간이 중립이다.
이 모드에서 후진을 새로 지원하는 변경이 아니다. 양방향 추진 시험에는 전체 범위 모드를 사용한다.
z 해석과 실제 추진 방향은 대상 PX4 버전·파라미터·추진기 구성에 맞춰 별도로 확인해야 한다.

ArduPilot/Generic Boat와 PX4/ArduPilot/Generic의 Rover·Multirotor·FixedWing·VTOL·Sub는
기존 모드별 값을 보존한다. RC override PWM 보정·축 반전·버튼·제어권 처리는 변경하지 않는다.

## 3. 자동 검증

`JoystickTest::_throttleMapping`은 SDL 가상 조이스틱과 실제 펌웨어 플러그인을 사용한다.
작업 스레드에서 사용하는 정규화 함수를 직접 호출해 다음 행렬의 기대값을 비교한다.

- PX4/ArduPilot/Generic × Boat/Rover/Multirotor/FixedWing/VTOL/Sub: 18행.
- 전체 범위/중앙 0 × 음수 추진 설정 꺼짐/켜짐 × 입력 5점: 합계 360개 축 샘플.
- null Vehicle 방어와 기존 보정·deadband·반전·조이스틱 관리자 테스트.
- `BoatNavigationTest`의 공통 송신기 0.5 → z 500 및 가상 입력 회귀.

이 테스트는 실제 USB 입력이나 물리 조이스틱 스레드에서 패킷 수신까지의 종단 시험이 아니다.
송신기 시험과 정규화 시험의 증거를 실제 장비 검증으로 옮겨 적지 않는다.

```bash
cmake --build build/boat-p3 --config Debug --parallel 6
ctest --test-dir build/boat-p3 --output-on-failure \
    -R '^(JoystickTest|JoystickManagerTest|MockJoystickTest|BoatNavigationTest)$'
ctest --test-dir build/boat-p3 -L Unit --output-on-failure --parallel 4
```

## 4. 실행 결과

- macOS 26.7.3 arm64, Qt 6.11.1, Debug, PX4/APM 포함, GStreamer 비활성.
- 최종 빌드 통과. 전체 Unit **201개**, 관련 Integration **16개**, 합계 **217개 통과**.
- 물리 입력 관련 집중 검사 4개도 통과했다. 이 수는 위 회귀 합계와 중복된다.
- 변경 C++ 구간 clang-format 22.1.5, Markdown, 충돌·공백·금지 assert/고정 qWait/ignore 검사를 통과했다.
- 전체 pre-commit은 npm `EALLOWGIT` 환경 설치 오류로 중단됐다.
  null 검사의 PX4 플러그인 경고 5건은 기준 커밋에도 동일하며 새 경고는 없다.
  전체 lint·CI 통과로 기록하지 않는다.

로그는 `build/boat-p3/p4-physical-build-final.log`, `p4-physical-focused.log`,
`p4-physical-unit-final.log`, `p4-physical-integration-final.log`, `p4-physical-format.log`,
`p4-physical-precommit.log`, `p4-physical-hooks.log`, `p4-physical-null-baseline.log`에 남겼다.

## 5. 남은 장비 인수

실제 USB 조이스틱으로 보정·반전·deadband 후 중립·조향·전체 범위 전후진과
중앙 0 모드의 아래쪽 중립을 확인한다. 입력 장치 분리·기체 전환·제어권 변경·통신 단절 시 동작과
PX4 입력 상실 처리는 별도 시나리오로 기록한다. QGC의 z 값, PX4 보고, 실제 추진을 각각 대조한다.
이번 자동 검증을 위해 종료된 Ubuntu 시뮬레이션이나 Mac GUI를 다시 실행하지 않는다.
