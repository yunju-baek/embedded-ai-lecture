/* W06 PC check: one-shot and auto-reload software timers, and an
 * inactivity timeout restarted by xTimerReset at ticks 0, 30 and 70. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"

static TickType_t t0;

static void OnTimer(TimerHandle_t timer)
{
    /* runs in the timer service task; keep it short */
    printf("  %-8s callback at tick %lu\n", pcTimerGetName(timer),
           (unsigned long)(xTaskGetTickCount() - t0));
}

static void Runner(void *argument)
{
    (void)argument;
    TimerHandle_t once = xTimerCreate("oneshot", 100, pdFALSE, NULL, OnTimer);
    TimerHandle_t auto_ = xTimerCreate("reload", 100, pdTRUE, NULL, OnTimer);
    TimerHandle_t idle = xTimerCreate("idle", 100, pdFALSE, NULL, OnTimer);
    configASSERT(once != NULL && auto_ != NULL && idle != NULL);

    vTaskDelay(1);
    t0 = xTaskGetTickCount();
    printf("start all timers at tick 0 (period 100)\n");
    configASSERT(xTimerStart(once, 0) == pdPASS);
    configASSERT(xTimerStart(auto_, 0) == pdPASS);
    configASSERT(xTimerStart(idle, 0) == pdPASS);
    vTaskDelay(30);
    printf("  reset idle at tick %lu\n", (unsigned long)(xTaskGetTickCount() - t0));
    configASSERT(xTimerReset(idle, 0) == pdPASS);
    vTaskDelay(40);
    printf("  reset idle at tick %lu\n", (unsigned long)(xTaskGetTickCount() - t0));
    configASSERT(xTimerReset(idle, 0) == pdPASS);
    vTaskDelay(360);
    (void)xTimerStop(auto_, 0);
    printf("  active after 430 ticks: oneshot=%ld reload=%ld idle=%ld\n",
           (long)xTimerIsTimerActive(once), (long)xTimerIsTimerActive(auto_),
           (long)xTimerIsTimerActive(idle));
    vTaskEndScheduler();
}

int main(void)
{
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 23, NULL);
    vTaskStartScheduler();
    return 0;
}
