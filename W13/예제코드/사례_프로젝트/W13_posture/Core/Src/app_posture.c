/* 거리·PIR·가속도 → 착석·자세 판정: task 5개 + ISR 1개
 * DistTask(3) → seat_queue(길이 1)    → SeatInferTask(1, model A)    ─┐
 * ImuTask(4)  → posture_queue(길이 1) → PostureInferTask(1, model B) ─┴→ result_queue {model 번호, class, score, tick}
 *                                                                         → FusionTask(2) → RGB LED·부저
 * FusionTask가 posture_enable 기록 → ImuTask가 읽고 false면 window 송신 생략(model B 추론 0회)
 * B1 ISR → FusionTask 통지(선택 기능: 경고 확인) */
#include "app_posture.h"
#include "main.h"
#include "queue.h"
#include "sensor_support.h"
#include "feature_posture.h"
#include "model_runner.h"
#include "test_data_a.h"
#include "test_data_b.h"
#include "collect_uart.h"

enum { MODEL_A_ID = 0, MODEL_B_ID = 1 };   /* result_queue 출처 tag */

typedef struct {               /* seat_queue item: 6 s window(244 B) */
    seat_sample_t s[SEAT_WIN];
    TickType_t tick;           /* 마지막 sample 시각 */
} seat_win_t;

typedef struct {               /* posture_queue item: 2 s window(604 B) */
    int16_t w[POSTURE_WIN][3]; /* 가속도 mg: x 옆쪽 · y 위쪽 · z 앞쪽 */
    TickType_t tick;
} posture_win_t;

typedef struct {               /* result_queue item */
    uint8_t model;             /* MODEL_A_ID · MODEL_B_ID */
    uint8_t cls;               /* class 0–2 · CLS_UNKNOWN */
    uint8_t score;             /* 출력 q + 128(0–255), 규칙 판정은 0 */
    TickType_t tick;           /* window 시각 */
} result_t;

static QueueHandle_t seat_queue, posture_queue, result_queue;
static TaskHandle_t fusion_task;

volatile uint32_t posture_enable;   /* 쓰기 FusionTask · 읽기 ImuTask */

/* 관찰 변수: 의미는 app_posture.h */
volatile int32_t app_status_a, app_status_b;
volatile uint32_t app_selftest_a, app_selftest_b, app_class_a = CLS_UNKNOWN, app_class_b = CLS_UNKNOWN;
volatile float app_score_a, app_score_b, app_valid_ratio, app_feature_a[7], app_feature_b[6];
volatile uint32_t app_seat = CLS_UNKNOWN, app_posture = CLS_UNKNOWN;
volatile uint32_t app_infer_a, app_infer_b, app_ticks_a, app_ticks_b, app_dist_mm, app_pir;
volatile uint32_t app_imu_err, app_imu_fault, app_warn, app_warn_count, app_result_drop;
volatile uint32_t g_error;             /* sensor_support.c 오류 계수 */

static void SendResult(uint8_t model, uint8_t cls, uint8_t score, TickType_t tick)
{
    result_t r = {model, cls, score, tick};

    if (xQueueSend(result_queue, &r, 0) != pdPASS) {
        app_result_drop++;
    }
}

static uint32_t Argmax(const int8_t *out, uint32_t n)
{
    uint32_t best = 0;

    for (uint32_t i = 1; i < n; i++) {
        if (out[i] > out[best]) {
            best = i;
        }
    }
    return best;
}

#if APP_COLLECT
/* collect 모드 머리말: 사례 · raw stream(tag, Hz, 열) · model(tag, feature 수, stream, window 길이) */
static const char *const kCollectHeader[] = {
    "#W13,ver=1,case=posture",
    "#stream,D,10,mm,valid,pir",
    "#stream,I,50,ax,ay,az",
    "#model,A,7,D,60",
    "#model,B,6,I,100",
};
#endif

/* ---------------------------------------------------------------- 취득 */

