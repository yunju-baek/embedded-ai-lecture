/* W10 PC check: the sensor data path without ADC hardware.
 * [1] SampleTask loop shape: read, then a relative delay of 100 ticks.
 * [2] 200 Hz sampler -> queue(8) -> processor with fake 12-bit codes,
 *     sequence numbers, request ticks, a moving average and loss counts.
 * Native FreeRTOS API on the POSIX port. The ADC values come from a table. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

static void Spin(TickType_t ticks)           /* CPU-bound work for N ticks */
{
    TickType_t start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < ticks) {
    }
}

static void RelativeDelay(void)
{
    static const TickType_t read_ticks[5] = {0U, 0U, 3U, 0U, 0U};
    TickType_t t0, req[5];
    vTaskDelay(1);                           /* start on a tick boundary */
    t0 = xTaskGetTickCount();
    vTaskDelay(2);                           /* startup margin, 2 ticks */
    for (int i = 0; i < 5; ++i) {
        req[i] = xTaskGetTickCount() - t0;   /* app_requested_tick */
        Spin(read_ticks[i]);                 /* the read takes 0 or 3 ticks */
        vTaskDelay(100);                     /* SAMPLE_DELAY_TICKS */
    }
    printf("[1] relative delay: requested");
    for (int i = 0; i < 5; ++i) printf(" %lu", (unsigned long)req[i]);
    printf(", intervals");
    for (int i = 1; i < 5; ++i) printf(" %lu", (unsigned long)(req[i] - req[i - 1]));
    printf("\n");
}

typedef struct {
    uint32_t seq;                            /* sample number n */
    uint32_t t_req;                          /* tick before the read request */
    uint16_t raw;                            /* 12-bit code, used only if ok */
    uint16_t ok;                             /* 1: read succeeded */
} Record;

#define N_SAMPLES 80U
#define PERIOD 5U                            /* 200 Hz with a 1000 Hz tick */
#define WIN 8U                               /* moving average length */
static const uint16_t wave25[8] = {2048, 2755, 3048, 2755, 2048, 1341, 1048, 1341};
static QueueHandle_t rec_q;
static TaskHandle_t runner;
static uint32_t sent, dropped, read_errors, max_interval;
static uint32_t received, lost, invalid, resets, max_age, max_age_seq, last_avg;
static UBaseType_t max_waiting;

static void Sampler(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount(), prev = last;
    for (uint32_t n = 0U; n < N_SAMPLES; ++n) {
        Record r = {n, xTaskGetTickCount(), 0U, 1U};
        if (n == 20U) {
            r.ok = 0U;                       /* injected read failure */
            ++read_errors;
        } else {
            r.raw = wave25[n % 8U];          /* fake ADC code, 25 Hz at 200 Hz */
        }
        if (xQueueSend(rec_q, &r, 0) == pdPASS) ++sent; else ++dropped;
        UBaseType_t w = uxQueueMessagesWaiting(rec_q);
        if (w > max_waiting) max_waiting = w;
        if (r.t_req - prev > max_interval) max_interval = r.t_req - prev;
        prev = r.t_req;
        (void)xTaskDelayUntil(&last, PERIOD);
    }
    xTaskNotifyGive(runner);
    vTaskDelete(NULL);
}

static void Processor(void *argument)
{
    (void)argument;
    uint32_t expect = 0U, sum = 0U, count = 0U;
    uint16_t win[WIN];
    Record r;
    for (;;) {
        if (xQueueReceive(rec_q, &r, portMAX_DELAY) != pdPASS) continue;
        ++received;
        uint32_t age = xTaskGetTickCount() - r.t_req;
        if (age > max_age) { max_age = age; max_age_seq = r.seq; }
        if (r.seq != expect || !r.ok) {      /* gap or invalid: new window */
            lost += r.seq - expect;
            if (!r.ok) ++invalid;
            sum = 0U; count = 0U; ++resets;
        }
        expect = r.seq + 1U;
        if (r.ok) {
            uint32_t slot = r.seq % WIN;
            if (count == WIN) sum -= win[slot]; else ++count;
            win[slot] = r.raw;
            sum += r.raw;
            if (count == WIN) last_avg = sum / WIN;
        }
        if (r.seq == 40U) Spin(60);          /* one long stall, e.g. UART output */
    }
}

static void Runner(void *argument)
{
    (void)argument;
    RelativeDelay();
    rec_q = xQueueCreate(8, sizeof(Record));
    configASSERT(rec_q != NULL);
    runner = xTaskGetCurrentTaskHandle();
    xTaskCreate(Processor, "proc", configMINIMAL_STACK_SIZE, NULL, 22, NULL);
    xTaskCreate(Sampler, "sample", configMINIMAL_STACK_SIZE, NULL, 24, NULL);
    (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    printf("[2] 200 Hz sampler -> queue(8) -> processor, %u samples\n", N_SAMPLES);
    printf("    sampler: sent %lu, dropped %lu, read errors %lu, max interval %lu\n",
           (unsigned long)sent, (unsigned long)dropped,
           (unsigned long)read_errors, (unsigned long)max_interval);
    printf("    queue: max waiting %lu\n", (unsigned long)max_waiting);
    printf("    processor: received %lu, lost %lu, invalid %lu, window resets %lu\n",
           (unsigned long)received, (unsigned long)lost,
           (unsigned long)invalid, (unsigned long)resets);
    printf("    oldest record: seq %lu, age %lu ticks; last moving average %lu\n",
           (unsigned long)max_age_seq, (unsigned long)max_age,
           (unsigned long)last_avg);
    vTaskEndScheduler();
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 30, NULL);
    vTaskStartScheduler();
    return 0;
}
