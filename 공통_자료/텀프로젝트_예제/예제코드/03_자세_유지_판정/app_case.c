#include "app_case.h"
#include "case_board.h"
#include "case_logic.h"
#include "queue.h"
typedef struct {
    uint32_t measured_at, last_good_at, attempts, errors;
    bool valid, have_good;
    int32_t accel_mg[3];
} AccelSample;
volatile CaseView g_case;
static QueueHandle_t sample_queue;
static void ImuTask(void *argument)
{
    (void)argument;
    AccelSample sample = {0};
    bool ready = false;
    for (;;) {
        if (!ready) ready = CaseMpuInit();
        sample.valid = ready && CaseMpuRead(sample.accel_mg);
        sample.measured_at = (uint32_t)xTaskGetTickCount();
        ++sample.attempts;
        if (sample.valid) { sample.last_good_at = sample.measured_at; sample.have_good = true; }
        else { ++sample.errors; ready = false; }
        if (xQueueOverwrite(sample_queue, &sample) != pdPASS) Error_Handler();
        vTaskDelay(pdMS_TO_TICKS(ready ? 20 : 1000));
    }
}
static void PostureTask(void *argument)
{
    (void)argument;
    AccelSample sample = {0};
    PostureState state = {0};
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        (void)xQueueReceive(sample_queue, &sample, 0);
        uint32_t now = (uint32_t)xTaskGetTickCount();
        bool usable = CaseFresh(now, sample.measured_at, sample.valid, 150U);
        PostureStep(&state, now, usable, sample.accel_mg);
        bool alert = state.mode == POSTURE_ALERT;
        CaseLed(alert);
        g_case.valid = usable; g_case.mode = state.mode; g_case.output_on = alert;
        for (unsigned i = 0; i < 3; ++i) g_case.accel_mg[i] = sample.accel_mg[i];
        g_case.attempts = sample.attempts; g_case.errors = sample.errors;
        g_case.last_good_ms = sample.last_good_at;
        g_case.age_ms = sample.have_good ? now - sample.last_good_at : UINT32_MAX;
        ++g_case.iterations;
        (void)xTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}
void App_CreateTasks(void)
{
    configASSERT(configTICK_RATE_HZ == 1000U);
    CaseBoardStart();
    sample_queue = xQueueCreate(1, sizeof(AccelSample));
    configASSERT(sample_queue != NULL);
    if (xTaskCreate(ImuTask, "imu", 768, NULL, 2, NULL) != pdPASS) Error_Handler();
    if (xTaskCreate(PostureTask, "posture", 512, NULL, 3, NULL) != pdPASS) Error_Handler();
}
