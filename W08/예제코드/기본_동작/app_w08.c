#include "app_w08.h"
#include "main.h"
#include <stddef.h>
#define INCREMENTS_PER_TASK 100U
volatile uint32_t app_counter, app_done[2];
SemaphoreHandle_t app_mutex;
static const uint32_t slots[2] = {0U, 1U};
static uint32_t created;
/* Call App_CreateTasks once, before the scheduler starts. */
static void Check(int ok)
{
    if (!ok) { Error_Handler(); for (;;) {} }
}
static void Worker(void *argument)
{
    const uint32_t slot = *(const uint32_t *)argument;
    for (uint32_t i = 0U; i < INCREMENTS_PER_TASK; ++i) {
        Check(xSemaphoreTake(app_mutex, portMAX_DELAY) == pdTRUE);
        ++app_counter;
        Check(xSemaphoreGive(app_mutex) == pdTRUE);
        vTaskDelay(1U);
    }
    app_done[slot] = 1U;
    for (;;) { vTaskDelay(1000U); }
}
void App_CreateTasks(void)
{
    Check(created == 0U);
    Check((uint32_t)configTICK_RATE_HZ == 1000U);
    created = 1U;
    app_mutex = xSemaphoreCreateMutex();
    Check(app_mutex != NULL);
    Check(xTaskCreate(Worker, "worker_a", 256U, (void *)&slots[0],
                      tskIDLE_PRIORITY + 1U, NULL) == pdPASS);
    Check(xTaskCreate(Worker, "worker_b", 256U, (void *)&slots[1],
                      tskIDLE_PRIORITY + 1U, NULL) == pdPASS);
}
