# W13_shock: 충격 → 사건 분류·경보

덱 S27–S30 사례. 보관함 뚜껑의 충격 센서가 사건을 알리면 사건 전 0.3 s·뒤 0.7 s의 가속도 100 sample을 노크·들어 올림·강한 타격·단순 진동으로 분류하고 잠금 상태에서 경보를 출력한다.

## 배선

| module | 신호 | NUCLEO 핀 | CubeMX 설정 |
|---|---|---|---|
| 14 충격 센서 | DO | PF15 | GPIO_EXTI15, Rising/Falling, Pull-up, label `SHOCK` |
| 38 MPU6050 | SCL · SDA | PB8 · PB9 | I2C1 Fast Mode 400 kHz, 외부 4.7 kΩ pull-up |
| 40 서보(MG90S) | 신호 | PD14 | TIM4 CH3 PWM(주기 20 ms, 잠금 1,000 µs · 열림 2,000 µs) |
| 02 RGB LED | R · G · B | PF13 · PF12 · PF14 | GPIO 출력 `RGB_R`·`RGB_G`·`RGB_B` |
| 09 능동 부저 | 신호 | PE11 | GPIO 출력 `BUZZER` |
| 보드 B1 | 버튼 | PC13 | EXTI13 rising |

서보 전원은 외부 5 V에서 공급하고 GND를 NUCLEO와 공통으로 연결한다.

## task 구성

| task | 우선순위 | stack(words) | 역할 |
|---|---|---|---|
| CaptureTask | 4 | 512 | 충격 EXTI 통지 → 0.7 s 대기 → 원형 buffer 최근 100 sample 복사 → `event_queue` |
| ButtonTask | 4 | 256 | B1 → 해제·잠금 전환 명령 |
| ImuTask | 3 | 512 | 10 ms 주기 측정 → 원형 buffer 128 sample(`ring_mutex` 보호) |
| LockTask | 2 | 256 | 잠금 상태·서보·부저·LED 출력(단일 소유) |
| InferenceTask | 1 | 1024 | feature 13개 → INT8 model → `lock_queue` |

충격 ISR은 `HAL_GPIO_EXTI_Callback`에서 핀으로 분기해 `Shock_EXTI_Callback`(덱 설명용 `shock_capture.c`와 같은 코드)을 호출한다. 대기 0.7 s 안의 추가 충격은 사건 1개로 합산하고 `app_merged_events`에 기록한다.

## 동작(잠금 상태 기준)

| 판정 | 출력 |
|---|---|
| 강한 타격 1회 | 경보: 적색 + 부저 5 s, B1까지 적색 유지 |
| 들어 올림 10 s 안 2회 | 경보 |
| 노크 | 짧은 비프 2회 |
| 단순 진동 | `app_vibe_count` 증가 |
| score 0.6 미만 | 미확정: 황색 1 s, `app_unsure_count` 증가 |
| IMU 고장 또는 `Model_Init` 실패 | 충격 횟수 규칙: 5 s 안 3회 → 경보 |

B1은 경보 중이면 경보를 해제하고, 경보가 없으면 잠금(청색, 서보 1,000 µs) ↔ 열림(녹색, 서보 2,000 µs)을 전환한다. 열림 상태의 충격은 판정만 기록한다.

## 실행 확인

1. Debug 시작 직후: 청색(잠금), `app_status` 1, `app_selftest` 8.
2. 뚜껑을 손가락으로 두드림: 약 0.7 s 뒤 `app_infer_count` 증가, `app_class` 0, 비프 2회.
3. 뚜껑을 세게 침: `app_class` 2, 적색·부저 5 s. B1로 해제.
4. B1 1회 더: 녹색·서보 열림.

host 시뮬레이션 기준값: 사건 5개(노크·단순 진동·들어 올림·강한 타격·열림 상태 강한 타격)가 순서대로 분류되고, 경보는 충격 뒤 0.701 s에 시작했다.

## 실패 시험

| 시험 | 기대 결과 |
|---|---|
| MPU6050 SDA 선 분리 뒤 2 s 안 충격 3회 | `app_imu_fault` 1, 추론 0회, 세 번째 충격 0.7 s 뒤 경보 |
| 0.3 s 간격 충격 2회 | `app_merged_events` 1, 추론 1회 |

## 재학습(수집 기록)

1. `app_shock.h`의 `APP_COLLECT`를 1로 바꿔 Build하고 보드에 기록한다.
2. PC 수집기 `../collector/W13_collector.html`로 보드에 연결하고, RESET 뒤 안내 진행(390 s)에 맞춰 노크·들어 올림·강한 타격·단순 진동을 3–4 s 간격으로 반복한다. 충격 통지 시점(`K` 줄)의 라벨이 사건의 class가 된다. session은 3개 이상 저장한다.
3. Colab notebook `../training/W13_Colab_수집데이터_학습.ipynb`에서 `CASE = "shock"`으로 설정하고 CSV로 학습한다. 명령행은 `python train_case.py shock --sessions <CSV 파일…>`이다.
4. 결과 ZIP의 `shock/board/` 파일 4개를 project에 복사하고, `APP_COLLECT`를 0으로 되돌려 다시 Build한다. `app_selftest` 8을 확인한다.

절차 전체는 `../수집_학습_절차.md`, 보드 줄·CSV 형식과 window 규칙은 `../수집_자료_형식.md`에 있다.
