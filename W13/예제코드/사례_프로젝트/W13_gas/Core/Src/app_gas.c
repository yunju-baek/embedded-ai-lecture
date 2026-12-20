/* 가스·불꽃·온도 → 위험 단계 경보: task 5개 + ISR 1개
 * SampleTask(3) ─ rule_queue(길이 1, 덮어쓰기) → RuleTask(4) ─┐
 *               └ agg_queue(1 s 집계) → InferenceTask(1) ────┼→ alarm_queue {출처, level, tick} → AlarmTask(2)
 * B1 ISR → button_sem → ButtonTask(4) ────────────────────────┘
 * 규칙 경로와 model 경로는 공유 객체 0개, 출력 단계 = max(규칙, model) */
#include "app_gas.h"
#include "main.h"
#include "queue.h"
#include "semphr.h"
#include "sensor_support.h"
#include "feature_gas.h"
#include "model_runner.h"
#include "test_data.h"
#include "collect_uart.h"

enum { SRC_RULE = 0, SRC_MODEL = 1, SRC_BUTTON = 2 };   /* alarm_queue 출처 tag */

typedef struct {               /* rule_queue item: 최신 DO 감지 */
    uint8_t gas;               /* 1 = MQ-2 DO 감지 */
    uint8_t flame;             /* 1 = 불꽃 DO 감지 */
    TickType_t tick;           /* 측정 시각 */
} rule_msg_t;

typedef struct {               /* agg_queue item: 1 s 집계 */
    agg_val_t v;               /* 채널 평균 3개 · DO 감지 비율 2개 */
    uint8_t valid;             /* 1 = 3채널 모두 유효 sample 있음 */
    TickType_t tick;           /* 집계 완료 시각 */
} agg_msg_t;

typedef struct {               /* alarm_queue item */
    uint8_t src;               /* 출처: RULE · MODEL · BUTTON */
    uint8_t level;             /* 단계 0 정상 · 1 주의 · 2 경보 */
    TickType_t tick;
} alarm_msg_t;

static SemaphoreHandle_t button_sem;
static QueueHandle_t rule_queue, agg_queue, alarm_queue;

/* 관찰 변수: 의미는 app_gas.h */
volatile int32_t app_status, app_raw[3];
volatile float app_score, app_feature[12], app_zmax;
volatile uint32_t app_selftest, app_rule_level, app_model_level, app_out_level;
volatile uint32_t app_model_valid, app_class, app_infer_count, app_infer_ticks;
volatile uint32_t app_do[2], app_agg_age_ms, app_rule_stall, app_adc_invalid;
volatile uint32_t app_release_count, app_release_reject, app_queue_drop;
volatile uint32_t g_error;             /* sensor_support.c 오류 계수 */

static int SendAlarm(uint8_t src, uint8_t level)
{
    alarm_msg_t m = {src, level, xTaskGetTickCount()};

    if (xQueueSend(alarm_queue, &m, 0) != pdPASS) {
        app_queue_drop++;
        return 0;
    }
    return 1;
}

#if APP_COLLECT
/* collect 모드 머리말: 사례 · raw stream(tag, Hz, 열) · model(tag, feature 수, stream, window 길이) */
static const char *const kCollectHeader[] = {
    "#W13,ver=1,case=gas",
    "#stream,R,10,mq2,flame,temp,do_gas,do_flame",
    "#model,G,12,R,300",
};
#endif

/* ---------------------------------------------------------------- 취득 */

