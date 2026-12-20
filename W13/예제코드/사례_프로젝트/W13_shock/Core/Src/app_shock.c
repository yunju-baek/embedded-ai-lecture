/* 충격 → 사건 분류·경보: task 5개 + ISR 2개
 * 충격 ISR → 통지 → CaptureTask(4) → event_queue(600 B) → InferenceTask(1) → lock_queue → LockTask(2)
 * ImuTask(3) → 원형 buffer(ring_mutex) ← CaptureTask 구간 복사
 * B1 ISR → button_sem → ButtonTask(4) → lock_queue {BUTTON}
 * 결과 확인: RGB LED·부저·서보 + 보드 LD1(녹)·LD2(청)·LD3(적) + Expressions */
#include "app_shock.h"
#include "main.h"
#include "queue.h"
#include "semphr.h"
#include "sensor_support.h"
#include "feature_shock.h"
#include "model_runner.h"
#include "test_data.h"
#include "collect_uart.h"

enum { SRC_INFER = 0, SRC_BUTTON = 1, SRC_SHOCK = 2 };   /* lock_queue 출처 tag */

typedef struct {               /* lock_queue item 4 B */
    uint8_t src;               /* 출처: INFER · BUTTON · SHOCK(횟수 규칙) */
    uint8_t cls;               /* INFER: class */
    uint8_t score;             /* INFER: 판정 class 출력 q + 128(0–255) */
    uint8_t pad;
} lock_msg_t;

TaskHandle_t capture_task;             /* 통지 수신 task */
SemaphoreHandle_t ring_mutex;          /* 원형 buffer 보호 */
QueueHandle_t event_queue;             /* 길이 2, item 600 B */
static SemaphoreHandle_t button_sem;   /* B1 ISR Give → ButtonTask */
static QueueHandle_t lock_queue;       /* Inference·Button·Capture → LockTask */
static int16_t ring[RING_LEN][3];      /* 원형 buffer 128 sample(768 B, .bss) */
static uint32_t ring_head;             /* 다음 기록 칸, ring_mutex로 보호 */
#if APP_COLLECT
static volatile uint32_t ring_seq;     /* 원형 buffer 최신 sample의 seq, ring_mutex로 보호 */
#endif
static int16_t event_rx[EVENT_LEN][3]; /* InferenceTask 수신 구간 */

/* 관찰 변수: 의미는 app_shock.h */
volatile int32_t app_status;
volatile float app_score, app_feature[13];
volatile uint32_t app_selftest, app_class, app_infer_count, app_infer_ticks;
volatile uint32_t app_merged_events, app_drop_events, app_imu_err, app_imu_fault;
volatile uint32_t app_locked, app_alarm, app_alarm_count;
volatile uint32_t app_knock_count, app_vibe_count, app_unsure_count, app_lock_drop;
volatile uint32_t g_error;             /* sensor_support.c 오류 계수 */

static void SendLock(uint8_t src, uint8_t cls, uint8_t score)
{
    lock_msg_t m = {src, cls, score, 0};

    if (xQueueSend(lock_queue, &m, 0) != pdPASS) {
        app_lock_drop++;
    }
}

#if APP_COLLECT
/* collect 모드 머리말: 사례 · raw stream(tag, Hz, 열) · model(tag, feature 수, stream, window 길이) */
static const char *const kCollectHeader[] = {
    "#W13,ver=1,case=shock",
    "#stream,R,100,ax,ay,az",
    "#model,S,13,R,100",
};
#endif

/* ---------------------------------------------------------------- 취득 */

/* 우선순위 3: 10 ms마다 가속도 3축 → 원형 buffer(mutex 안 기록) */
static void ImuTask(void *argument)
{
    TickType_t last;
    int32_t acc[7];                    /* MpuRead 출력: 가속도 3 · 각속도 3 · 온도 */
    uint32_t err_run = 0, retry = 0;
    int ready;
#if APP_COLLECT
    uint32_t seq = 0;                  /* 측정 주기 번호 */
#endif

    (void)argument;
    ready = MpuInit();                 /* 100 Hz 출력 */
    last = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(IMU_PERIOD_MS));
#if APP_COLLECT
        uint32_t s = seq++;            /* 이번 주기의 seq(측정 실패 주기도 증가) */
