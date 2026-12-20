/* W06 PC check: time slicing between equal priorities, preemption by a
 * higher-priority periodic task. Each tick records which task was running. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"

#define TRACE_TICKS 24
static volatile char trace[TRACE_TICKS + 8];
static volatile TickType_t t0;

static void Mark(char id)
{
    TickType_t t = xTaskGetTickCount() - t0;
    if (t < TRACE_TICKS) {
        trace[t] = id;
    }
}

static void Worker(void *argument)
{
    const char id = (char)(uintptr_t)argument;
    for (;;) {
        Mark(id);                     /* CPU-bound: never blocks */
    }
}

static void HighTask(void *argument)
{
    (void)argument;
    TickType_t last = t0;
    for (;;) {
        (void)xTaskDelayUntil(&last, 6);
        TickType_t start = xTaskGetTickCount();
        while (xTaskGetTickCount() == start) {
            Mark('H');                /* runs for about one tick */
        }
    }
}

static void Reporter(void *argument)
{
    (void)argument;
    vTaskDelay(TRACE_TICKS + 2);
    printf("tick : ");
    for (int i = 0; i < TRACE_TICKS; ++i) printf("%3d", i);
    printf("\ntask : ");
    for (int i = 0; i < TRACE_TICKS; ++i) printf("%3c", trace[i] ? trace[i] : '.');
    printf("\n");
    vTaskEndScheduler();
}

int main(void)
{
    t0 = 1;
    xTaskCreate(Worker, "A", configMINIMAL_STACK_SIZE,
                (void *)(uintptr_t)'A', 23, NULL);
    xTaskCreate(Worker, "B", configMINIMAL_STACK_SIZE,
                (void *)(uintptr_t)'B', 23, NULL);
    xTaskCreate(HighTask, "H", configMINIMAL_STACK_SIZE, NULL, 30, NULL);
    xTaskCreate(Reporter, "R", configMINIMAL_STACK_SIZE, NULL, 50, NULL);
    vTaskStartScheduler();
    return 0;
}