/* 우선순위 3: 100 ms마다 거리·PIR → 6 s window를 1 s마다 덮어쓰기 송신 */
static void DistTask(void *argument)
{
    static seat_sample_t ring[SEAT_WIN];
    static seat_win_t tx;
    uint32_t head = 0, filled = 0, hop = 0, us;
    TickType_t last = xTaskGetTickCount();
#if APP_COLLECT
    uint32_t seq = 0;                  /* 측정 주기 번호 */
#endif

    (void)argument;
    for (;;) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(DIST_PERIOD_MS));
        seat_sample_t s = {0, 0, 0};
        if (UltrasonicRead(&us)) {     /* Trigger PF13 · Echo PA0 capture, 실패 0 */
            s.mm = (uint16_t)(us * 343U / 2000U);   /* 음속 343 m/s, 왕복 ÷ 2 */
            s.valid = 1;
        }
        s.pir = HAL_GPIO_ReadPin(PIR_GPIO_Port, PIR_Pin) == GPIO_PIN_SET;
        app_dist_mm = s.mm;
        app_pir = s.pir;
#if APP_COLLECT
        int32_t v[3] = {s.mm, s.valid, s.pir};
        Collect_Raw('D', seq, v, 3);   /* raw sample 1개: 거리(mm)·유효·PIR */
#endif
        ring[head] = s;
        head = (head + 1) % SEAT_WIN;
        if (filled < SEAT_WIN) {
            filled++;
        }
        if (++hop >= SEAT_HOP && filled >= SEAT_WIN) {
            hop = 0;
            for (uint32_t i = 0; i < SEAT_WIN; i++) {
                tx.s[i] = ring[(head + i) % SEAT_WIN];   /* 오래된 순서 */
            }
            tx.tick = xTaskGetTickCount();
            xQueueOverwrite(seat_queue, &tx);   /* 길이 1: 최신 window만 */
#if APP_COLLECT
            Collect_Window('A', tx.tick, seq);   /* window 표시: id = tick */
#endif
        }
#if APP_COLLECT
        seq++;
#endif
    }
}

/* 우선순위 4: 20 ms마다 가속도 → posture_enable일 때만 2 s window 송신 */
static void ImuTask(void *argument)
{
    static posture_win_t tx;
    int32_t acc[7];                    /* MpuRead 출력: 가속도 3 · 각속도 3 · 온도 */
    uint32_t n = 0, err_run = 0, retry = 0;
    int ready;
    TickType_t last;
#if APP_COLLECT
    uint32_t seq = 0;                  /* 측정 주기 번호 */
#endif

    (void)argument;
    ready = MpuInit();                 /* 50 Hz 출력(MPU_RATE_DIV 19) */
    last = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(IMU_PERIOD_MS));
#if APP_COLLECT
        uint32_t s = seq++;            /* 이번 주기의 seq(측정 실패 주기도 증가) */
#endif
        if (!ready) {                  /* 고장·미연결: 1 s마다 초기화 재시도 */
            app_imu_fault = 1;
            n = 0;
            if (++retry >= IMU_RETRY_MS / IMU_PERIOD_MS) {
                retry = 0;
                ready = MpuInit();
                last = xTaskGetTickCount();
            }
            continue;
        }
        if (!MpuRead(acc)) {           /* I2C 오류: window 폐기 */
            app_imu_err++;
            n = 0;
            if (++err_run >= IMU_FAULT_COUNT) {
                app_imu_fault = 1;     /* 10회 연속 → 고장, 자세 판정 미확정 */
                ready = 0;
            }
            continue;
        }
        err_run = 0;
        app_imu_fault = 0;
#if APP_COLLECT
        int32_t v[3] = {(int16_t)acc[0], (int16_t)acc[1], (int16_t)acc[2]};
        Collect_Raw('I', s, v, 3);     /* raw sample 1개: 착석과 관계없이 송신 */