/* 우선순위 3: 100 ms마다 ADC 3채널·DO 2개 → 최신 DO 덮어쓰기 + 1 s 집계 송신 */
static void SampleTask(void *argument)
{
    static const uint32_t ch[3] = {CH_MQ2, CH_FLAME, CH_TEMP};
    TickType_t last = xTaskGetTickCount();
    float sum[3] = {0};
    uint32_t cnt[3] = {0}, do_cnt[2] = {0}, n = 0;
#if APP_COLLECT
    uint32_t seq = 0, agg_id = 0;      /* 측정 주기 번호 · 집계 송신 순번 */
    int32_t v[5];
#endif
    rule_msg_t r;
    agg_msg_t a;

    (void)argument;
    for (;;) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
#if APP_COLLECT
        uint32_t s = seq++;
#endif
        for (int c = 0; c < 3; c++) {
            int raw = Adc(ch[c]);      /* W10 ReadChannel: 설정 → 시작 → 대기 → 값 → 정지 */
            app_raw[c] = raw;
#if APP_COLLECT
            v[c] = raw;
#endif
            if (raw <= 0 || raw >= 4095) {
                app_adc_invalid++;     /* 변환 실패·포화: 채널 sample 무효 */
                continue;
            }
            sum[c] += (float)raw;
            cnt[c]++;
        }
        r.gas = HAL_GPIO_ReadPin(MQ2_DO_GPIO_Port, MQ2_DO_Pin) == DO_ACTIVE;
        r.flame = HAL_GPIO_ReadPin(FLAME_DO_GPIO_Port, FLAME_DO_Pin) == DO_ACTIVE;
        r.tick = xTaskGetTickCount();
        app_do[0] = r.gas;
        app_do[1] = r.flame;
#if APP_COLLECT
        v[3] = r.gas;
        v[4] = r.flame;
        Collect_Raw('R', s, v, 5);     /* raw sample 1개: ADC 3채널 + DO 2개 */
#endif
        xQueueOverwrite(rule_queue, &r);   /* 규칙 경로: 최신값만 */
        do_cnt[0] += r.gas;
        do_cnt[1] += r.flame;
        if (++n < AGG_SAMPLES) {
            continue;
        }
        a.valid = 1;
        for (int c = 0; c < 3; c++) {
            a.v.mean[c] = (cnt[c] > 0) ? sum[c] / (float)cnt[c] : 0.0f;
            a.valid &= (cnt[c] > 0);
            sum[c] = 0.0f;
            cnt[c] = 0;
        }
        a.v.do_ratio[0] = (float)do_cnt[0] / (float)AGG_SAMPLES;
        a.v.do_ratio[1] = (float)do_cnt[1] / (float)AGG_SAMPLES;
        a.tick = r.tick;
        do_cnt[0] = do_cnt[1] = 0;
        n = 0;
        if (xQueueSend(agg_queue, &a, 0) != pdPASS) {
            app_queue_drop++;          /* model 경로 포화: 집계 폐기 */
        } else {
#if APP_COLLECT
            Collect_Window('G', ++agg_id, s);   /* 집계 표시: 마지막 sample = s */
#endif
        }
    }
}

/* ---------------------------------------------------------------- 규칙 */

