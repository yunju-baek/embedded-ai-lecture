/* W07 PC check: copy semantics, full queue, blocking send, rate mismatch,
 * and a length-1 mailbox with overwrite/peek. Native FreeRTOS API. */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

typedef struct {
    uint32_t seq;
    int32_t value;
} Item;

static QueueHandle_t slow_q;
static volatile uint32_t slow_consumed;

static void CopySemantics(void)
{
    QueueHandle_t q = xQueueCreate(2, sizeof(Item));
    Item src = {1U, 10}, dst = {0U, 0};
    configASSERT(q != NULL);
    (void)xQueueSend(q, &src, 0);
    src.value = 99;                       /* change the source after sending */
    (void)xQueueReceive(q, &dst, 0);
    printf("[1] copy: sent value 10, source now %ld, received %ld\n",
           (long)src.value, (long)dst.value);
    vQueueDelete(q);
}

static void FullQueue(void)
{
    QueueHandle_t q = xQueueCreate(4, sizeof(Item));
    configASSERT(q != NULL);
    printf("[2] full queue (length 4, timeout 0):");
    for (uint32_t i = 0; i < 6U; ++i) {
        Item it = {i, (int32_t)i};
        BaseType_t rc = xQueueSend(q, &it, 0);
        printf(" %s", rc == pdPASS ? "ok" : "FULL");
    }
    printf("  waiting=%lu spaces=%lu\n",
           (unsigned long)uxQueueMessagesWaiting(q),
           (unsigned long)uxQueueSpacesAvailable(q));
    vQueueDelete(q);
}

static QueueHandle_t block_q;
static void Drainer(void *argument)
{
    (void)argument;
    Item it;
    vTaskDelay(15);                       /* remove one item 15 ticks later */
    (void)xQueueReceive(block_q, &it, 0);
    vTaskDelete(NULL);
}

static void BlockingSend(void)
{
    block_q = xQueueCreate(1, sizeof(Item));
    Item a = {1U, 1}, b = {2U, 2};
    configASSERT(block_q != NULL);
    (void)xQueueSend(block_q, &a, 0);     /* queue is now full */
    xTaskCreate(Drainer, "drain", configMINIMAL_STACK_SIZE, NULL, 20, NULL);
    TickType_t t0 = xTaskGetTickCount();
    BaseType_t rc = xQueueSend(block_q, &b, 40);
    printf("[3] blocking send (timeout 40): %s after %lu ticks\n",
           rc == pdPASS ? "sent" : "timed out",
           (unsigned long)(xTaskGetTickCount() - t0));
    rc = xQueueSend(block_q, &a, 10);     /* nobody drains this time */
    printf("    second send (timeout 10): %s after %lu ticks\n",
           rc == pdPASS ? "sent" : "timed out",
           (unsigned long)(xTaskGetTickCount() - t0));
    vTaskDelay(2);
    vQueueDelete(block_q);
}

static void SlowConsumer(void *argument)
{
    (void)argument;
    Item it;
    for (;;) {
        if (xQueueReceive(slow_q, &it, portMAX_DELAY) == pdPASS) {
            TickType_t start = xTaskGetTickCount();
            while ((xTaskGetTickCount() - start) < 15U) {
                /* 15 ticks of processing per item */
            }
            ++slow_consumed;
        }
    }
}

static void RateMismatch(void)
{
    slow_q = xQueueCreate(4, sizeof(Item));
    configASSERT(slow_q != NULL);
    TaskHandle_t c;
    xTaskCreate(SlowConsumer, "slow", configMINIMAL_STACK_SIZE, NULL, 22, &c);
    TickType_t last = xTaskGetTickCount();
    uint32_t drops = 0U, first_drop = 0U;
    printf("[4] producer 10 ticks, consumer 15 ticks, length 4\n    waiting:");
    for (uint32_t i = 0; i < 30U; ++i) {
        Item it = {i, (int32_t)i};
        if (xQueueSend(slow_q, &it, 0) != pdPASS) {
            if (drops++ == 0U) first_drop = i;
        }
        if ((i % 3U) == 2U) {
            printf(" %lu", (unsigned long)uxQueueMessagesWaiting(slow_q));
        }
        (void)xTaskDelayUntil(&last, 10);
    }
    printf("\n    produced 30, consumed %lu, dropped %lu, first drop at item %lu\n",
           (unsigned long)slow_consumed, (unsigned long)drops,
           (unsigned long)first_drop);
    vTaskDelete(c);
    vQueueDelete(slow_q);
}

static void Mailbox(void)
{
    QueueHandle_t box = xQueueCreate(1, sizeof(int32_t));
    configASSERT(box != NULL);
    for (int32_t v = 1; v <= 3; ++v) {
        (void)xQueueOverwrite(box, &v);   /* always succeeds on length 1 */
    }
    int32_t seen = 0, again = 0;
    (void)xQueuePeek(box, &seen, 0);      /* read without removing */
    (void)xQueuePeek(box, &again, 0);
    printf("[5] mailbox: overwrite 1,2,3 -> peek %ld, peek again %ld, waiting=%lu\n",
           (long)seen, (long)again, (unsigned long)uxQueueMessagesWaiting(box));
    vQueueDelete(box);
}

static void Runner(void *argument)
{
    (void)argument;
    CopySemantics();
    FullQueue();
    BlockingSend();
    RateMismatch();
    Mailbox();
    vTaskEndScheduler();
}

int main(void)
{
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 23, NULL);
    vTaskStartScheduler();
    return 0;
}
