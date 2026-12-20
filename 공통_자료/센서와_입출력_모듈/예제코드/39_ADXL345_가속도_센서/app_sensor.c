/* Module 39: ADXL345 가속도 센서 / ADXL345 / SZH-EK054
 * Continue from the W05 Native FreeRTOS project on NUCLEO-F439ZI.
 * Keep the generated peripheral initialization before App_CreateTasks().
 * g_value[0]: X축 가속도, raw×39/10으로 환산 (mg, 1 g=1000 mg; 약 3.9 mg/LSB)
 * g_value[1]: Y축 가속도, raw×39/10으로 환산 (mg, 1 g=1000 mg; 약 3.9 mg/LSB)
 * g_value[2]: Z축 가속도, raw×39/10으로 환산 (mg, 1 g=1000 mg; 약 3.9 mg/LSB)
 * g_valid describes the last completed SensorStep, not the current input.
 * Suspend inside SensorStep can expose values while they are being updated.
 */
#include "sensor_support.h"

volatile int32_t g_value[8];
volatile uint32_t g_count, g_error;
volatile uint32_t g_valid, g_sample_tick, g_last_success_tick;
volatile uint32_t g_module_id = SENSOR_MODULE_ID;
static uint32_t created;

static void SensorStep(void)
{
    static int ready;
    if (!ready) ready = AdxlInit();
    if (!ready || !AdxlRead(g_value)) {
        ready = 0;
        ++g_error;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void SensorTask(void *argument)
{
    (void)argument;
    SupportInit();
    vTaskDelay(pdMS_TO_TICKS(SENSOR_INITIAL_WAIT_MS));
    for (;;) {
        uint32_t errors_before = g_error;
        SensorStep();
        g_sample_tick = (uint32_t)xTaskGetTickCount();
        g_valid = (g_error == errors_before) ? 1U : 0U;
        if (g_valid != 0U) g_last_success_tick = g_sample_tick;
        ++g_count;
#if SENSOR_PERIOD_MS > 0
        vTaskDelay(pdMS_TO_TICKS(SENSOR_PERIOD_MS));
#endif
    }
}

void App_CreateTasks(void)
{
    configASSERT(configTICK_RATE_HZ == 1000U);
    configASSERT(created == 0U);
    created = 1U;
    BaseType_t ok = xTaskCreate(SensorTask, "sensor", 768U,
                               NULL, tskIDLE_PRIORITY + 1U, NULL);
    if (ok != pdPASS) {
        Error_Handler();
        for (;;) {}
    }
}