#endif
        if (!posture_enable) {         /* 부재·미확정: 송신 생략 → model B 추론 0회 */
            n = 0;
            continue;
        }
        tx.w[n][0] = (int16_t)acc[0];
        tx.w[n][1] = (int16_t)acc[1];
        tx.w[n][2] = (int16_t)acc[2];
        if (++n >= POSTURE_WIN) {
            n = 0;
            tx.tick = xTaskGetTickCount();
            xQueueOverwrite(posture_queue, &tx);
#if APP_COLLECT
            Collect_Window('B', tx.tick, s);   /* window 표시: id = tick */
#endif
        }
    }
}

/* ---------------------------------------------------------------- 추론 */

/* model A 실패 시 착석 규칙: 거리 평균 0.8 m 이하 = 착석, PIR HIGH 비율로 정지·움직임 */
static uint8_t SeatRule(const float f[MODEL_A_IN])
{
    if (f[0] > RULE_SEAT_M) {
        return SEAT_ABSENT;
    }
    return (f[5] >= RULE_MOVE_PIR) ? SEAT_MOVING : SEAT_STILL;
}

/* 우선순위 1: model A 소유. 6 s window → feature 7개 → 착석 3 class */
static void SeatInferTask(void *argument)
{
    static seat_win_t rx;
    float f[MODEL_A_IN];
    int8_t q[MODEL_A_IN], out[MODEL_A_OUT];
    int ok;

    (void)argument;
    ok = ModelA_Init();
    if (ok) {
        for (uint32_t k = 0; k < TEST_A_COUNT; k++) {
            if (ModelA_Run(kTestInputA[k], out) && Argmax(out, MODEL_A_OUT) == kTestClassA[k]) {
                app_selftest_a++;
            }
        }
    }
    app_status_a = ok ? 1 : -1;        /* −1: model B 중지 · 착석 = PIR·거리 규칙 */
    for (;;) {
        xQueueReceive(seat_queue, &rx, portMAX_DELAY);
        TickType_t start = xTaskGetTickCount();
        uint8_t cls = CLS_UNKNOWN, score = 0;
        FeatureA_Compute(rx.s, f);
#if APP_COLLECT
        Collect_Feature('A', rx.tick, f, MODEL_A_IN);
#endif
        app_valid_ratio = f[4];
        if (f[4] >= VALID_MIN) {       /* 유효 비율 50% 미만 → 미확정 */
            if (!ok) {
                cls = SeatRule(f);
            } else {
                FeatureA_Quantize(f, q);
                if (ModelA_Run(q, out)) {
                    cls = (uint8_t)Argmax(out, MODEL_A_OUT);
                    score = (uint8_t)(out[cls] + 128);
                    app_infer_a++;
                }
            }
        }
        app_class_a = cls;
        app_score_a = (float)score / 256.0f;
        for (int i = 0; i < MODEL_A_IN; i++) {
            app_feature_a[i] = f[i];
        }
        app_ticks_a = xTaskGetTickCount() - start;
        SendResult(MODEL_A_ID, cls, score, rx.tick);
    }
}

/* model B 실패 시 각도 규칙: 옆 기울기 |x| > √(y²+z²), 앞 기울기 z > y(약 45°)가
 * 같은 방향으로 150 sample(3 s) 연속이면 그 방향. window가 이어지면 연속 수도 이어 센다 */
static uint8_t AngleRule(const int16_t w[POSTURE_WIN][3], uint8_t *kind, uint32_t *run)
{
    for (uint32_t k = 0; k < POSTURE_WIN; k++) {
        int32_t x = w[k][0], y = w[k][1], z = w[k][2];
        uint8_t now = POSE_UPRIGHT;
        if (x * x > y * y + z * z) {
            now = POSE_SIDE;
        } else if (z > y && z > 0) {
            now = POSE_FORWARD;
        }
        if (now == POSE_UPRIGHT) {
            *run = 0;
        } else if (now == *kind) {
            (*run)++;
        } else {
            *kind = now;
            *run = 1;
        }
    }
    return (*run >= RULE_TILT_SAMPLES) ? *kind : POSE_UPRIGHT;
}

