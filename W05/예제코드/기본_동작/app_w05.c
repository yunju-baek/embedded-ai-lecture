/* W05 기본 동작: LedTask(LD2 점멸)와 MonitorTask(LedTask 관찰), task 2개
 * 실행 흐름: App_CreateTasks(task 생성) → vTaskStartScheduler → task마다 처리 → vTaskDelay(Blocked)
 * 결과 확인: LD2 + debugger Expressions(app_led_count, app_led_state, app_led_stack_free 등) */
#include "app_w05.h"
#include "main.h"
#include <stddef.h>

#define LED_DELAY_TICKS  500U                     /* LedTask 대기 500 tick = 500 ms(tick 1 ms) */
#define MON_DELAY_TICKS  500U                     /* MonitorTask 대기 500 tick */
#define LED_STACK_WORDS  256U                     /* LedTask stack 256 words = 1024 B */
#define MON_STACK_WORDS  256U                     /* MonitorTask stack 256 words = 1024 B */
#define LED_PRIORITY     (tskIDLE_PRIORITY + 2U)  /* LedTask 우선순위 2 */
#define MON_PRIORITY     (tskIDLE_PRIORITY + 1U)  /* MonitorTask 우선순위 1(Idle task 0) */

TaskHandle_t app_led_id;                /* LedTask handle(TCB 주소) */
volatile uint32_t app_led_count;        /* LD2 반전 횟수 */
volatile uint32_t app_tick_hz;          /* tick 주파수(configTICK_RATE_HZ) */
volatile uint32_t app_led_tick;         /* 최근 반전 시각(tick 수) */
volatile eTaskState app_led_state;      /* MonitorTask가 읽은 LedTask 상태 */
volatile uint32_t app_led_stack_free;   /* LedTask stack 최소 여유(words) */
volatile uint32_t app_heap_after_led;   /* LedTask 생성 뒤 heap 여유(B) */
volatile uint32_t app_heap_after_mon;   /* MonitorTask 생성 뒤 heap 여유(B) */
static uint32_t created;                /* App_CreateTasks 호출 기록 */

/* 조건 검사: 거짓이면 Error_Handler()에서 정지 */
static void Check(int ok)
{
    if (!ok) { Error_Handler(); for (;;) {} }
}

/* task 함수 1: LD2 반전 → 횟수·시각 기록 → vTaskDelay로 Blocked */
static void LedTask(void *argument)
{
    (void)argument;
    for (;;) {
        HAL_GPIO_TogglePin(APP_LED_GPIO_Port, APP_LED_Pin);   /* LD2(PB7) 반전 */
        ++app_led_count;
        app_led_tick = xTaskGetTickCount();   /* 이번 반전의 tick 수 */
        vTaskDelay(LED_DELAY_TICKS);   /* Running → Blocked, 500 tick 뒤 Ready */
    }
}

/* task 함수 2: LedTask의 상태·stack 여유 읽기 → vTaskDelay로 Blocked */
static void MonitorTask(void *argument)
{
    (void)argument;
    for (;;) {
        app_led_state = eTaskGetState(app_led_id);   /* eRunning·eReady·eBlocked·eSuspended */
        app_led_stack_free = (uint32_t)uxTaskGetStackHighWaterMark(app_led_id);   /* words */
        vTaskDelay(MON_DELAY_TICKS);   /* Running → Blocked, 500 tick 뒤 Ready */
    }
}

/* main.c에서 vTaskStartScheduler() 전 1회 호출. task마다 heap에서 stack·TCB 할당 */
void App_CreateTasks(void)
{
    Check(created == 0U);
    created = 1U;
    app_tick_hz = (uint32_t)configTICK_RATE_HZ;
    Check(app_tick_hz == 1000U);
    Check(xTaskCreate(LedTask, "app_led", LED_STACK_WORDS, NULL,
                      LED_PRIORITY, &app_led_id) == pdPASS);
    app_heap_after_led = (uint32_t)xPortGetFreeHeapSize();
    Check(xTaskCreate(MonitorTask, "app_mon", MON_STACK_WORDS, NULL,
                      MON_PRIORITY, NULL) == pdPASS);
    app_heap_after_mon = (uint32_t)xPortGetFreeHeapSize();
}
