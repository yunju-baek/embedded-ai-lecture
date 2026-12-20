/* W08 PC check: lost updates on a shared counter, then the same work under
 * a mutex. taskYIELD() between read and write stands in for a preemption
 * that can arrive at any instruction on the board. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define INCREMENTS 100U
static volatile uint32_t counter;
static SemaphoreHandle_t lock;
static volatile int use_lock;
static volatile uint32_t done;

static void Worker(void *argument)
{
    (void)argument;
    for (uint32_t i = 0; i < INCREMENTS; ++i) {
        if (use_lock) {
            (void)xSemaphoreTake(lock, portMAX_DELAY);
        }
        uint32_t copy = counter;   /* read  */
        taskYIELD();               /* switch between read and write */
        counter = copy + 1U;       /* write */
        if (use_lock) {
            (void)xSemaphoreGive(lock);
        }
    }
    ++done;
    vTaskDelete(NULL);
}

static void RunCase(int with_lock)
{
    counter = 0U;
    done = 0U;
    use_lock = with_lock;
    xTaskCreate(Worker, "a", configMINIMAL_STACK_SIZE, NULL, 23, NULL);
    xTaskCreate(Worker, "b", configMINIMAL_STACK_SIZE, NULL, 23, NULL);
    while (done < 2U) {
        vTaskDelay(1);
    }
    printf("%-14s expected %u, counter %lu\n",
           with_lock ? "with mutex:" : "without lock:",
           2U * INCREMENTS, (unsigned long)counter);
}

static void Runner(void *argument)
{
    (void)argument;
    lock = xSemaphoreCreateMutex();
    configASSERT(lock != NULL);
    RunCase(0);
    RunCase(1);
    vTaskEndScheduler();
}

int main(void)
{
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 30, NULL);
    vTaskStartScheduler();
    return 0;
}
