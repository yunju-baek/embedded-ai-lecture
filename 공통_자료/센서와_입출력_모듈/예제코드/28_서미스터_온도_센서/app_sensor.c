/* Module 28: 서미스터 온도 센서 / KY-013 / NTC 10 kΩ
 * Continue from the W05 Native FreeRTOS project on NUCLEO-F439ZI.
 * Keep the generated peripheral initialization before App_CreateTasks().
 * g_value[0]: NTC 분압의 ADC 원시값 (ADC count, 0~4095; 오류 -1)
 * g_value[1]: 10 kΩ·B=3950 K·NTC가 GND 쪽인 회로의 온도 계산값 (0.01 °C; g_value[2]=1일 때 현재값)
 * g_value[2]: 현재 온도 계산 유효성 (0=무효, 1=유효)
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
    int raw = Adc(ADC_CHANNEL_3);
    g_value[0] = raw;
    g_value[2] = 0;
    if (raw > 0 && raw < 4095) {
        g_value[1] = NtcCentiC(raw);
        g_value[2] = 1;
    } else if (raw >= 0) {
        ++g_error;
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
