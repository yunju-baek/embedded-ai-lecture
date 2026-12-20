/* W05 PC check: task states seen from a monitor task (FreeRTOS POSIX port). */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"

static TaskHandle_t led_handle;
static volatile uint32_t led_count;

static const char *StateName(eTaskState s)
{
    switch (s) {
    case eRunning:   return "Running";
    case eReady:     return "Ready";
    case eBlocked:   return "Blocked";
    case eSuspended: return "Suspended";
    case eDeleted:   return "Deleted";
    default:         return "Invalid";
    }
}

static void LedTask(void *argument)
{
    (void)argument;
    for (;;) {
        ++led_count;                      /* stands in for the LED toggle */
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

static void MonitorTask(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();
    for (int i = 0; i < 9; ++i) {
        printf("tick=%4lu  led_count=%lu  LedTask=%s\n",
               (unsigned long)xTaskGetTickCount(),
               (unsigned long)led_count,
               StateName(eTaskGetState(led_handle)));
        xTaskDelayUntil(&last, pdMS_TO_TICKS(250));
    }
    vTaskEndScheduler();
}

int main(void)
{
    BaseType_t ok1 = xTaskCreate(LedTask, "led", configMINIMAL_STACK_SIZE,
                                 NULL, 23, &led_handle);
    BaseType_t ok2 = xTaskCreate(MonitorTask, "monitor", configMINIMAL_STACK_SIZE,
                                 NULL, 30, NULL);
    configASSERT(ok1 == pdPASS && ok2 == pdPASS);
    vTaskStartScheduler();
    return 0;
}
