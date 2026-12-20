#include "app_case.h"
#include "case_board.h"
#include "case_logic.h"
#include "queue.h"
typedef struct {
    uint32_t measured_at, last_good_at, attempts, errors;
    bool valid, have_good;
    int32_t temperature_centi_c, humidity_centi_pct;
} ClimateSample;
volatile CaseView g_case;
static QueueHandle_t sample_queue;
static void ClimateTask(void *argument)
{
    (void)argument;
    ClimateSample sample = {0};
    vTaskDelay(pdMS_TO_TICKS(2000));
    for (;;) {
        sample.valid = CaseReadDht11(&sample.temperature_centi_c,
                                    &sample.humidity_centi_pct);
        sample.measured_at = (uint32_t)xTaskGetTickCount();
        ++sample.attempts;
        if (sample.valid) { sample.last_good_at = sample.measured_at; sample.have_good = true; }
        else ++sample.errors;
        if (xQueueOverwrite(sample_queue, &sample) != pdPASS) Error_Handler();
        /* Two seconds after the last read; no back-to-back catch-up reads. */
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
static void VentTask(void *argument)
{
    (void)argument;
    ClimateSample sample = {0};
    VentState state = {0};
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        (void)xQueueReceive(sample_queue, &sample, 0);
        uint32_t now = (uint32_t)xTaskGetTickCount();
        bool usable = CaseFresh(now, sample.measured_at, sample.valid, 3000U);
        bool window_open = CaseWindowOpen();
        VentStep(&state, usable, sample.temperature_centi_c, window_open);
        CaseMotor(state.demand);
        CaseLed(state.demand);
        g_case.valid = usable; g_case.mode = state.mode; g_case.output_on = state.demand;
        g_case.window_open = window_open; g_case.attempts = sample.attempts;
        g_case.errors = sample.errors; g_case.last_good_ms = sample.last_good_at;
        g_case.age_ms = sample.have_good ? now - sample.last_good_at : UINT32_MAX;
        g_case.temperature_centi_c = sample.temperature_centi_c;
        g_case.humidity_centi_pct = sample.humidity_centi_pct;
        ++g_case.iterations;
        (void)xTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}
void App_CreateTasks(void)
{
    configASSERT(configTICK_RATE_HZ == 1000U);
    CaseBoardStart();
    sample_queue = xQueueCreate(1, sizeof(ClimateSample));
    configASSERT(sample_queue != NULL);
    if (xTaskCreate(ClimateTask, "climate", 768, NULL, 2, NULL) != pdPASS) Error_Handler();
    if (xTaskCreate(VentTask, "vent", 512, NULL, 3, NULL) != pdPASS) Error_Handler();
}
