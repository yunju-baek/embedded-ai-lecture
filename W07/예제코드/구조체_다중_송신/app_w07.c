#include "app_w07.h"
#include "w07_console.h"
#include "main.h"
#include <stdio.h>
#include <stddef.h>

#define MESSAGES_PER_SOURCE 4U
#define SOURCE_COUNT 2U
#define EXPECTED_TOTAL (MESSAGES_PER_SOURCE * SOURCE_COUNT)

volatile uint32_t app_tx_count[2], app_rx_count[2];
volatile uint32_t app_source_after[2];
volatile uint32_t app_rx_total, app_sequence_errors, app_value_errors;
volatile uint32_t app_probe_peek, app_probe_count;
volatile uint32_t app_probe_fifo[3], app_probe_pass;
volatile int32_t app_probe_full_rc, app_probe_empty_rc;
volatile uint32_t app_done, app_pass, app_timeouts, app_log_failures;

static QueueHandle_t messages;
static uint32_t created;
static const uint32_t source_ids[2] = {1U, 2U};

static void Check(int ok)
{
    if (!ok) { Error_Handler(); for (;;) {} }
}

/* Non-blocking, pre-scheduler checks of one three-item integer queue. */
static void ProbeQueue(void)
{
    QueueHandle_t probe = xQueueCreate(3U, sizeof(uint32_t));
    Check(probe != NULL);
    uint32_t v = 10U;
    Check(xQueueSendToBack(probe, &v, 0U) == pdPASS);
    v = 20U;
    Check(xQueueSendToBack(probe, &v, 0U) == pdPASS);
    v = 5U;
    Check(xQueueSendToFront(probe, &v, 0U) == pdPASS);
    uint32_t peek = 0U;
    Check(xQueuePeek(probe, &peek, 0U) == pdPASS);
    app_probe_peek = peek;
    app_probe_count = (uint32_t)uxQueueMessagesWaiting(probe);
    v = 99U;
    app_probe_full_rc = (int32_t)xQueueSendToBack(probe, &v, 0U);
    for (uint32_t i = 0U; i < 3U; ++i) {
        Check(xQueueReceive(probe, &v, 0U) == pdPASS);
        app_probe_fifo[i] = v;
    }
    app_probe_empty_rc = (int32_t)xQueueReceive(probe, &v, 0U);
    app_probe_pass = app_probe_peek == 5U && app_probe_count == 3U
        && app_probe_full_rc == (int32_t)errQUEUE_FULL
        && app_probe_empty_rc == (int32_t)errQUEUE_EMPTY
        && app_probe_fifo[0] == 5U && app_probe_fifo[1] == 10U
        && app_probe_fifo[2] == 20U;
    vQueueDelete(probe);
}

static void Producer(void *argument)
{
    const uint32_t source = *(const uint32_t *)argument;
    const uint32_t index = source - 1U;
    for (uint32_t seq = 1U; seq <= MESSAGES_PER_SOURCE; ++seq) {
        AppMessage message = {source, seq, source * 100U + seq};
        Check(xQueueSendToBack(messages, &message, portMAX_DELAY) == pdPASS);
        ++app_tx_count[index];
        message.value = 999U;
        app_source_after[index] = message.value;
    }
    /* Each sender contributes four messages, then stops participating. */
    vTaskSuspend(NULL);
    for (;;) { }
}

static int AllPassed(void)
{
    return app_probe_pass == 1U && app_rx_total == EXPECTED_TOTAL
        && app_tx_count[0] == 4U && app_tx_count[1] == 4U
        && app_rx_count[0] == 4U && app_rx_count[1] == 4U
        && app_sequence_errors == 0U && app_value_errors == 0U
        && app_source_after[0] == 999U && app_source_after[1] == 999U;
}

static void PrintSummary(void)
{
    int n = printf("[RESULT] %s rx=%lu/8 A=%lu B=%lu "
                   "seq_errors=%lu value_errors=%lu src_after=%lu,%lu\r\n",
                   app_pass ? "PASS" : "FAIL",
                   (unsigned long)app_rx_total,
                   (unsigned long)app_rx_count[0],
                   (unsigned long)app_rx_count[1],
                   (unsigned long)app_sequence_errors,
                   (unsigned long)app_value_errors,
                   (unsigned long)app_source_after[0],
                   (unsigned long)app_source_after[1]);
    if (n < 0) { ++app_log_failures; }
}

static void Consumer(void *argument)
{
    (void)argument;
    /* Consumer is the only printf owner after the scheduler starts. */
    int n = printf("[W07] two sources / three queue slots / four messages per source\r\n");
    if (n < 0) { ++app_log_failures; }
    n = printf("[PROBE] peek=%lu kept=%lu full_rc=%ld empty_rc=%ld "
           "fifo=%lu,%lu,%lu %s\r\n",
           (unsigned long)app_probe_peek, (unsigned long)app_probe_count,
           (long)app_probe_full_rc, (long)app_probe_empty_rc,
           (unsigned long)app_probe_fifo[0], (unsigned long)app_probe_fifo[1],
           (unsigned long)app_probe_fifo[2], app_probe_pass ? "PASS" : "FAIL");
    if (n < 0) { ++app_log_failures; }

    while (app_rx_total < EXPECTED_TOTAL) {
        AppMessage message;
        if (xQueueReceive(messages, &message, pdMS_TO_TICKS(1000U)) != pdPASS) {
            ++app_timeouts;
            app_done = 1U;
            app_pass = 0U;
            break;
        }
        ++app_rx_total;
        uint32_t good_source = message.source >= 1U && message.source <= SOURCE_COUNT;
        if (good_source) {
            uint32_t index = message.source - 1U;
            ++app_rx_count[index];
            if (message.sequence != app_rx_count[index]) { ++app_sequence_errors; }
        } else {
            ++app_sequence_errors;
        }
        if (!good_source || message.value != message.source * 100U + message.sequence) {
            ++app_value_errors;
        }
        int n = printf("[RX %lu] source=%lu seq=%lu value=%lu\r\n",
                       (unsigned long)app_rx_total, (unsigned long)message.source,
                       (unsigned long)message.sequence, (unsigned long)message.value);
        if (n < 0) { ++app_log_failures; }
        HAL_GPIO_TogglePin(APP_LED_GPIO_Port, APP_LED_Pin);
    }
    if (app_done == 0U) {
        app_pass = (uint32_t)AllPassed();
        app_done = 1U;
    }
    for (;;) {
        PrintSummary();
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

void App_CreateTasks(void)
{
    Check(created == 0U);
    Check((uint32_t)configTICK_RATE_HZ == 1000U);
    created = 1U;
    W07_ConsoleInit();
    ProbeQueue();
    messages = xQueueCreate(3U, sizeof(AppMessage));
    Check(messages != NULL);
    Check(xTaskCreate(Producer, "sourceA", 256U, (void *)&source_ids[0], 2U, NULL) == pdPASS);
    Check(xTaskCreate(Producer, "sourceB", 256U, (void *)&source_ids[1], 2U, NULL) == pdPASS);
    Check(xTaskCreate(Consumer, "receiver", 1024U, NULL, 1U, NULL) == pdPASS);
}
