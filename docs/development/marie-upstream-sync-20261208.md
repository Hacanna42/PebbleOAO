# 업스트림 동기화 2026-12-08 (ver018 큐피드)

## 기준

- 업스트림: `coredevices/PebbleOS` `main`의 `6d0f7ad89` (2026-12-07). 공식 태그 기준은 `v4.48.1`입니다.
- 뒤처져 있던 커밋 337개를 `git merge`로 합쳤고, 충돌 31개와 포크 호환성 항목을 정리했습니다.
- 서브모듈 `third_party/moddable/moddable` (`f088f35c8`), `third_party/nonfree/pebbleos-nonfree` (`9361ea8bc`), `third_party/fatfs/fatfs` (`5832ba805`)를 업스트림 기준에 맞췄습니다. `third_party/resources/iconography`는 포크 전용 한국 앱 아이콘 커밋을 유지했습니다.

## 주요 충돌 및 호환성 해결

- **서비스 헤더 이동**: 업스트림이 `include/pbl/services/*`를 `pebble/include/pebble/services/*`로 옮겼습니다. 포크 전용 헤더 4개(`battery_charge_limit.h`, `hourly_chime.h`, `work_mode.h`, `key_sounds.h`)와 모든 `#include` 경로를 새 위치에 맞췄습니다.
- **심박 PPG 프론트엔드 전환 (`CONFIG_HRM` → `CONFIG_SERVICE_HRM`)**:
  - `activity.c`, `activity.h`, `workout_service.c`, `workout/active.c`, `activity_algorithm_kraepelin.c`의 `CONFIG_HRM`을 `CONFIG_SERVICE_HRM`으로 일괄 변경해 SpO2 경로를 유지했습니다.
  - `hrm_manager.c`와 `test_hrm_manager.c`의 `hrm_is_enabled(HRM)`을 `hrm_ppg_is_running()`으로 맞췄습니다.
  - `activity.c`의 SpO2 시작 조건에 업스트림 정지 상태 체크(`prv_spo2_wearer_is_still()`)를 반영했습니다.
  - `workout_service.c`의 새 운동 재구독 경로에서 `prv_hrm_features()`를 쓰도록 맞춰 SpO2 측정 중 일시정지가 유지되게 했습니다.
- **타임존·드라이버·SDK 0.1.19**:
  - `hourly_chime.c`에 `<pbl/kernel/timezone.h>`를 추가했고, `clock/service.c`는 `pbl_tz_utc_to_local()`을 사용하도록 맞췄습니다.
  - `drivers/power/charger/sim.c` 이동에 맞춰 `test_qemu_charge_connection` 경로를 갱신했습니다.
  - `tools/marie_env.sh`가 SDK 0.1.19의 `env.sh`(`arm-pebbleos-eabi`)를 로드하도록 수정했습니다.

## 포크 코드 단순화 및 AI 린팅 가드레일

- `pebble/services/battery/battery_charge_limit.c`: 흩어진 bool 3개 조합을 단일 FSM(`ChargeLimitState`)으로 통합.
- `pebble/services/speaker/key_sounds.c`: 매직 넘버 `-1` 및 플래그 조합을 Tagged Union(`KeySoundReq`)으로 교체.
- `pebble/services/clock/hourly_chime.c`: 설정 I/O·차단 조건을 헬퍼로 분리해 단순화.
- `tools/font/pbf.py`: 중복된 PBF 읽기/쓰기를 공통 typed 모듈로 통합하고 `tools/marie_release.py`와 함께 `mypy --strict` + `Literal` discriminated union 적용.
- `tools/marie_ruff.toml`, `tools/marie_lint.sh`: 포크 전용 엄격 린팅(복잡도·분기 수 제한, `mypy --strict`, C `-Wswitch-enum` 검사) 추가.

## 검증

- `pbl test`: 480 / 480 통과
- `pbl configure --board obelix@pvt -DCONFIG_RELEASE=y && pbl build`: 성공 (FLASH 72.56%, RAM 36.58%, Resources 92.15%)
- `bash tools/marie_lint.sh`: `ruff`, `mypy --strict`, `test_marie_release.py` 전부 0에러
