/* W08 PC check: priority inversion with a binary semaphore, bounded by
 * priority inheritance with a mutex. L holds the lock for 6 ticks of work,
 * H requests it at tick 2, M runs 10 ticks of CPU work from tick 3. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define TRACE 32
static volatile char trace[TRACE + 8];
static volatile TickType_t t0;
static SemaphoreHandle_t lock;
static volatile TickType_t h_wait;
static volatile int finished;

static void Mark(char id)
{
    TickType_t t = xTaskGetTickCount() - t0;
    if (t < TRACE) trace[t] = id;
}

/* Consume `ticks` ticks of CPU time: count only tick changes observed while
 * this task is running, so time spent preempted is excluded. */
static void Work(char id, TickType_t ticks)
{
    TickType_t last = xTaskGetTickCount();
    TickType_t used = 0;
    while (used < ticks) {
        Mark(id);
        TickType_t now = xTaskGetTickCount();
        if (now != last) {
            ++used;
            last = now;
        }
    }
}

static void Low(void *argument)
{
    (void)argument;
    (void)xSemaphoreTake(lock, portMAX_DELAY);
    Work('L', 6);                       /* critical section: 6 ticks */
    (void)xSemaphoreGive(lock);
    Work('l', 2);
    ++finished;
    vTaskDelete(NULL);
}

static void Medium(void *argument)
{
    (void)argument;
    vTaskDelay(3);
    Work('M', 10);                      /* unrelated CPU work */
    ++finished;
    vTaskDelete(NULL);
}

static void High(void *argument)
{
    (void)argument;
    vTaskDelay(2);
    TickType_t asked = xTaskGetTickCount();
    (void)xSemaphoreTake(lock, portMAX_DELAY);
    h_wait = xTaskGetTickCount() - asked;
    Work('H', 2);
    (void)xSemaphoreGive(lock);
    ++finished;
    vTaskDelete(NULL);
}

static void RunCase(const char *name, SemaphoreHandle_t l)
{
    lock = l;
    for (int i = 0; i < TRACE; ++i) trace[i] = 0;
    finished = 0;
    t0 = xTaskGetTickCount() + 1U;
    vTaskDelay(1);                      /* align the start to a tick */
    xTaskCreate(Low, "L", configMINIMAL_STACK_SIZE, NULL, 10, NULL);
    xTaskCreate(Medium, "M", configMINIMAL_STACK_SIZE, NULL, 20, NULL);
    xTaskCreate(High, "H", configMINIMAL_STACK_SIZE, NULL, 30, NULL);
    while (finished < 3) vTaskDelay(5);
    printf("%s  H waited %lu ticks\n  ", name, (unsigned long)h_wait);
    for (int i = 0; i < 24; ++i) printf("%c", trace[i] ? trace[i] : '.');
    printf("\n");
}

static void Runner(void *argument)
{
    (void)argument;
    SemaphoreHandle_t bin = xSemaphoreCreateBinary();
    configASSERT(bin != NULL);
    (void)xSemaphoreGive(bin);          /* binary semaphore starts empty */
    RunCase("binary semaphore:", bin);
    SemaphoreHandle_t mtx = xSemaphoreCreateMutex();
    configASSERT(mtx != NULL);
    RunCase("mutex:           ", mtx);
    vTaskEndScheduler();
}

int main(void)
{
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 40, NULL);
    vTaskStartScheduler();
    return 0;
}
