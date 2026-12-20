/* W07 PC check: stream buffer (byte stream, partial send, trigger level),
 * message buffer (whole messages only) and a queue set. Native API. */
#include <stdio.h>
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "stream_buffer.h"
#include "message_buffer.h"

static void PrintBytes(const char *tag, const uint8_t *p, size_t n)
{
    printf("%s n=%lu \"", tag, (unsigned long)n);
    for (size_t i = 0; i < n; ++i) {
        if (p[i] == '\n') printf("\\n"); else putchar(p[i]);
    }
    printf("\"\n");
}

static void StreamDemo(void)
{
    StreamBufferHandle_t s = xStreamBufferCreate(16, 1);
    configASSERT(s != NULL);
    size_t a = xStreamBufferSend(s, "HELLO\n", 6, 0);
    size_t b = xStreamBufferSend(s, "OK\n", 3, 0);
    size_t c = xStreamBufferSend(s, "0123456789", 10, 0);
    printf("[1] stream(16): sent %lu + %lu + %lu of 6 + 3 + 10 bytes\n",
           (unsigned long)a, (unsigned long)b, (unsigned long)c);
    uint8_t chunk[4];
    size_t n;
    while ((n = xStreamBufferReceive(s, chunk, sizeof(chunk), 0)) > 0) {
        PrintBytes("    chunk", chunk, n);
    }
    vStreamBufferDelete(s);
}

static StreamBufferHandle_t trig;
static TickType_t t0;
static void Writer(void *argument)
{
    (void)argument;
    for (int i = 0; i < 4; ++i) {
        vTaskDelay(4);
        (void)xStreamBufferSend(trig, "abc", 3, 0);
        printf("    tick %2lu: writer added 3 bytes (stored %lu)\n",
               (unsigned long)(xTaskGetTickCount() - t0),
               (unsigned long)xStreamBufferBytesAvailable(trig));
    }
    vTaskDelete(NULL);
}

static void TriggerDemo(void)
{
    trig = xStreamBufferCreate(32, 8);          /* trigger level 8 bytes */
    configASSERT(trig != NULL);
    t0 = xTaskGetTickCount();
    xTaskCreate(Writer, "writer", configMINIMAL_STACK_SIZE, NULL, 22, NULL);
    uint8_t buf[32];
    size_t n = xStreamBufferReceive(trig, buf, sizeof(buf), 50);
    printf("[2] trigger 8: reader woke at tick %lu with n=%lu\n",
           (unsigned long)(xTaskGetTickCount() - t0), (unsigned long)n);
    vTaskDelay(10);
    vStreamBufferDelete(trig);
}

static void MessageDemo(void)
{
    MessageBufferHandle_t m = xMessageBufferCreate(48);
    configASSERT(m != NULL);
    uint8_t big[20];
    memset(big, 'x', sizeof(big));
    (void)xMessageBufferSend(m, "AAAAAA", 6, 0);
    (void)xMessageBufferSend(m, "BBBBBBBBBB", 10, 0);
    printf("[3] message(48): length field %lu bytes, free after 6 and 10: %lu\n",
           (unsigned long)sizeof(configMESSAGE_BUFFER_LENGTH_TYPE),
           (unsigned long)xMessageBufferSpacesAvailable(m));
    size_t full = xMessageBufferSend(m, big, sizeof(big), 0);
    printf("    20-byte send returned %lu\n", (unsigned long)full);
    uint8_t out[32];
    size_t n1 = xMessageBufferReceive(m, out, sizeof(out), 0);
    size_t n2 = xMessageBufferReceive(m, out, sizeof(out), 0);
    printf("    receive -> %lu, then %lu (one whole message each)\n",
           (unsigned long)n1, (unsigned long)n2);
    (void)xMessageBufferSend(m, big, sizeof(big), 0);
    uint8_t small[12];
    size_t s1 = xMessageBufferReceive(m, small, sizeof(small), 0);
    size_t next = xMessageBufferNextLengthBytes(m);
    size_t s2 = xMessageBufferReceive(m, out, sizeof(out), 0);
    printf("    20-byte message into 12-byte array -> %lu, next length %lu,"
           " into 32-byte array -> %lu\n",
           (unsigned long)s1, (unsigned long)next, (unsigned long)s2);
    vMessageBufferDelete(m);
}

static void QueueSetDemo(void)
{
    QueueHandle_t qa = xQueueCreate(3, sizeof(uint32_t));
    QueueHandle_t qb = xQueueCreate(2, sizeof(uint32_t));
    QueueSetHandle_t set = xQueueCreateSet(3 + 2);
    configASSERT(qa != NULL && qb != NULL && set != NULL);
    configASSERT(xQueueAddToSet(qa, set) == pdPASS);
    configASSERT(xQueueAddToSet(qb, set) == pdPASS);
    uint32_t v = 1;
    (void)xQueueSend(qb, &v, 0);
    v = 2; (void)xQueueSend(qa, &v, 0);
    v = 3; (void)xQueueSend(qb, &v, 0);
    printf("[4] queue set: posted qb=1, qa=2, qb=3\n    selected:");
    for (int i = 0; i < 3; ++i) {
        QueueSetMemberHandle_t ready = xQueueSelectFromSet(set, 0);
        uint32_t out = 0;
        (void)xQueueReceive((QueueHandle_t)ready, &out, 0);
        printf(" %s=%lu", ready == qa ? "qa" : "qb", (unsigned long)out);
    }
    printf("\n");
}

static void Runner(void *argument)
{
    (void)argument;
    StreamDemo();
    TriggerDemo();
    MessageDemo();
    QueueSetDemo();
    vTaskEndScheduler();
}

int main(void)
{
    xTaskCreate(Runner, "runner", configMINIMAL_STACK_SIZE, NULL, 23, NULL);
    vTaskStartScheduler();
    return 0;
}