/* 우선순위 4: 최신 DO 수신(300 ms timeout) → 3 s 연속 감지 경보 · 10 s 정상 해제 */
static void RuleTask(void *argument)
{
    rule_msg_t r;
    TickType_t detect_since = 0, normal_since = 0;
    int detecting = 0, level = LEVEL_NORMAL, stalled = 0, sent = -1;

    (void)argument;
    normal_since = xTaskGetTickCount();
    for (;;) {
        if (xQueueReceive(rule_queue, &r, pdMS_TO_TICKS(RULE_TIMEOUT_MS)) != pdPASS) {
            app_rule_stall++;          /* 측정 정지 → 주의 단계(안전 측) */
            stalled = 1;
        } else {
            stalled = 0;
            if (r.gas || r.flame) {
                if (!detecting) {
                    detecting = 1;
                    detect_since = r.tick;   /* 감지 시작 시각 */
                }
                normal_since = r.tick;
                if (r.tick - detect_since >= pdMS_TO_TICKS(RULE_DETECT_MS)) {
                    level = LEVEL_ALARM;     /* 3 s 연속 감지 */
                }
            } else {
                detecting = 0;
                if (level == LEVEL_ALARM &&
                    r.tick - normal_since >= pdMS_TO_TICKS(RULE_CLEAR_MS)) {
                    level = LEVEL_NORMAL;    /* DO 정상 10 s 지속 */
                }
            }
        }
        int out = (stalled && level < LEVEL_CAUTION) ? LEVEL_CAUTION : level;
        app_rule_level = (uint32_t)out;
        if (out != sent && SendAlarm(SRC_RULE, (uint8_t)out)) {
            sent = out;                /* 바뀐 단계만 송신, 실패 시 다음 주기 재송신 */
        }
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

/* 우선순위 1: 1 s 집계 수신 → 30 s window → 대체 조건 확인 → 추론 → model 단계 송신 */
static void InferenceTask(void *argument)
{
    static agg_val_t hist[WIN_SEC];    /* hist[0] 가장 오래된 집계 */
    float base[3] = {0}, f[MODEL_IN], zmax;
    int8_t q[MODEL_IN], out[MODEL_OUT];
    uint32_t n = 0, bad = 0, hits = 0;
    agg_msg_t a;
    int model_ok;
    TickType_t t0 = xTaskGetTickCount();

    (void)argument;
    model_ok = Model_Init();
    app_status = model_ok ? 1 : -1;    /* −1: 규칙 전용 */
    if (model_ok) {
        SelfTest();
    }
    for (;;) {
        xQueueReceive(agg_queue, &a, portMAX_DELAY);
        TickType_t now = xTaskGetTickCount();
        app_agg_age_ms = (uint32_t)((now - a.tick) * portTICK_PERIOD_MS);
        for (int i = 0; i < WIN_SEC - 1; i++) {
            hist[i] = hist[i + 1];     /* window 1칸 이동 */
        }
        hist[WIN_SEC - 1] = a.v;
        bad = a.valid ? (bad > 0 ? bad - 1 : 0) : WIN_SEC;   /* 무효 집계 → 30 s 제외 */
        if (n == 0 || n == BASELINE_RESET_N) {
            base[0] = a.v.mean[0];     /* 기준선 = 첫 집계, 예열 끝 집계에서 다시 설정 */
            base[1] = a.v.mean[1];
            base[2] = a.v.mean[2];
        }
        n++;
        uint32_t level = LEVEL_NORMAL, valid = 0;
        if (n >= WIN_SEC) {
            TickType_t start = xTaskGetTickCount();
            Feature_Compute(hist, base, f);
#if APP_COLLECT
            Collect_Feature('G', n, f, MODEL_IN);   /* n = 받은 집계 순번 */
#endif
            zmax = Feature_Quantize(f, q);
            app_zmax = zmax;
            /* 대체 조건 4개: model 상태 · data 나이 · sensor 상태(예열·무효) · 입력 분포 */
            valid = model_ok && app_agg_age_ms <= AGG_MAX_AGE_MS &&
                    (now - t0) >= pdMS_TO_TICKS(WARMUP_MS) && bad == 0 &&
                    zmax <= FEATURE_Z_MAX;
            if (valid && Model_Run(q, out)) {
                uint32_t cls = Argmax(out, MODEL_OUT);
                uint8_t score = (uint8_t)(out[cls] + 128);
                hits = (cls == CLS_SUSTAINED && score >= MODEL_SCORE_Q) ? hits + 1 : 0;
                app_class = cls;
                app_score = (float)score / 256.0f;
                app_infer_count++;
            } else {
                valid = 0;
                hits = 0;
            }
            level = (hits >= MODEL_HITS) ? LEVEL_CAUTION : LEVEL_NORMAL;
            app_infer_ticks = xTaskGetTickCount() - start;
            for (int i = 0; i < MODEL_IN; i++) {
                app_feature[i] = f[i];
            }
        }
        for (int c = 0; c < 3; c++) {  /* feature 계산 뒤 기준선 갱신 */
            base[c] += (a.v.mean[c] - base[c]) / BASELINE_DIV;
        }
        app_model_valid = valid;
        app_model_level = level;
        SendAlarm(SRC_MODEL, (uint8_t)level);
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

/* 우선순위 2: 출처 tag로 분기 → 출력 단계 = max(규칙, model, 경보 유지) → 릴레이·부저·LED */
static void AlarmTask(void *argument)
{
    alarm_msg_t m;
    uint32_t rule = LEVEL_NORMAL, model = LEVEL_NORMAL, latched = 0, prev = LEVEL_NORMAL;
    TickType_t beep_until = 0;

    (void)argument;
    for (;;) {
        if (xQueueReceive(alarm_queue, &m, pdMS_TO_TICKS(100)) == pdPASS) {
            if (m.src == SRC_RULE) {
                rule = m.level;
                if (rule == LEVEL_ALARM) {
                    latched = 1;       /* 규칙 경보: 해제 조건까지 유지 */
                }
            } else if (m.src == SRC_MODEL) {
                model = m.level;
            } else if (latched && rule == LEVEL_NORMAL) {
                latched = 0;           /* B1 + DO 정상 10 s 지속 → 해제 */
                app_release_count++;
            } else {
                app_release_reject++;  /* 해제 조건 미충족 */
            }
        }
        uint32_t out = (rule > model) ? rule : model;
        if (latched) {
            out = LEVEL_ALARM;
        }
        TickType_t now = xTaskGetTickCount();
        if (out == LEVEL_CAUTION && prev != LEVEL_CAUTION) {
            beep_until = now + pdMS_TO_TICKS(150);   /* 주의 진입: 짧은 비프 */
        }
        prev = out;
        app_out_level = out;
        HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin,
                          (out >= LEVEL_CAUTION) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        int buzz = (out == LEVEL_ALARM) ? ((now / pdMS_TO_TICKS(500)) % 2U == 0U)
                                        : ((int32_t)(beep_until - now) > 0);
        HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, buzz ? GPIO_PIN_SET : GPIO_PIN_RESET);
        if (out == LEVEL_ALARM) {
            Rgb(1, 0, 0);              /* 적색: 경보 */
        } else if (out == LEVEL_CAUTION) {
            Rgb(1, 1, 0);              /* 황색: 주의 */
        } else if (!app_model_valid) {
            Rgb(0, 0, 1);              /* 청색: 정상 · 규칙 전용 */
        } else {
            Rgb(0, 1, 0);              /* 녹색: 정상 · model 함께 동작 */
        }
    }
}

/* ---------------------------------------------------------------- 사건 */

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    BaseType_t woken = pdFALSE;

    if (GPIO_Pin != APP_BUTTON_Pin || button_sem == NULL) {
        return;
    }
    xSemaphoreGiveFromISR(button_sem, &woken);
    portYIELD_FROM_ISR(woken);
}

/* 우선순위 4: Give 수신 → 200 ms 이내 재입력 무시 → 해제 확인 송신 */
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
        SendAlarm(SRC_BUTTON, 0);
    }
}

void App_CreateTasks(void)
{
    SupportInit();
#if APP_COLLECT
    Collect_Init(kCollectHeader, sizeof(kCollectHeader) / sizeof(kCollectHeader[0]));
#endif
    button_sem = xSemaphoreCreateBinary();
    rule_queue = xQueueCreate(1, sizeof(rule_msg_t));     /* 길이 1: 덮어쓰기 */
    agg_queue = xQueueCreate(AGG_QUEUE_LEN, sizeof(agg_msg_t));
    alarm_queue = xQueueCreate(ALARM_QUEUE_LEN, sizeof(alarm_msg_t));
    xTaskCreate(RuleTask, "rule", RULE_STACK, NULL, RULE_PRIO, NULL);
    xTaskCreate(ButtonTask, "button", BUTTON_STACK, NULL, BUTTON_PRIO, NULL);
    xTaskCreate(SampleTask, "sample", SAMPLE_STACK, NULL, SAMPLE_PRIO, NULL);
    xTaskCreate(AlarmTask, "alarm", ALARM_STACK, NULL, ALARM_PRIO, NULL);
    xTaskCreate(InferenceTask, "infer", INFER_STACK, NULL, INFER_PRIO, NULL);
}
