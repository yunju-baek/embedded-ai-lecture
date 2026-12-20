#include "app_w07.h"
#include "w07_console.h"
#include "main.h"
#include <stddef.h>
#include <stdio.h>

#define SEND_VALUE 42U
volatile uint32_t app_received, app_local_after;
volatile uint32_t app_tx_count, app_rx_count, app_drops;
volatile uint32_t app_print_count, app_log_failures;
volatile uint32_t app_activity_pass;
QueueHandle_t app_queue;
static uint32_t created;

static void Check(int ok)
{
    if (!ok) { Error_Handler(); for (;;) {} }
}

static void Producer(void *argument)
{
    (void)argument;
    /* Only Producer calls printf; Consumer never uses stdio. */
    for (;;) {
        uint32_t value = SEND_VALUE;
        /* TODO 1: value의 주소를 큐에 전달하는 송신 호출로 교체. 대기 시간 0. */
        BaseType_t sent = pdFAIL;
        if (sent == pdPASS) {
            ++app_tx_count;
        } else {
            ++app_drops;
        }
        /* TODO 2: 송신 뒤 생산자의 원본을 999로 변경. */
        value = 0U;
        app_local_after = value;
        vTaskDelay(500U);

        /* Print a status snapshot after giving Consumer time to receive. */
        const uint32_t passed = app_rx_count > 0U && app_received == SEND_VALUE
                                && app_local_after == 999U
                                && app_rx_count == app_tx_count && app_drops == 0U;
        if (passed) { app_activity_pass = 1U; }
        const char *state = passed ? "PASS" : "WAIT";
        int n = printf("[COPY] input=%lu src_after=%lu received=%lu "
                       "tx=%lu rx=%lu drops=%lu %s\r\n",
                       (unsigned long)SEND_VALUE,
                       (unsigned long)app_local_after,
                       (unsigned long)app_received,
                       (unsigned long)app_tx_count,
                       (unsigned long)app_rx_count,
                       (unsigned long)app_drops, state);
        if (n >= 0) { ++app_print_count; } else { ++app_log_failures; }
    }
}

static void Consumer(void *argument)
{
    (void)argument;
    for (;;) {
        uint32_t value;
        Check(xQueueReceive(app_queue, &value, portMAX_DELAY) == pdPASS);
        app_received = value;
        ++app_rx_count;
        HAL_GPIO_TogglePin(APP_LED_GPIO_Port, APP_LED_Pin);
    }
}

void App_CreateTasks(void)
{
    Check(created == 0U);
    Check((uint32_t)configTICK_RATE_HZ == 1000U);
    created = 1U;
    W07_ConsoleInit();
    app_queue = xQueueCreate(3U, sizeof(uint32_t));
    Check(app_queue != NULL);
    /* printf owner: 1024 words = 4096 bytes on Cortex-M4F. */
    Check(xTaskCreate(Producer, "producer", 1024U, NULL,
                      tskIDLE_PRIORITY + 1U, NULL) == pdPASS);
    Check(xTaskCreate(Consumer, "consumer", 256U, NULL,
                      tskIDLE_PRIORITY + 1U, NULL) == pdPASS);
}
