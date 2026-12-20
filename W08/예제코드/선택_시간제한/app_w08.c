#include "app_w08.h"
#include "w08_console.h"
#include "main.h"
#include <stddef.h>
#include <stdio.h>

#define HOLD_TICKS 10U
/* 선택 과제: 3U를 20U로 변경. */
#define WAIT_TICKS 3U
volatile uint32_t app_timeout_result, app_access_count, app_case_done;
SemaphoreHandle_t app_mutex;
static SemaphoreHandle_t ready;
static uint32_t created;
static void Check(int ok) { if (!ok) { Error_Handler(); for (;;) {} } }

static void Holder(void *argument)
{
    (void)argument;
    Check(xSemaphoreTake(app_mutex, portMAX_DELAY) == pdTRUE);
    Check(xSemaphoreGive(ready) == pdTRUE);
    vTaskDelay(HOLD_TICKS);
    Check(xSemaphoreGive(app_mutex) == pdTRUE);
    for (;;) { vTaskDelay(1000U); }
}

static void Waiter(void *argument)
{
    (void)argument;
    Check(xSemaphoreTake(ready, portMAX_DELAY) == pdTRUE);
    const BaseType_t taken = xSemaphoreTake(app_mutex, WAIT_TICKS);
    if (taken == pdTRUE) {
        ++app_access_count;
        Check(xSemaphoreGive(app_mutex) == pdTRUE);
        app_timeout_result = 2U;
    } else {
        /* 획득 실패 경로에서는 공유 자원 사용과 Give를 건너뜀. */
        app_timeout_result = 1U;
    }
    printf("[TIMEOUT] hold=%lu wait=%lu result=%s access=%lu\r\n",
           (unsigned long)HOLD_TICKS, (unsigned long)WAIT_TICKS,
           app_timeout_result == 2U ? "ACQUIRED" : "TIMEOUT",
           (unsigned long)app_access_count);
    app_case_done = 1U;
    for (;;) { vTaskDelay(1000U); }
}

void App_CreateTasks(void)
{
    Check(created == 0U); Check((uint32_t)configTICK_RATE_HZ == 1000U); created = 1U;
    W08_ConsoleInit();
    app_mutex = xSemaphoreCreateMutex(); ready = xSemaphoreCreateBinary();
    Check(app_mutex != NULL && ready != NULL);
    Check(xTaskCreate(Holder, "holder", 256U, NULL, 1U, NULL) == pdPASS);
    Check(xTaskCreate(Waiter, "waiter", 1024U, NULL, 2U, NULL) == pdPASS);
}
