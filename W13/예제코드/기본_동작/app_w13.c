/* W13 통합 참조 예제: task 4개 + ISR 1개
 * SampleTask → feature_queue → InferenceTask → 통지 → OutputTask
 * B1 → ISR → button_sem → ButtonTask → 입력 원천 전환
 * 결과 확인: LED + debugger Expressions(app_status 등) */
#include "app_w13.h"
#include "main.h"
#include "queue.h"
#include "semphr.h"
#include "feature_w13.h"
#include "model_runner.h"
#include "window_data.h"

typedef struct {               /* queue item: window 1개의 결과 */
    int8_t q[4];               /* INT8 feature 4개(model 입력) */
    uint8_t source;            /* 입력 원천: 0 재생, 1 sensor */
    uint8_t window;            /* 기준 window 번호 0–7 */
} feature_msg_t;

typedef struct {               /* 공유 상태: state_mutex로 보호 */
    uint32_t source;           /* 입력 원천(ButtonTask 기록) */
    uint32_t class_id;         /* 판정 class(InferenceTask 기록) */
    int8_t out[2];             /* model 출력(InferenceTask 기록) */
} state_t;

extern ADC_HandleTypeDef hadc1;        /* main.c의 ADC1 handle */
static SemaphoreHandle_t button_sem;   /* ISR Give → ButtonTask */
static QueueHandle_t feature_queue;    /* Sample → Inference */
static SemaphoreHandle_t state_mutex;  /* state 보호 */
static TaskHandle_t output_task;       /* 통지 수신 task */
static state_t state;                  /* 원천·판정 → OutputTask */
static float window_buf[WINDOW_LEN];   /* sample 128개 */

/* 관찰 변수: 의미는 app_w13.h */
volatile int32_t app_status, app_out[2];
volatile uint32_t app_source, app_infer_count, app_correct;
volatile uint32_t app_class, app_alarm, app_alarm_changes;
volatile uint32_t app_queue_full, app_sample_late_max;
volatile uint32_t app_period_miss, app_infer_ticks;

/* 실패 시: 오류 번호 기록 → 이 task는 Blocked 유지 */
static void StopTask(int32_t code)
{
    app_status = code;
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

/* ADC polling 5단계: 설정 → 시작 → 완료 대기 → 값 취득 → 정지 */
static uint16_t ReadChannel(uint32_t channel)
{
    ADC_ChannelConfTypeDef config = {0};
    uint16_t raw = 0;

    config.Channel = channel;
    config.Rank = 1;
    config.SamplingTime = ADC_SAMPLETIME_480CYCLES;
    HAL_ADC_ConfigChannel(&hadc1, &config);
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
        raw = (uint16_t)HAL_ADC_GetValue(&hadc1);
    }
    HAL_ADC_Stop(&hadc1);
    return raw;
}

/* sample 1개: 원천 0 = 기준 window 값, 1 = ADC raw 환산값 */
static float ReadSample(uint32_t src, uint32_t w, uint32_t i)
{
    int32_t raw;

    if (src == 0) {
        return kTestWindow[w][i];
    }
    raw = ReadChannel(ADC_CHANNEL_3);       /* PA3(A0) = IN3 */
    return (float)(raw - SENSOR_CENTER) / SENSOR_SCALE;
}

/* window 완성: feature 4개 → INT8 4개 → queue 송신(대기 0) */
static void SendWindow(uint32_t src, uint32_t w)
{
    feature_msg_t msg;
    float f[4];

    Feature_Compute(window_buf, WINDOW_LEN, f);
    Feature_Quantize(f, msg.q);
    msg.source = (uint8_t)src;
    msg.window = (uint8_t)w;
    if (xQueueSend(feature_queue, &msg, 0) != pdPASS) {
        app_queue_full++;          /* queue 포화: 이번 window 폐기 */
    }
}

/* 우선순위 3: 5 ms마다 sample 1개 → 128개마다 SendWindow */
static void SampleTask(void *argument)
{
    TickType_t last = xTaskGetTickCount();   /* 주기 기준 시각 */
    uint32_t n = 0, w = 0, src = 0;

    (void)argument;
    for (;;) {
        if (xTaskDelayUntil(&last, pdMS_TO_TICKS(SAMPLE_PERIOD_MS))
                == pdFALSE) {
            app_period_miss++;     /* 예정 시각 경과 */
        }
        TickType_t late = xTaskGetTickCount() - last;   /* 지연 */
        if (late > app_sample_late_max) {
            app_sample_late_max = late;
        }
        if (n == 0) {
            src = app_source;      /* window 시작 시 원천 고정 */
        }
        window_buf[n] = ReadSample(src, w, n);
        n++;
        if (n == WINDOW_LEN) {
            SendWindow(src, w);
            n = 0;
            if (src == 0) {
                w = (w + 1) % 8;   /* 기준 window 0 → … → 7 → 0 */
            }
        }
    }
}

