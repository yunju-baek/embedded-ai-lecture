#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdint.h>
typedef struct {
  uint32_t seq;
  uint32_t tick;
  int32_t value;
} Sample;
static QueueHandle_t sample_q;
static void InitQueue(void) {
  sample_q = xQueueCreate(4, sizeof(Sample));
  configASSERT(sample_q != NULL);
}

static uint32_t last_age_ticks;
static int32_t last_value;

static uint32_t drop_count;
static void Producer(void *arg) {
  (void)arg;
  uint32_t seq = 0;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    Sample s = {seq++, xTaskGetTickCount(), 10};
    if (xQueueSend(sample_q, &s, 0) != pdPASS)
      drop_count++;
    xTaskDelayUntil(&last, pdMS_TO_TICKS(10));
  }
}

static void Consumer(void *arg) {
  Sample s; (void)arg;
  for (;;) {
    BaseType_t rc = xQueueReceive(
        sample_q, &s, pdMS_TO_TICKS(100));
    if (rc == pdPASS) {
      last_age_ticks =
          xTaskGetTickCount() - s.tick;
      last_value = s.value;
    }
  }
}

void StartExample(void) {
  InitQueue();
  BaseType_t a = xTaskCreate(Producer, "prod",
      256, NULL, 2, NULL);
  BaseType_t b = xTaskCreate(Consumer, "cons",
      256, NULL, 1, NULL);
  configASSERT(a == pdPASS && b == pdPASS);
  vTaskStartScheduler();
  for (;;) { }
}
