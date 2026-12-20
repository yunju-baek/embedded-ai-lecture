/* W06 PC check: relative delay drifts, absolute delay keeps the period. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"

#define PERIOD_TICKS 10U
#define WORK_TICKS   3U
#define JOBS         6

static void BusyTicks(TickType_t n)
{
    TickType_t start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < n) {
        /* consume CPU time like a real job */
    }
}

static void RelativeJob(void)
{
    TickType_t prev = xTaskGetTickCount();
    printf("vTaskDelay(10)      release:");
    for (int i = 0; i < JOBS; ++i) {
        TickType_t now = xTaskGetTickCount();
        printf(" %lu(+%lu)", (unsigned long)now, (unsigned long)(now - prev));
        prev = now;
        BusyTicks(WORK_TICKS);
        vTaskDelay(PERIOD_TICKS);
    }
    printf("\n");
}

static void AbsoluteJob(void)
{
    TickType_t last = xTaskGetTickCount();
    TickType_t prev = last;
    printf("xTaskDelayUntil(10) release:");
    for (int i = 0; i < JOBS; ++i) {
        TickType_t now = xTaskGetTickCount();
        printf(" %lu(+%lu)", (unsigned long)now, (unsigned long)(now - prev));
        prev = now;
        BusyTicks(WORK_TICKS);
        (void)xTaskDelayUntil(&last, PERIOD_TICKS);
    }
    printf("\n");
}

static void Runner(void *argument)
{
    (void)argument;
    vTaskDelay(5);
    RelativeJob();
    vTaskDelay(5);
    AbsoluteJob();
    vTaskEndScheduler();
}

int main(void)
{
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 23, NULL);
    vTaskStartScheduler();
    return 0;
}
