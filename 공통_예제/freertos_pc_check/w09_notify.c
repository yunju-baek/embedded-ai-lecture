/* W09 PC check: task notification semantics between tasks (no ISR on the PC).
 * The runner task plays the sending side; the workers have a lower priority,
 * so they run only after the runner blocks. Native FreeRTOS API. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"

#define BUTTON_BIT 0x01U
#define RX_BIT     0x01U
#define ERROR_BIT  0x02U

static TaskHandle_t flag_worker, count_worker;
static volatile uint32_t flag_runs, count_runs;

static void FlagWorker(void *argument)    /* wait for notification bits */
{
    (void)argument;
    for (;;) {
        uint32_t bits = 0U;
        if (xTaskNotifyWait(0U, BUTTON_BIT, &bits, portMAX_DELAY) == pdTRUE
            && (bits & BUTTON_BIT) != 0U) {
            ++flag_runs;
        }
    }
}

static void CountWorker(void *argument)   /* takes one count per pass */
{
    (void)argument;
    for (;;) {
        if (ulTaskNotifyTake(pdFALSE, portMAX_DELAY) > 0U) {
            ++count_runs;
        }
    }
}

static void MergeAndCount(void)
{
    for (int i = 0; i < 3; ++i) {
        (void)xTaskNotify(flag_worker, BUTTON_BIT, eSetBits);
        xTaskNotifyGive(count_worker);
    }
    vTaskDelay(2);                        /* let both workers run */
    printf("[1] 3 sends before the workers ran: bits worker %lu run(s),"
           " count worker %lu run(s)\n",
           (unsigned long)flag_runs, (unsigned long)count_runs);
}

static uint32_t Value(void)               /* read own value, change nothing */
{
    return ulTaskNotifyValueClear(NULL, 0U);
}

static void TakeModes(void)
{
    for (int i = 0; i < 3; ++i) xTaskNotifyGive(xTaskGetCurrentTaskHandle());
    uint32_t r = ulTaskNotifyTake(pdTRUE, 0);
    printf("[2] count 3, Take(pdTRUE)  -> %lu, left %lu\n",
           (unsigned long)r, (unsigned long)Value());
    for (int i = 0; i < 3; ++i) xTaskNotifyGive(xTaskGetCurrentTaskHandle());
    uint32_t a = ulTaskNotifyTake(pdFALSE, 0);
    uint32_t b = ulTaskNotifyTake(pdFALSE, 0);
    printf("    count 3, Take(pdFALSE) -> %lu, again -> %lu, left %lu\n",
           (unsigned long)a, (unsigned long)b, (unsigned long)Value());
    uint32_t c = ulTaskNotifyTake(pdTRUE, 0);
    uint32_t d = ulTaskNotifyTake(pdTRUE, 0);
    printf("    Take(pdTRUE) -> %lu, at count 0 with timeout 0 -> %lu\n",
           (unsigned long)c, (unsigned long)d);
}

static void BitsAndMasks(void)
{
    TaskHandle_t self = xTaskGetCurrentTaskHandle();
    uint32_t bits = 0U;
    (void)xTaskNotify(self, RX_BIT, eSetBits);
    (void)xTaskNotify(self, ERROR_BIT, eSetBits);
    BaseType_t ok = xTaskNotifyWait(0U, RX_BIT | ERROR_BIT, &bits, 0);
    printf("[3] RX then ERROR: ok %ld, bits 0x%lx, left 0x%lx\n",
           (long)ok, (unsigned long)bits, (unsigned long)Value());
    (void)xTaskNotify(self, 0x04U, eSetBits);
    ok = xTaskNotifyWait(0xFFFFFFFFU, 0U, &bits, 0);
    printf("[4] pending 0x4, entry mask all: ok %ld, bits 0x%lx, left 0x%lx\n",
           (long)ok, (unsigned long)bits, (unsigned long)Value());
    ok = xTaskNotifyWait(0U, 0U, &bits, 0);
    printf("    no pending, value 0x%lx: ok %ld\n",
           (unsigned long)Value(), (long)ok);
    ok = xTaskNotifyWait(0xFFFFFFFFU, 0U, &bits, 0);
    printf("    no pending, entry mask all: ok %ld, left 0x%lx\n",
           (long)ok, (unsigned long)Value());
}

static void Overwrite(void)
{
    TaskHandle_t self = xTaskGetCurrentTaskHandle();
    uint32_t v = 0U;
    BaseType_t s1 = xTaskNotify(self, 10U, eSetValueWithOverwrite);
    BaseType_t s2 = xTaskNotify(self, 20U, eSetValueWithOverwrite);
    (void)xTaskNotifyWait(0U, 0U, &v, 0);
    printf("[5] WithOverwrite 10, 20: returns %ld %ld, received %lu\n",
           (long)s1, (long)s2, (unsigned long)v);
    s1 = xTaskNotify(self, 10U, eSetValueWithoutOverwrite);
    s2 = xTaskNotify(self, 20U, eSetValueWithoutOverwrite);
    (void)xTaskNotifyWait(0U, 0U, &v, 0);
    printf("    WithoutOverwrite 10, 20: returns %ld %ld, received %lu\n",
           (long)s1, (long)s2, (unsigned long)v);
}

static void Runner(void *argument)
{
    (void)argument;
    xTaskCreate(FlagWorker, "flags", configMINIMAL_STACK_SIZE, NULL, 22,
                &flag_worker);
    xTaskCreate(CountWorker, "count", configMINIMAL_STACK_SIZE, NULL, 22,
                &count_worker);
    vTaskDelay(1);                        /* both workers reach their wait */
    MergeAndCount();
    TakeModes();
    BitsAndMasks();
    Overwrite();
    vTaskEndScheduler();
}

int main(void)
{
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 23, NULL);
    vTaskStartScheduler();
    return 0;
}
