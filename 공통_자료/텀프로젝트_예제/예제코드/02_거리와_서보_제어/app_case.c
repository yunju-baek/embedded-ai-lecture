#include "app_case.h"
#include "case_board.h"
#include "case_logic.h"
#include "queue.h"
typedef struct {
    uint32_t measured_at, last_good_at, attempts, errors, distance_mm;
    bool valid, have_good;
} DistanceSample;
volatile CaseView g_case;
static QueueHandle_t sample_queue;
static void DistanceTask(void *argument)
{
    (void)argument;
    DistanceSample sample = {0};
    for (;;) {
        sample.valid = CaseReadDistance(&sample.distance_mm);
        sample.measured_at = (uint32_t)xTaskGetTickCount();
        ++sample.attempts;
        if (sample.valid) { sample.last_good_at = sample.measured_at; sample.have_good = true; }
        else ++sample.errors;
        if (xQueueOverwrite(sample_queue, &sample) != pdPASS) Error_Handler();
        /* At least 100 ms quiet time after each acquisition. */
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
static void GateTask(void *argument)
{
    (void)argument;
    DistanceSample sample = {0};
    GateState state = {.open = true};
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        (void)xQueueReceive(sample_queue, &sample, 0);
        uint32_t now = (uint32_t)xTaskGetTickCount();
        bool usable = CaseFresh(now, sample.measured_at, sample.valid, 500U);
        GateStep(&state, now, usable, sample.distance_mm);
        CaseServo(state.open);
        CaseLed(state.open);
        g_case.valid = usable; g_case.mode = state.mode; g_case.output_on = state.open;
        g_case.distance_mm = sample.distance_mm; g_case.attempts = sample.attempts;
        g_case.errors = sample.errors; g_case.last_good_ms = sample.last_good_at;
        g_case.age_ms = sample.have_good ? now - sample.last_good_at : UINT32_MAX;
        ++g_case.iterations;
        (void)xTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}
void App_CreateTasks(void)
{
    configASSERT(configTICK_RATE_HZ == 1000U);
    CaseBoardStart();
    sample_queue = xQueueCreate(1, sizeof(DistanceSample));
    configASSERT(sample_queue != NULL);
    if (xTaskCreate(DistanceTask, "distance", 768, NULL, 2, NULL) != pdPASS) Error_Handler();
    if (xTaskCreate(GateTask, "gate", 512, NULL, 3, NULL) != pdPASS) Error_Handler();
}