/* 우선순위 1: window 수신 → 추론 → 판정 → 상태 갱신 → 통지 */
static void InferenceTask(void *argument)
{
    feature_msg_t msg;
    int8_t out[2];

    (void)argument;
    if (!Model_Init()) {           /* model 준비, tensor 할당 */
        StopTask(-1);              /* -1: Model_Init 실패 */
    }
    app_status = 1;
    for (;;) {
        xQueueReceive(feature_queue, &msg, portMAX_DELAY);
        TickType_t start = xTaskGetTickCount();
        for (uint32_t r = 0; r < INFER_REPEAT; r++) { /* 반복 실행 */
            if (!Model_Run(msg.q, out)) {
                StopTask(-2);      /* -2: Model_Run 실패 */
            }
        }
        app_infer_ticks = xTaskGetTickCount() - start;
        app_infer_count++;
        uint32_t cls = (out[1] > out[0]) ? 1 : 0;   /* argmax */
        if (msg.source == 0 && cls == kTestWindowLabel[msg.window]) {
            app_correct++;         /* 재생 원천만 label 대조 */
        }
        xSemaphoreTake(state_mutex, portMAX_DELAY);
        state.class_id = cls;      /* field 3개 일괄 갱신 */
        state.out[0] = out[0];
        state.out[1] = out[1];
        xSemaphoreGive(state_mutex);
        xTaskNotifyGive(output_task);   /* OutputTask 통지 */
    }
}

/* 두 임계값 경보: 시작·해제 기준 사이는 직전 상태 유지 */
static void UpdateAlarm(int8_t q1)
{
    uint32_t prev = app_alarm;

    if (q1 >= ALARM_ON_Q) {
        app_alarm = 1;
    } else if (q1 <= ALARM_OFF_Q) {
        app_alarm = 0;
    }
    if (app_alarm != prev) {
        app_alarm_changes++;       /* 경보 상태 전환 1회 */
    }
}

/* 우선순위 2: 통지 대기 → 공유 상태 복사 → 경보 → LED 3개 */
static void OutputTask(void *argument)
{
    state_t s;

    (void)argument;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);   /* 통지 대기 */
        xSemaphoreTake(state_mutex, portMAX_DELAY);
        s = state;                 /* 구조체 전체 일괄 복사 */
        xSemaphoreGive(state_mutex);
        app_class = s.class_id;
        app_out[0] = s.out[0];
        app_out[1] = s.out[1];
        UpdateAlarm(s.out[1]);
        /* 경보 0 → LD1(녹색) 점등, 경보 1 → LD3(적색) 점등 */
        HAL_GPIO_WritePin(LD1_GPIO_Port, LD1_Pin,
            (app_alarm == 0) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin,
            (app_alarm == 1) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        /* 원천 1(sensor) → LD2(청색) 점등 */
        HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin,
            (s.source == 1) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

/* ISR 측: B1(PC13) 입력 시 HAL이 호출. Give 후 즉시 종료 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    BaseType_t woken = pdFALSE;

    if (GPIO_Pin != APP_BUTTON_Pin || button_sem == NULL) {
        return;
    }
    xSemaphoreGiveFromISR(button_sem, &woken);
    portYIELD_FROM_ISR(woken);     /* pdTRUE → ButtonTask로 전환 */
}

/* 우선순위 4: Give 수신 → 200 ms 이내 재입력 무시 → 원천 전환 */
static void ButtonTask(void *argument)
{
    TickType_t last = 0;           /* 직전 전환 시각 */

    (void)argument;
    for (;;) {
        xSemaphoreTake(button_sem, portMAX_DELAY);
        TickType_t now = xTaskGetTickCount();
        if (now - last < pdMS_TO_TICKS(BUTTON_IGNORE_MS)) {
            continue;              /* debounce: 재입력 무시 */
        }
        last = now;
        xSemaphoreTake(state_mutex, portMAX_DELAY);
        state.source ^= 1U;        /* 0 재생 ↔ 1 sensor */
        app_source = state.source; /* SampleTask 참조용 사본 */
        xSemaphoreGive(state_mutex);
        xTaskNotifyGive(output_task);   /* LD2 갱신 통지 */
    }
}

/* main.c에서 vTaskStartScheduler() 전 1회 호출 */
void App_CreateTasks(void)
{
    button_sem = xSemaphoreCreateBinary();
    feature_queue = xQueueCreate(QUEUE_LEN, sizeof(feature_msg_t));
    state_mutex = xSemaphoreCreateMutex();
    xTaskCreate(ButtonTask, "button", BUTTON_STACK, NULL,
                BUTTON_PRIO, NULL);
    xTaskCreate(SampleTask, "sample", SAMPLE_STACK, NULL,
                SAMPLE_PRIO, NULL);
    xTaskCreate(InferenceTask, "infer", INFER_STACK, NULL,
                INFER_PRIO, NULL);
    xTaskCreate(OutputTask, "output", OUTPUT_STACK, NULL,
                OUTPUT_PRIO, &output_task);
}
