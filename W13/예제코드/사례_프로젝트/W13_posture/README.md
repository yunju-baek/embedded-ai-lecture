# W13_posture: 거리·PIR·가속도 → 착석·자세 판정

덱 S37–S40 사례. model A가 거리·PIR feature 7개로 착석 상태(부재·정지·움직임)를 1 s마다 판정하고, 착석일 때만 model B가 목걸이형 가속도 feature 6개로 자세(바른 자세·앞으로 숙임·옆으로 기울임)를 2 s마다 판정한다. 앞으로 숙인 자세가 30 s 이어지면 비프 1회와 황색 LED로 경고한다.

## 배선

| module | 신호 | NUCLEO 핀 | CubeMX 설정 |
|---|---|---|---|
| 36 HC-SR04 | Trig · Echo | PF13 · PA0 | GPIO 출력 `US_TRIG` · TIM2 CH1 input capture(양 edge, DMA1 Stream5) + TIM5 µs 지연 |
| 37 PIR HW-416 | OUT | PF15 | GPIO 입력 `PIR`, No pull |
| 38 MPU6050(목걸이형) | SCL · SDA | PB8 · PB9 | I2C1 Fast Mode 400 kHz, 외부 4.7 kΩ pull-up |
| 02 RGB LED | R · G · B | PE9 · PF12 · PF14 | GPIO 출력 `RGB_R`·`RGB_G`·`RGB_B` |
| 09 능동 부저 | 신호 | PE11 | GPIO 출력 `BUZZER` |
| 보드 B1 | 버튼 | PC13 | EXTI13 rising(선택 기능: 경고 확인) |

HC-SR04와 PIR에는 5 V를 공급한다. HC-SR04 Echo는 분압해 PA0에 연결하고, PIR 출력은 3.3 V 논리라 직결한다. RGB R은 Trigger와 겹치는 PF13 대신 PE9에 둔다. MPU6050은 가슴 앞에 y축 위쪽 · z축 앞쪽 · x축 옆쪽으로 단다.

## task 구성

| task | 우선순위 | stack(words) | 역할 |
|---|---|---|---|
| ImuTask | 4 | 512 | 20 ms 주기 가속도 → `posture_enable`일 때만 2 s window → `posture_queue`(길이 1) |
| DistTask | 3 | 512 | 100 ms 주기 거리·PIR → 6 s window를 1 s마다 → `seat_queue`(길이 1) |
| FusionTask | 2 | 256 | model 번호로 결과 분기 → 2회 연속 확정 → `posture_enable`·LED·부저(단일 소유) |
| SeatInferTask | 1 | 1024 | model A 소유(arena A 2 KB) → `result_queue` |
| PostureInferTask | 1 | 1024 | model B 소유(arena B 2 KB) → `result_queue` |

stack 합은 3,328 words = 13,312 B이므로 `FreeRTOSConfig.h`의 `configTOTAL_HEAP_SIZE`를 24,576 B로 늘렸다. `posture_enable`은 FusionTask만 쓰는 32 bit 전역 변수이고 ImuTask가 읽는다.

## 동작

| 상태 | 출력 |
|---|---|
| 시작 뒤 60 s(PIR 시작 대기) | 청색, 상태 전환 보류 |
| 착석(정지·움직임) 확정 | 녹색, `posture_enable` 1 |
| 앞으로 숙임 확정 뒤 30 s | 비프 1회 + 황색. B1로 확인하면 녹색으로 돌아가고 30 s를 다시 측정 |
| 부재 확정 | `posture_enable` 0 → model B 추론 0회, 부재 60 s 뒤 녹색 소등 |
| 거리 유효 비율 50% 미만 · IMU 실패 | 청색(미확정) |
| model A 초기화 실패 | model B 중지, 착석 = 거리 평균 0.8 m 이하 · PIR HIGH 비율 0.5 이상이면 움직임 |
| model B 초기화 실패 | 각도 규칙: 기울기 약 45° 초과가 3 s(150 sample) 유지되면 그 방향 |

## 실행 확인

1. Debug 시작 뒤 60 s: 청색. `app_status_a`·`app_status_b` 1, `app_selftest_a`·`app_selftest_b` 8.
2. 센서 앞 약 0.5 m에 앉음: 60 s 뒤 녹색, `app_seat` 1 또는 2, `app_valid_ratio` 약 1.
3. 상체를 앞으로 숙여 30 s 유지: 비프 1회·황색, `app_posture` 1.
4. 자리를 떠남: `app_seat` 0, `app_infer_b` 증가 정지, 60 s 뒤 소등.

host 시뮬레이션 기준값: 착석 확정 60.0 s, 앞 숙임 시작(80 s) 뒤 경고 114.0 s, B1(125 s) 뒤 재경고 155.0 s, 이석(170 s) → 움직임 → 부재 확정 176.0 s, 소등 236.0 s.

## 실패 시험

| 시험 | 기대 결과 |
|---|---|
| 착석 중 HC-SR04 Echo 선 분리 | 약 4 s 뒤 `app_seat` 3(미확정)·청색, `posture_enable` 0 |
| 착석 중 MPU6050 SDA 선 분리 | `app_imu_fault` 1, `app_posture` 3·청색, 착석 판정 유지 |

## 재학습(수집 기록)

1. `app_posture.h`의 `APP_COLLECT`를 1로 바꿔 Build하고 보드에 기록한다.
2. PC 수집기 `../collector/W13_collector.html`로 보드에 연결하고, RESET 뒤 안내 진행(445 s)에 맞춰 기록한다. 라벨 A(부재·정지·움직임)와 라벨 B(바른 자세·앞으로 숙임·옆으로 기울임)가 함께 기록된다. 앞으로 숙임과 옆으로 기울임은 각도를 3단계로 바꿔 기록한다. session은 3개 이상 저장하고, 기록 이름에는 개인 식별 정보 대신 조 번호 같은 이름을 쓴다.
3. Colab notebook `../training/W13_Colab_수집데이터_학습.ipynb`에서 `CASE = "posture"`로 설정하고 CSV로 학습한다. model A·B를 차례로 학습한다. 명령행은 `python train_case.py posture_a --sessions <CSV 파일…>`과 `python train_case.py posture_b --sessions <CSV 파일…>`이다.
4. 결과 ZIP의 `posture_a/board/`·`posture_b/board/` 파일 8개를 project에 복사하고, `APP_COLLECT`를 0으로 되돌려 다시 Build한다. `app_selftest_a` 8, `app_selftest_b` 8을 확인한다.

절차 전체는 `../수집_학습_절차.md`, 보드 줄·CSV 형식과 window 규칙은 `../수집_자료_형식.md`에 있다.