/* 우선순위 1: model B 소유. 2 s window → feature 6개 → 자세 3 class */
static void PostureInferTask(void *argument)
{
    static posture_win_t rx;
    float f[MODEL_B_IN];
    int8_t q[MODEL_B_IN], out[MODEL_B_OUT];
    uint8_t tilt_kind = POSE_UPRIGHT;
    uint32_t tilt_run = 0;
    TickType_t prev = 0;
    int ok;

    (void)argument;
    ok = ModelB_Init();
    if (ok) {
        for (uint32_t k = 0; k < TEST_B_COUNT; k++) {
            if (ModelB_Run(kTestInputB[k], out) && Argmax(out, MODEL_B_OUT) == kTestClassB[k]) {
                app_selftest_b++;
            }
        }
    }
    app_status_b = ok ? 1 : -1;        /* −1: 각도 규칙, model A는 계속 */
    for (;;) {
        xQueueReceive(posture_queue, &rx, portMAX_DELAY);
        TickType_t start = xTaskGetTickCount();
        uint8_t cls = CLS_UNKNOWN, score = 0;
        FeatureB_Compute(rx.w, f);
#if APP_COLLECT
        Collect_Feature('B', rx.tick, f, MODEL_B_IN);
#endif
        if (!ok) {
            if (rx.tick - prev > pdMS_TO_TICKS(IMU_PERIOD_MS * POSTURE_WIN + 100)) {
                tilt_run = 0;          /* 앞 window와 끊김: 연속 수 초기화 */
            }
            cls = AngleRule(rx.w, &tilt_kind, &tilt_run);
        } else {
            FeatureB_Quantize(f, q);
            if (ModelB_Run(q, out)) {
                cls = (uint8_t)Argmax(out, MODEL_B_OUT);
                score = (uint8_t)(out[cls] + 128);
                app_infer_b++;
            }
        }
        prev = rx.tick;
        app_class_b = cls;
        app_score_b = (float)score / 256.0f;
        for (int i = 0; i < MODEL_B_IN; i++) {
            app_feature_b[i] = f[i];
        }
        app_ticks_b = xTaskGetTickCount() - start;
        SendResult(MODEL_B_ID, cls, score, rx.tick);
    }
}

/* ---------------------------------------------------------------- 결합·출력 */

