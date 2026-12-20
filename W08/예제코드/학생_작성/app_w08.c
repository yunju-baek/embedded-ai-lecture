#include "app_w08.h"
#include "w08_console.h"
#include "main.h"
#include <stddef.h>
#include <stdio.h>

#define INCREMENTS_PER_TASK 100U
volatile uint32_t app_counter, app_done[2], app_steps[2];
volatile uint32_t app_take_errors[2], app_give_errors[2];
volatile uint32_t app_activity_pass, app_print_count, app_log_failures;
SemaphoreHandle_t app_mutex;
static const uint32_t slots[2] = {0U, 1U};
static uint32_t created;

static void Check(int ok)
{
    if (!ok) { Error_Handler(); for (;;) {} }
}

static void Worker(void *argument)
{
    const uint32_t slot = *(const uint32_t *)argument;
    for (uint32_t i = 0U; i < INCREMENTS_PER_TASK; ++i) {
        /* TODO 1: 같은 Mutex를 무기한 기다려 획득하는 호출로 교체. */
        BaseType_t taken = pdFALSE;
        if (taken != pdTRUE) {
            ++app_take_errors[slot];
            break;
        }
        ++app_counter;
        /* TODO 2: 현재 태스크가 소유한 Mutex를 반환하는 호출로 교체. */
        BaseType_t given = pdFALSE;
        if (given != pdTRUE) {
            ++app_give_errors[slot];
            break;
        }
        ++app_steps[slot];
        vTaskDelay(1U);
    }
    /* 0: 진행 중, 1: 100회 완료, 2: 작성 오류로 이 Worker 정지. */
    app_done[slot] = app_steps[slot] == INCREMENTS_PER_TASK ? 1U : 2U;
    for (;;) { vTaskDelay(1000U); }
}

static void Reporter(void *argument)
{
    (void)argument;
    for (;;) {
        uint32_t count, done_a, done_b, steps_a, steps_b, take_errors, give_errors;
        /* 값 복사만 짧게 보호하고 printf는 보호 구간 밖에서 수행. */
        taskENTER_CRITICAL();
        count = app_counter;
        done_a = app_done[0]; done_b = app_done[1];
        steps_a = app_steps[0]; steps_b = app_steps[1];
        take_errors = app_take_errors[0] + app_take_errors[1];
        give_errors = app_give_errors[0] + app_give_errors[1];
        taskEXIT_CRITICAL();
        const uint32_t passed = count == 2U * INCREMENTS_PER_TASK
            && done_a == 1U && done_b == 1U
            && steps_a == INCREMENTS_PER_TASK && steps_b == INCREMENTS_PER_TASK
            && take_errors == 0U && give_errors == 0U;
        if (passed) { app_activity_pass = 1U; }
        int n = printf("[MUTEX] counter=%lu done=%lu,%lu "
                       "take_errors=%lu give_errors=%lu %s\r\n",
                       (unsigned long)count,
                       (unsigned long)done_a, (unsigned long)done_b,
                       (unsigned long)take_errors, (unsigned long)give_errors,
                       passed ? "PASS" : "WAIT");
        if (n >= 0) { ++app_print_count; } else { ++app_log_failures; }
        vTaskDelay(250U);
    }
}

void App_CreateTasks(void)
{
    Check(created == 0U);
    Check((uint32_t)configTICK_RATE_HZ == 1000U);
    created = 1U;
    W08_ConsoleInit();
    app_mutex = xSemaphoreCreateMutex();
    Check(app_mutex != NULL);
    Check(xTaskCreate(Worker, "worker_a", 256U, (void *)&slots[0],
                      tskIDLE_PRIORITY + 1U, NULL) == pdPASS);
    Check(xTaskCreate(Worker, "worker_b", 256U, (void *)&slots[1],
                      tskIDLE_PRIORITY + 1U, NULL) == pdPASS);
    /* 출력 전용 태스크: 1024 words = 4096 bytes on Cortex-M4F. */
    Check(xTaskCreate(Reporter, "reporter", 1024U, NULL,
                      tskIDLE_PRIORITY + 2U, NULL) == pdPASS);
}
