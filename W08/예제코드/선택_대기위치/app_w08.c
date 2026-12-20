#include "app_w08.h"
#include "w08_console.h"
#include "main.h"
#include <stddef.h>
#include <stdio.h>

/* 선택 과제: 0(반환 뒤 대기)을 1(소유 중 대기)로 변경. */
#define DELAY_INSIDE_MUTEX 0
#define INCREMENTS_PER_TASK 100U
volatile uint32_t app_counter, app_done[2], app_activity_pass;
volatile TickType_t app_elapsed_ticks;
SemaphoreHandle_t app_mutex;
static const uint32_t slots[2] = {0U, 1U};
static volatile TickType_t finished_at[2];
static TickType_t started_at;
static uint32_t created;
static void Check(int ok) { if (!ok) { Error_Handler(); for (;;) {} } }

static void Worker(void *argument)
{
    const uint32_t slot = *(const uint32_t *)argument;
    for (uint32_t i = 0U; i < INCREMENTS_PER_TASK; ++i) {
        Check(xSemaphoreTake(app_mutex, portMAX_DELAY) == pdTRUE);
        ++app_counter;
#if DELAY_INSIDE_MUTEX
        vTaskDelay(1U);
#endif
        Check(xSemaphoreGive(app_mutex) == pdTRUE);
#if !DELAY_INSIDE_MUTEX
        vTaskDelay(1U);
#endif
    }
    finished_at[slot] = xTaskGetTickCount();
    app_done[slot] = 1U;
    for (;;) { vTaskDelay(1000U); }
}

static void Reporter(void *argument)
{
    (void)argument;
    for (;;) {
        uint32_t count, a, b;
        TickType_t end_a, end_b;
        taskENTER_CRITICAL();
        count = app_counter; a = app_done[0]; b = app_done[1];
        end_a = finished_at[0]; end_b = finished_at[1];
        taskEXIT_CRITICAL();
        if (a == 1U && b == 1U) {
            const TickType_t elapsed_a = end_a - started_at;
            const TickType_t elapsed_b = end_b - started_at;
            app_elapsed_ticks = elapsed_a > elapsed_b ? elapsed_a : elapsed_b;
            app_activity_pass = count == 2U * INCREMENTS_PER_TASK ? 1U : 0U;
            printf("[DELAY] inside=%u counter=%lu done=%lu,%lu elapsed_ticks=%lu %s\r\n",
                   (unsigned)DELAY_INSIDE_MUTEX, (unsigned long)count,
                   (unsigned long)a, (unsigned long)b,
                   (unsigned long)app_elapsed_ticks, app_activity_pass ? "PASS" : "FAIL");
            for (;;) { vTaskDelay(1000U); }
        }
        vTaskDelay(10U);
    }
}

void App_CreateTasks(void)
{
    Check(created == 0U); Check((uint32_t)configTICK_RATE_HZ == 1000U); created = 1U;
    W08_ConsoleInit();
    app_mutex = xSemaphoreCreateMutex(); Check(app_mutex != NULL);
    started_at = xTaskGetTickCount();
    Check(xTaskCreate(Worker, "worker_a", 256U, (void *)&slots[0], 1U, NULL) == pdPASS);
    Check(xTaskCreate(Worker, "worker_b", 256U, (void *)&slots[1], 1U, NULL) == pdPASS);
    Check(xTaskCreate(Reporter, "reporter", 1024U, NULL, 2U, NULL) == pdPASS);
}
