# W13_vibration: 진동 → 모터 상태 분류

덱 S23–S26 사례. 모터 받침에 붙인 MPU6050의 진동을 200 Hz로 읽어 0.64 s window마다 정지·정상 회전·불균형·마찰 부하 4 class로 분류하고 경보·모터 정지를 출력한다.

## 배선

| module | 신호 | NUCLEO 핀 | CubeMX 설정 |
|---|---|---|---|
| 38 MPU6050 | SCL · SDA | PB8 · PB9 | I2C1 Fast Mode 400 kHz, 외부 4.7 kΩ pull-up |
| 42 5 V DC 모터 driver | AIN1(PWM) · AIN2 | PD14 · PF12 | TIM4 CH3 PWM(1 MHz, 주기 1,000 µs) · GPIO 출력 `MOTOR_AIN2` |
| 02 RGB LED | R · G · B | PF13 · PE9 · PF14 | GPIO 출력 `RGB_R`·`RGB_G`·`RGB_B` |
| 09 능동 부저 | 신호 | PE11 | GPIO 출력 `BUZZER` |
| 보드 B1 | 버튼 | PC13 | EXTI13 rising |

모터 전원은 driver의 외부 5 V에서 공급하고 모든 module의 GND를 NUCLEO GND와 연결한다.

## task 구성

| task | 우선순위 | stack(words) | 역할 |
|---|---|---|---|
| ButtonTask | 4 | 256 | B1 ISR Give 수신, 200 ms 재입력 무시 → 모터 단계 명령 |
| ImuTask | 3 | 512 | 5 ms 주기 측정 → 원형 buffer 128 sample → 64 sample마다 window 복사 → `window_queue` |
| ControlTask | 2 | 256 | 경보 정책·모터 PWM·RGB·부저 출력(출력 단일 소유) |
| InferenceTask | 1 | 1024 | feature 12개 → INT8 model → `control_queue` |

## 동작

| 조작·상태 | 출력 |
|---|---|
| B1 | 모터 단계 0 → 1 → 2 → 3 → 0(duty 0·50·75·100%) |
| 회전 중 · 정지 대기 | 녹색 · 청색 |
| 최근 window 4개 중 같은 이상 class 3회 | 적색 + 부저 단속(0.25 s 켬·끔), `app_alarm` 1 |
| 마찰 부하 경보 5 s 지속 | 모터 0단, `app_motor_trip` 1 증가. B1로 다시 시작 |
| 이상 외 판정 3회 연속 | 경보 해제 |
| I2C 오류 10회 연속 | 황색, 모터 정지, 1 s마다 `MpuInit` 재시도 |
| `Model_Init` 실패 | 축별 진동 std 규칙(0.02 g 미만 정지 · 0.10 g 이하 정상 · 초과 이상) → 경보만 출력 |

보드 LED는 RGB와 같은 색을 표시한다(LD1 녹색 · LD2 청색 · LD3 적색).

## 실행 확인

1. Debug 시작 직후: 청색, `app_status` 1, `app_selftest` 8.
2. B1 1회: 녹색, `app_motor_step` 1, `app_motor_duty` 500. 정상 회전에서 `app_class` 1.
3. 받침에 손가락으로 무게를 한쪽에 걸거나 축을 손으로 눌러 진동을 바꾸고 `app_class`·`app_score` 변화를 관찰한다.
4. Expressions: `app_infer_count`는 약 3회/s 증가, `app_period_miss`·`app_queue_full`·`app_ctrl_drop` 0.

host 시뮬레이션 기준값: 불균형 시작 뒤 경보 1.16 s, 마찰 부하 경보 뒤 모터 정지 5.00 s, I2C 고장 감지 47 ms.

## 실패 시험

| 시험 | 기대 결과 |
|---|---|
| 회전 중 MPU6050 SDA 선 분리 | 약 50 ms 안에 황색·모터 정지, `app_imu_fault` 1 · 재연결 1 s 안에 `app_imu_fault` 0, B1로 다시 회전 |
| `model_runner.cc`의 `Model_Init`이 false를 반환하도록 수정 | `app_status` −1, 규칙 판정으로 경보 동작 |

## 재학습(수집 기록)

1. `app_vibration.h`의 `APP_COLLECT`를 1로 바꿔 Build하고 보드에 기록한다.
2. PC 수집기 `../collector/W13_collector.html`로 보드에 연결하고, RESET 뒤 안내 진행(505 s)에 맞춰 기록한다. 정지·정상 회전·불균형·마찰 부하를 모터 1–3단에서 차례로 기록하고, session은 3개 이상 저장한다.
3. Colab notebook `../training/W13_Colab_수집데이터_학습.ipynb`에서 `CASE = "vibration"`으로 설정하고 CSV로 학습한다. 명령행은 `python train_case.py vibration --sessions <CSV 파일…>`이다.
4. 결과 ZIP의 `vibration/board/` 파일 4개를 `Core/Src`(`.cc`)·`Core/Inc`(`.h`)에 복사하고, `APP_COLLECT`를 0으로 되돌려 다시 Build한다. `app_selftest` 8을 확인한다.

절차 전체는 `../수집_학습_절차.md`, 보드 줄·CSV 형식과 window 규칙은 `../수집_자료_형식.md`에 있다.
