#include "app_w08.h"
#include "w08_console.h"
#include "main.h"
#include <stddef.h>
#include <stdio.h>

#define EVENT_COUNT 3U
#define COUNT_MAX 3U
volatile uint32_t app_binary_received, app_counting_received;
volatile uint32_t app_binary_rejected, app_counting_rejected;
volatile uint32_t app_event_done, app_event_pass;
static SemaphoreHandle_t binary_event, counting_event;
static uint32_t created;
static void Check(int ok) { if (!ok) { Error_Handler(); for (;;) {} } }

static void Producer(void *argument)
{
    (void)argument;
    for (uint32_t i = 0U; i < EVENT_COUNT; ++i) {
        if (xSemaphoreGive(binary_event) != pdTRUE) { ++app_binary_rejected; }
        if (xSemaphoreGive(counting_event) != pdTRUE) { ++app_counting_rejected; }
    }
    /* 높은 우선순위에서 모든 Give를 끝낸 뒤 수신 태스크에 실행 기회 제공. */
    for (;;) { vTaskDelay(1000U); }
}

static void Receiver(void *argument)
{
    (void)argument;
    while (xSemaphoreTake(binary_event, 0U) == pdTRUE) { ++app_binary_received; }
    while (xSemaphoreTake(counting_event, 0U) == pdTRUE) { ++app_counting_received; }
    const uint32_t counted = EVENT_COUNT < COUNT_MAX ? EVENT_COUNT : COUNT_MAX;
    app_event_pass = app_binary_received == 1U && app_counting_received == counted
        && app_binary_rejected == EVENT_COUNT - 1U
        && app_counting_rejected == EVENT_COUNT - counted;
    printf("[EVENT] sent=%lu max=%lu binary=%lu counting=%lu reject=%lu,%lu %s\r\n",
           (unsigned long)EVENT_COUNT, (unsigned long)COUNT_MAX,
           (unsigned long)app_binary_received, (unsigned long)app_counting_received,
           (unsigned long)app_binary_rejected, (unsigned long)app_counting_rejected,
           app_event_pass ? "PASS" : "FAIL");
    app_event_done = 1U;
    for (;;) { vTaskDelay(1000U); }
}

void App_CreateTasks(void)
{
    Check(created == 0U); Check((uint32_t)configTICK_RATE_HZ == 1000U); created = 1U;
    Check(EVENT_COUNT > 0U && COUNT_MAX > 0U);
    W08_ConsoleInit();
    binary_event = xSemaphoreCreateBinary();
    counting_event = xSemaphoreCreateCounting(COUNT_MAX, 0U);
    Check(binary_event != NULL && counting_event != NULL);
    Check(xTaskCreate(Producer, "producer", 256U, NULL, 2U, NULL) == pdPASS);
    Check(xTaskCreate(Receiver, "receiver", 1024U, NULL, 1U, NULL) == pdPASS);
}
