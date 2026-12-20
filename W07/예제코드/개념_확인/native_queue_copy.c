#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "main.h"
#include <stdint.h>
volatile uint32_t queue_source, queue_received;
void QueueCopyExample(void)
{
    QueueHandle_t q = xQueueCreate(2U, sizeof(uint32_t));
    if (q == NULL) { Error_Handler(); return; }
    uint32_t source = 10U, received = 0U;
    BaseType_t sent = xQueueSend(q, &source, 0U);
    source = 99U;
    BaseType_t got = xQueueReceive(q, &received, 0U);
    queue_source = source;
    queue_received = received;
    vQueueDelete(q);
    if (sent != pdPASS || got != pdPASS) Error_Handler();
}