#endif
        if (!ready) {                  /* 고장·미연결: 1 s마다 초기화 재시도 */
            app_imu_fault = 1;
            if (++retry >= IMU_RETRY_MS / IMU_PERIOD_MS) {
                retry = 0;
                ready = MpuInit();
                last = xTaskGetTickCount();
            }
            continue;
        }
        if (!MpuRead(acc)) {
            app_imu_err++;
            if (++err_run >= IMU_FAULT_COUNT) {
                app_imu_fault = 1;     /* → 충격 횟수 규칙 경로 */
                ready = 0;
            }
            continue;
        }
        err_run = 0;
        app_imu_fault = 0;
        xSemaphoreTake(ring_mutex, portMAX_DELAY);
        ring[ring_head][0] = (int16_t)acc[0];   /* mg */
        ring[ring_head][1] = (int16_t)acc[1];
        ring[ring_head][2] = (int16_t)acc[2];
        ring_head = (ring_head + 1) % RING_LEN;
#if APP_COLLECT
        ring_seq = s;
#endif
        xSemaphoreGive(ring_mutex);
#if APP_COLLECT
        int32_t v[3] = {(int16_t)acc[0], (int16_t)acc[1], (int16_t)acc[2]};
        Collect_Raw('R', s, v, 3);     /* raw sample 1개 */
#endif
    }
}

/* 원형 buffer 최근 100 sample → 시간 순서 복사(호출 측이 ring_mutex 보유) */
void Ring_CopyLast(int16_t w[EVENT_LEN][3])
{
    for (uint32_t i = 0; i < EVENT_LEN; i++) {
        uint32_t k = (ring_head + RING_LEN - EVENT_LEN + i) % RING_LEN;
        w[i][0] = ring[k][0];
        w[i][1] = ring[k][1];
        w[i][2] = ring[k][2];
    }
}

/* ---------------------------------------------------------------- 사건 */

/* ISR 측: 충격 EXTI 입력 시 호출. 통지 1회 후 즉시 종료 */
void Shock_EXTI_Callback(void)
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(capture_task, &woken);
    portYIELD_FROM_ISR(woken);     /* pdTRUE → CaptureTask로 전환 */
}

/* 우선순위 4: 사건 통지 → 사건 뒤 70 sample 대기 → 복사 → 송신 */
static void CaptureTask(void *argument)
{
    static int16_t win[EVENT_LEN][3];  /* 사건 전 30 + 뒤 70 sample */
#if APP_COLLECT
    uint32_t ev_id = 0, end_seq;       /* 사건 송신 순번 · window 마지막 seq */
#endif
    (void)argument;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);   /* 사건 대기 */
#if APP_COLLECT
        Collect_Event(ring_seq);       /* 충격 통지 시점의 seq */
#endif
        vTaskDelay(pdMS_TO_TICKS(CAPTURE_WAIT_MS));   /* 70 sample × 10 ms */
        /* 대기 중 누적된 추가 통지 수 → 사건 병합 계수 */
        app_merged_events += ulTaskNotifyTake(pdTRUE, 0);
        if (app_imu_fault) {
            SendLock(SRC_SHOCK, 0, 0); /* IMU 실패: 충격 횟수 규칙 경로 */
            continue;
        }
        xSemaphoreTake(ring_mutex, portMAX_DELAY);
        Ring_CopyLast(win);        /* 원형 buffer 최근 100 sample */
#if APP_COLLECT
        end_seq = ring_seq;
#endif
        xSemaphoreGive(ring_mutex);
        if (xQueueSend(event_queue, win, 0) != pdPASS) {
            app_drop_events++;     /* queue 포화: 이번 사건 폐기 */
        } else {
#if APP_COLLECT
            Collect_Window('S', ++ev_id, end_seq);   /* window 표시: 마지막 sample = end_seq */
#endif
        }
    }
}

/* ISR 측: EXTI line 10–15 공유 handler → GPIO_Pin으로 통지 대상 선택 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    BaseType_t woken = pdFALSE;

    if (GPIO_Pin == SHOCK_Pin && capture_task != NULL) {
        Shock_EXTI_Callback();     /* line 15: 충격 → CaptureTask 통지 */
    } else if (GPIO_Pin == APP_BUTTON_Pin && button_sem != NULL) {
        xSemaphoreGiveFromISR(button_sem, &woken);   /* line 13: B1 */
        portYIELD_FROM_ISR(woken);
    }
}

