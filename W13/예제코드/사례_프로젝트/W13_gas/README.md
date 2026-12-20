# W13_gas: 가스·불꽃·온도 → 위험 단계 경보

덱 S33–S36 사례. MQ-2·불꽃·서미스터 module의 값으로 위험 단계(0 정상 · 1 주의 · 2 경보)를 판정한다. 규칙 경로(DO 3 s 연속 → 경보)와 model 경로(30 s 패턴 → 주의)를 병렬로 두고, 출력 단계는 max(규칙, model)이다.

## 배선

| module | 신호 | NUCLEO 핀 | CubeMX 설정 |
|---|---|---|---|
| 35 MQ-2 | AO · DO | PA3 · PF15 | ADC1 IN3 · GPIO 입력 `MQ2_DO` |
| 26 불꽃 센서 | AO · DO | PC0 · PE13 | ADC1 IN10 · GPIO 입력 `FLAME_DO` |
| 28 서미스터(KY-013) | S | PC3 | ADC1 IN13 |
| 43 1채널 릴레이(환기 팬 모형) | IN | PE9 | GPIO 출력 `RELAY` |
| 02 RGB LED | R · G · B | PF13 · PF12 · PF14 | GPIO 출력 `RGB_R`·`RGB_G`·`RGB_B` |
| 09 능동 부저 | 신호 | PE11 | GPIO 출력 `BUZZER` |
| 보드 B1 | 버튼 | PC13 | EXTI13 rising |

ADC 3채널은 W10 ReadChannel 방식(채널 설정 → 변환 → 값 → 정지)으로 차례로 읽는다. module AO가 3.3 V를 넘는 기판은 분압 뒤 연결한다. DO 감지 극성은 `app_gas.h`의 `DO_ACTIVE`(기본 LOW)로 정하고 기판 LED로 확인한 뒤 맞춘다.

## task 구성

| task | 우선순위 | stack(words) | 역할 |
|---|---|---|---|
| RuleTask | 4 | 256 | `rule_queue`(길이 1, 덮어쓰기)를 300 ms timeout으로 수신 → DO 3 s 연속 → 경보 |
| ButtonTask | 4 | 256 | B1 → 해제 확인 |
| SampleTask | 3 | 512 | 100 ms 주기 ADC 3채널·DO 2개 → 최신 DO 덮어쓰기 + 1 s 집계 → `agg_queue` |
| AlarmTask | 2 | 256 | 출처 tag 분기 → max(규칙, model, 경보 유지) → 릴레이·부저·LED(단일 소유) |
| InferenceTask | 1 | 1024 | 1 s 집계 30개 window → feature 12개 → 지속 이상 score 0.8 이상 3회 → 주의 |

## 단계와 출력

| 단계 | 조건 | 출력 |
|---|---|---|
| 2 경보 | 가스 또는 불꽃 DO 3 s 연속 | 적색 · 릴레이 켬 · 부저 단속(0.5 s), 해제까지 유지 |
| 1 주의 | model 지속 이상 3회 연속, 또는 측정 정지(`rule_queue` 300 ms 무수신) | 황색 · 릴레이 켬 · 진입 시 짧은 비프 |
| 0 정상 | — | 녹색(model 동작) · 청색(규칙 전용) |

경보는 DO 정상이 10 s 이어진 뒤 B1로 해제한다. 조건을 채우기 전에 누른 B1은 `app_release_reject`에 기록한다.

model 경로는 다음 대체 조건 중 1개가 성립하면 규칙 전용(청색)으로 바뀐다.

1. `Model_Init` 실패
2. 집계 나이 3 s 초과
3. 시작 뒤 120 s(MQ-2 예열 설계 값) 또는 30 s 안에 무효 ADC 집계 발생
4. 정규화 feature 절댓값 4 초과. 검사 대상은 연속값 feature 9개(기준선 편차·기울기·max−min)이고, 0–1 범위의 감지 비율 feature 3개는 제외한다.

## 실행 확인

1. Debug 시작 뒤 120 s 동안: 청색, `app_model_valid` 0. 이후 녹색, `app_model_valid` 1.
2. `app_selftest` 8, `app_raw[0..2]`에 ADC 값, `app_do[0..1]`에 DO 감지.
3. IR 발광 module로 불꽃 센서 DO를 3 s 이상 켬: 적색·릴레이. DO 정상 10 s 뒤 B1로 해제.

host 시뮬레이션 기준값(330 s 시나리오): 예열 뒤 120.0 s에 model 사용, 140 s 일시 교란에서 단계 0 유지, DO 문턱 아래 MQ-2 지속 상승 시작 뒤 16 s에 주의(지속 90 s 중 주의 54 s), 불꽃 DO 시작 뒤 3.002 s에 경보, DO 정상 3 s 시점 B1 거절 · 12 s 시점 B1 수락.

## 실패 시험

| 시험 | 기대 결과 |
|---|---|
| `SampleTask` 반복문 첫 줄에 `vTaskDelay(pdMS_TO_TICKS(1000));`를 임시로 추가 | 측정이 1 s마다 멈춰 `app_rule_stall` 증가, 주의 단계(황색) |
| `Model_Init`이 false를 반환하도록 수정 | `app_status` −1, 청색, 규칙 경보 동작 |

## 재학습(수집 기록)

1. `app_gas.h`의 `APP_COLLECT`를 1로 바꿔 Build하고 보드에 기록한다.
2. PC 수집기 `../collector/W13_collector.html`로 보드에 연결하고, RESET 뒤 안내 진행(950 s)에 맞춰 기록한다. 안내 진행은 예열 150 s, 정상, 일시 교란 4회(손 소독제 증기 2 s·IR 리모컨 2 s·IR 리모컨 6 s·서미스터 3 s), 지속 이상 2종(소독제·서미스터 각 80 s) 순서다. IR 리모컨 6 s 단계는 규칙 경로 경보까지 함께 기록하는 단계이며, 경보는 다음 회복 단계에서 B1로 해제한다. 학습 window는 시작 120 s 뒤부터 쓰고, class는 window 끝 시점의 라벨이다. session은 3개 이상 저장한다.
3. Colab notebook `../training/W13_Colab_수집데이터_학습.ipynb`에서 `CASE = "gas"`로 설정하고 CSV로 학습한다. 명령행은 `python train_case.py gas --sessions <CSV 파일…>`이다.
4. 결과 ZIP의 `gas/board/` 파일 4개를 project에 복사하고, `APP_COLLECT`를 0으로 되돌려 다시 Build한다. `app_selftest` 8을 확인한다.

절차 전체는 `../수집_학습_절차.md`, 보드 줄·CSV 형식과 window 규칙은 `../수집_자료_형식.md`에 있다.
