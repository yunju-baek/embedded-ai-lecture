/* W12 도전 과제 시작 코드: 두 임계값 경보(hysteresis, 이력 특성)
 * 입력: kAlarmOrder 순서의 kTestInput 행(0번 = 실습 3-1 경계 입력)
 * 시작 상태: 경보 = argmax 판정(임계값 1개) → LD3 반복 전환
 * 결과 확인: LED + Expressions(app_alarm, app_alarm_changes) */
#include "app_w12.h"
#include "main.h"
#include "model_runner.h"
#include "test_data.h"

#define INFER_STACK_WORDS  1024   /* 4 KB: TFLM 함수 호출 깊이 대비 */
#define INFER_PERIOD_MS    500    /* 추론 주기(ms) */
#define TIMING_REPEAT      100    /* 소요 tick 측정용 반복 횟수 */
#define ALARM_ON_Q         64     /* 경보 시작: 이상 비율 0.75 */
#define ALARM_OFF_Q        (-64)  /* 경보 해제: 이상 비율 0.25 */

/* 추론 순서(kTestInput 행 번호): 정상 1·2, 경계 0, 이상 4·5·6 */
static const uint8_t kAlarmOrder[8] = {1, 0, 4, 5, 0, 6, 0, 2};

volatile int32_t app_status;       /* 0 준비, 1 실행, 음수 오류 */
volatile uint32_t app_infer_count; /* 주기 추론 횟수 */
volatile int32_t app_out[2];       /* [0] 정상, [1] 이상(INT8 값) */
volatile uint32_t app_class;       /* argmax 판정: 0 정상, 1 이상 */
volatile uint32_t app_correct;   /* argmax 판정 = 정답 label인 횟수 */
volatile uint32_t app_alarm;       /* 경보 상태: 0 해제, 1 경보 */
volatile uint32_t app_alarm_changes; /* 경보 상태 전환 횟수 */
volatile uint32_t app_arena_used;  /* tensor arena 사용량(B) */
volatile uint32_t app_ticks_100;   /* 추론 100회 합계 tick */

/* 실패 시: 오류 번호 기록 → InferenceTask Blocked 유지 */
static void StopTask(int32_t code)
{
    app_status = code;
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

/* 우선순위 1: 초기화 1회 → tick 측정 → 주기 추론 → 판정 → LED */
static void InferenceTask(void *argument)
{
    uint32_t idx = 0;              /* 추론 순서 번호 0–7 */
    int8_t out[2];                 /* Model_Run 출력(INT8 2개) */
    TickType_t start;
    uint32_t prev;                 /* 직전 경보 상태 */

    (void)argument;
    if (!Model_Init()) {           /* model 준비, tensor 할당 */
        StopTask(-1);              /* -1: Model_Init 실패 */
    }
    app_arena_used = Model_ArenaUsed();

    /* 추론 100회의 tick 차이 ÷ 100 = 1회 소요 ms */
    start = xTaskGetTickCount();
    for (uint32_t n = 0; n < TIMING_REPEAT; n++) {
        Model_Run(kTestInput[0], out);
    }
    app_ticks_100 = xTaskGetTickCount() - start;
    app_status = 1;

    for (;;) {
        if (!Model_Run(kTestInput[kAlarmOrder[idx]], out)) {
            StopTask(-2);          /* -2: Model_Run 실패 */
        }
        app_out[0] = out[0];
        app_out[1] = out[1];
        /* argmax: 큰 값의 class 선택(임계값 1개) */
        app_class = (out[1] > out[0]) ? 1 : 0;
        if (app_class == kTestLabel[kAlarmOrder[idx]]) {
            app_correct++;
        }
        prev = app_alarm;
        /* 도전 과제: 다음 행 → 두 임계값 규칙(13–14행)으로 교체 */
        app_alarm = app_class;
        if (app_alarm != prev) {
            app_alarm_changes++;       /* 경보 상태 전환 1회 */
        }
        app_infer_count++;
        /* 경보 0 → LD1(PB0) 점등, 경보 1 → LD3(PB14) 점등 */
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0,
            (app_alarm == 0) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14,
            (app_alarm == 1) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        idx = (idx + 1) % 8;       /* 순서 0 → 1 → … → 7 → 0 */
        vTaskDelay(pdMS_TO_TICKS(INFER_PERIOD_MS));
    }
}

/* main.c에서 vTaskStartScheduler() 전 1회 호출 */
void App_CreateTasks(void)
{
    GPIO_InitTypeDef led = {0};

    led.Pin = GPIO_PIN_0 | GPIO_PIN_14;   /* LD1(PB0)·LD3(PB14) */
    led.Mode = GPIO_MODE_OUTPUT_PP;       /* 출력 pin으로 설정 */
    HAL_GPIO_Init(GPIOB, &led);

    xTaskCreate(InferenceTask, "infer", INFER_STACK_WORDS,
                NULL, 1, NULL);           /* 우선순위 1 */
}