/* 우선순위 4: Give 수신 → 200 ms 이내 재입력 무시 → 해제 명령 */
static void ButtonTask(void *argument)
{
    TickType_t last = 0;

    (void)argument;
    for (;;) {
        xSemaphoreTake(button_sem, portMAX_DELAY);
        TickType_t now = xTaskGetTickCount();
        if (now - last < pdMS_TO_TICKS(BUTTON_IGNORE_MS)) {
            continue;
        }
        last = now;
        SendLock(SRC_BUTTON, 0, 0);
    }
}

/* ---------------------------------------------------------------- 추론 */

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

static void SelfTest(void)
{
    int8_t out[MODEL_OUT];

    for (uint32_t k = 0; k < TEST_COUNT; k++) {
        if (Model_Run(kTestInput[k], out) && Argmax(out, MODEL_OUT) == kTestClass[k]) {
            app_selftest++;
        }
    }
}

/* 우선순위 1: 사건 구간 수신 → feature 13 → Model_Run → lock_queue 송신 */
static void InferenceTask(void *argument)
{
    float f[MODEL_IN];
    int8_t q[MODEL_IN], out[MODEL_OUT];
    int model_ok;
#if APP_COLLECT
    uint32_t rx_id = 0;                /* 사건 수신 순번 = 송신 순번(FIFO) */
#endif

    (void)argument;
    model_ok = Model_Init();
    app_status = model_ok ? 1 : -1;    /* −1: 사건마다 충격 횟수 규칙 */
    if (model_ok) {
        SelfTest();
    }
    for (;;) {
        xQueueReceive(event_queue, event_rx, portMAX_DELAY);
        TickType_t start = xTaskGetTickCount();
        Feature_Compute(event_rx, f);
#if APP_COLLECT
        Collect_Feature('S', ++rx_id, f, MODEL_IN);
#endif
        if (model_ok) {
            Feature_Quantize(f, q);
            if (!Model_Run(q, out)) {
                model_ok = 0;
                app_status = -2;
            }
        }
        if (!model_ok) {
            SendLock(SRC_SHOCK, 0, 0); /* model 없이 충격 횟수 규칙 */
            continue;
        }
        uint32_t cls = Argmax(out, MODEL_OUT);
        uint8_t score = (uint8_t)(out[cls] + 128);
        app_infer_ticks = xTaskGetTickCount() - start;
        app_infer_count++;
        app_class = cls;
        app_score = (float)score / 256.0f;
        for (int i = 0; i < MODEL_IN; i++) {
            app_feature[i] = f[i];
        }
        SendLock(SRC_INFER, (uint8_t)cls, score);
    }
}

/* ---------------------------------------------------------------- 출력 */