static void Rgb(int r, int g, int b)
{
    HAL_GPIO_WritePin(RGB_R_GPIO_Port, RGB_R_Pin, r ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RGB_G_GPIO_Port, RGB_G_Pin, g ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RGB_B_GPIO_Port, RGB_B_Pin, b ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, r ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD1_GPIO_Port, LD1_Pin, g ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, b ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/* 같은 결과 2회 연속이면 1(상태 전환) */
static int Confirm(uint8_t cls, uint8_t *pend, uint32_t *run)
{
    *run = (cls == *pend) ? *run + 1 : 1;
    *pend = cls;
    return *run >= CONFIRM_COUNT;
}

/* 우선순위 2: model 번호로 분기 → 착석·자세 상태 전환 → posture_enable · LED · 부저 */
static void FusionTask(void *argument)
{
    result_t r;
    uint8_t seat = CLS_UNKNOWN, pose = CLS_UNKNOWN, pend_a = CLS_UNKNOWN, pend_b = CLS_UNKNOWN;
    uint32_t run_a = 0, run_b = 0;
    int green = 0;
    TickType_t t0 = xTaskGetTickCount(), absent_since = 0, forward_since = 0;
    TickType_t beep_until = 0, last_button = 0;

    (void)argument;
    for (;;) {
        int got = xQueueReceive(result_queue, &r, pdMS_TO_TICKS(FUSION_TICK_MS)) == pdPASS;
        TickType_t now = xTaskGetTickCount();
        int warming = (now - t0) < pdMS_TO_TICKS(PIR_WARMUP_MS);
        if (got && r.model == MODEL_A_ID) {
            if (Confirm(r.cls, &pend_a, &run_a) && r.cls != seat && !warming) {
                seat = r.cls;
                if (seat == SEAT_ABSENT) {
                    absent_since = now;
                } else if (seat != CLS_UNKNOWN) {
                    green = 1;         /* 착석 표시 */
                }
            }
        } else if (got && r.model == MODEL_B_ID && posture_enable) {
            if (Confirm(r.cls, &pend_b, &run_b) && r.cls != pose) {
                pose = r.cls;
                forward_since = now;   /* 앞 숙임 시작 시각 */
            }
        }
        int seated = (seat == SEAT_STILL || seat == SEAT_MOVING);
        posture_enable = seated && app_status_a == 1;   /* model A 실패 → model B 중지 */
        if (!posture_enable || app_imu_fault) {
            pose = CLS_UNKNOWN;        /* 부재·IMU 실패: 자세 미확정 */
            pend_b = CLS_UNKNOWN;
            run_b = 0;
        }
        if (seat == SEAT_ABSENT && now - absent_since >= pdMS_TO_TICKS(ABSENT_OFF_MS)) {
            green = 0;                 /* 부재 60 s → 녹색 소등 */
        }
        if (ulTaskNotifyTake(pdTRUE, 0) > 0 &&
            now - last_button >= pdMS_TO_TICKS(BUTTON_IGNORE_MS)) {
            last_button = now;
            if (app_warn) {
                app_warn = 0;          /* B1 확인: 경고 해제, 30 s 다시 측정 */
                forward_since = now;
            }
        }
        if (pose == POSE_FORWARD) {
            if (!app_warn && now - forward_since >= pdMS_TO_TICKS(FORWARD_WARN_MS)) {
                app_warn = 1;          /* 앞 숙임 30 s → 비프 1회 · 황색 */
                app_warn_count++;
                beep_until = now + pdMS_TO_TICKS(BEEP_MS);
            }
        } else {
            app_warn = 0;
        }
        app_seat = seat;
        app_posture = pose;
        HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin,
                          ((int32_t)(beep_until - now) > 0) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        int unsure = warming || seat == CLS_UNKNOWN || (seated && app_imu_fault);
        if (app_warn) {
            Rgb(1, 1, 0);              /* 황색: 앞 숙임 경고 */
        } else if (unsure) {
            Rgb(0, 0, 1);              /* 청색: 미확정 · PIR 시작 대기 */
        } else {
            Rgb(0, green, 0);          /* 녹색: 착석 표시, 부재 60 s 뒤 소등 */
        }
    }
}

/* ---------------------------------------------------------------- 사건 */

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    BaseType_t woken = pdFALSE;

    if (GPIO_Pin != APP_BUTTON_Pin || fusion_task == NULL) {
        return;
    }
    vTaskNotifyGiveFromISR(fusion_task, &woken);   /* 선택 기능: 경고 확인 */
    portYIELD_FROM_ISR(woken);
}

void App_CreateTasks(void)
{
    SupportInit();
#if APP_COLLECT
    Collect_Init(kCollectHeader, sizeof(kCollectHeader) / sizeof(kCollectHeader[0]));
#endif
    seat_queue = xQueueCreate(1, sizeof(seat_win_t));       /* 길이 1: 덮어쓰기 */
    posture_queue = xQueueCreate(1, sizeof(posture_win_t));
    result_queue = xQueueCreate(RESULT_QUEUE_LEN, sizeof(result_t));
    xTaskCreate(ImuTask, "imu", IMU_STACK, NULL, IMU_PRIO, NULL);
    xTaskCreate(DistTask, "dist", DIST_STACK, NULL, DIST_PRIO, NULL);
    xTaskCreate(FusionTask, "fusion", FUSION_STACK, NULL, FUSION_PRIO, &fusion_task);
    xTaskCreate(SeatInferTask, "seat", SEAT_STACK, NULL, SEAT_PRIO, NULL);
    xTaskCreate(PostureInferTask, "posture", POSTURE_STACK, NULL, POSTURE_PRIO, NULL);
}
