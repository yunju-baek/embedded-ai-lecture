#include "app_w06_diag.h"
#include "main.h"
#include <stddef.h>
#define FAST_DELAY_TICKS 500U
#define SLOW_DELAY_TICKS 1000U
volatile uint32_t app_fast_count, app_slow_count;
TaskHandle_t app_fast_id, app_slow_id;
volatile uint32_t app_fast_stack_free, app_slow_stack_free;
volatile uint32_t app_heap_free, app_heap_min;
static uint32_t created;
/* Call App_CreateTasks once, before the scheduler starts. */
static void Check(int ok)
{
    if (!ok) { Error_Handler(); for (;;) {} }
}
static void FastTask(void *argument)
{
    (void)argument;
    for (;;) {
        ++app_fast_count;
        HAL_GPIO_TogglePin(APP_LED_GPIO_Port, APP_LED_Pin);
        vTaskDelay(FAST_DELAY_TICKS);
    }
}
static void SlowTask(void *argument)
{
    (void)argument;
    for (;;) {
        ++app_slow_count;
        app_fast_stack_free = (uint32_t)
            (uxTaskGetStackHighWaterMark(app_fast_id) * sizeof(StackType_t));
        app_slow_stack_free = (uint32_t)
            (uxTaskGetStackHighWaterMark(app_slow_id) * sizeof(StackType_t));
        app_heap_free = (uint32_t)xPortGetFreeHeapSize();
        app_heap_min = (uint32_t)xPortGetMinimumEverFreeHeapSize();
        vTaskDelay(SLOW_DELAY_TICKS);
    }
}
void App_CreateTasks(void)
{
    Check(created == 0U);
    Check((uint32_t)configTICK_RATE_HZ == 1000U);
    created = 1U;
    Check(xTaskCreate(FastTask, "fast", 256U, NULL,
                      tskIDLE_PRIORITY + 1U, &app_fast_id) == pdPASS);
    Check(xTaskCreate(SlowTask, "slow", 256U, NULL,
                      tskIDLE_PRIORITY + 1U, &app_slow_id) == pdPASS);
}