static void Rgb(int r, int g, int b)
{
    HAL_GPIO_WritePin(RGB_R_GPIO_Port, RGB_R_Pin, r ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RGB_G_GPIO_Port, RGB_G_Pin, g ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RGB_B_GPIO_Port, RGB_B_Pin, b ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, r ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD1_GPIO_Port, LD1_Pin, g ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, b ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void Buzzer(int on)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/* 최근 n회 시각 기록 → n번째 이전 사건이 window 안이면 true */
static int CountWithin(TickType_t *times, uint32_t n, uint32_t *pos,
                       uint32_t *count, TickType_t now, uint32_t window_ms)
{
    times[*pos] = now;
    *pos = (*pos + 1) % n;
    if (*count < n) {
        (*count)++;
    }
    return *count >= n && (now - times[*pos]) <= pdMS_TO_TICKS(window_ms);
}

/* 우선순위 2: 판정·명령 수신 → 잠금 상태 기계 → 서보·부저·RGB 출력(단일 소유) */
static void LockTask(void *argument)
{
    lock_msg_t m;
    TickType_t buzz_until = 0, knock_at = 0, unsure_until = 0;
    TickType_t lift_t[LIFT_COUNT] = {0}, shock_t[RULE_SHOCKS] = {0};
    uint32_t lift_pos = 0, lift_n = 0, shock_pos = 0, shock_n = 0;
    int knock = 0;

    (void)argument;
    app_locked = 1;
    Pwm(SERVO_PERIOD_US, SERVO_LOCK_US);   /* 시작 = 잠금 위치 */
    for (;;) {
        int start_alarm = 0;
        TickType_t now;

        if (xQueueReceive(lock_queue, &m, pdMS_TO_TICKS(LOCK_TICK_MS)) == pdPASS) {
            now = xTaskGetTickCount();
            if (m.src == SRC_BUTTON) {
                if (app_alarm) {
                    app_alarm = 0;     /* B1: 경보 해제(잠금 유지) */
                    buzz_until = now;
                } else {
                    app_locked ^= 1U;  /* B1: 잠금 ↔ 열림 */
                    Pwm(SERVO_PERIOD_US, app_locked ? SERVO_LOCK_US : SERVO_OPEN_US);
                    lift_n = shock_n = 0;
                }
            } else if (app_locked && m.src == SRC_SHOCK) {
                start_alarm = CountWithin(shock_t, RULE_SHOCKS, &shock_pos, &shock_n,
                                          now, RULE_WINDOW_MS);   /* 5 s 안 3회 */
            } else if (app_locked && m.score < SCORE_MIN_Q) {
                app_unsure_count++;    /* score 0.6 미만: 미확정 기록 · 황색 */
                unsure_until = now + pdMS_TO_TICKS(UNSURE_LED_MS);
            } else if (app_locked) {
                switch (m.cls) {
                case CLS_STRIKE:
                    start_alarm = 1;   /* 강한 타격 1회 */
                    break;
                case CLS_LIFT:
                    start_alarm = CountWithin(lift_t, LIFT_COUNT, &lift_pos, &lift_n,
                                              now, LIFT_WINDOW_MS);   /* 10 s 안 2회 */
                    break;
                case CLS_KNOCK:
                    app_knock_count++; /* 짧은 비프 2회 */
                    knock = 1;
                    knock_at = now;
                    break;
                default:
                    app_vibe_count++;  /* 단순 진동: 횟수 기록 */
                    break;
                }
            }
            if (start_alarm) {
                app_alarm_count += (app_alarm == 0U);
                app_alarm = 1;
                buzz_until = now + pdMS_TO_TICKS(ALARM_BUZZ_MS);
            }
        }
        now = xTaskGetTickCount();
        uint32_t k = (now - knock_at) / pdMS_TO_TICKS(KNOCK_BEEP_MS);
        if (knock && k >= 4U) {
            knock = 0;                 /* 비프 2회 끝 */
        }
        Buzzer((app_alarm && (int32_t)(buzz_until - now) > 0) ||
               (knock && (k == 0U || k == 2U)));
        if (app_alarm) {
            Rgb(1, 0, 0);              /* 적색: 경보(B1까지 유지) */
        } else if ((int32_t)(unsure_until - now) > 0) {
            Rgb(1, 1, 0);              /* 황색: 미확정 */
        } else if (app_locked) {
            Rgb(0, 0, 1);              /* 청색: 잠금 감시 중 */
        } else {
            Rgb(0, 1, 0);              /* 녹색: 열림 */
        }
    }
}

/* main.c에서 vTaskStartScheduler() 전 1회 호출 */
void App_CreateTasks(void)
{
    SupportInit();                 /* TIM4 PWM 시작 · I2C mutex 생성 */
#if APP_COLLECT
    Collect_Init(kCollectHeader, sizeof(kCollectHeader) / sizeof(kCollectHeader[0]));
#endif
    ring_mutex = xSemaphoreCreateMutex();
    button_sem = xSemaphoreCreateBinary();
    event_queue = xQueueCreate(EVENT_QUEUE_LEN, sizeof(event_rx));
    lock_queue = xQueueCreate(LOCK_QUEUE_LEN, sizeof(lock_msg_t));
    xTaskCreate(CaptureTask, "capture", CAPTURE_STACK, NULL, CAPTURE_PRIO, &capture_task);
    xTaskCreate(ButtonTask, "button", BUTTON_STACK, NULL, BUTTON_PRIO, NULL);
    xTaskCreate(ImuTask, "imu", IMU_STACK, NULL, IMU_PRIO, NULL);
    xTaskCreate(LockTask, "lock", LOCK_STACK, NULL, LOCK_PRIO, NULL);
    xTaskCreate(InferenceTask, "infer", INFER_STACK, NULL, INFER_PRIO, NULL);
}
