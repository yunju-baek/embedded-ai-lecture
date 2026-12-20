#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <stdint.h>
_Noreturn void Error_Handler(void);

static SemaphoreHandle_t count_lock;
static uint32_t count;
static void InitCounter(void) {
  count_lock = xSemaphoreCreateMutex();
  if (count_lock == NULL) Error_Handler();
}

static int AddOne(void) {
  BaseType_t rc =
      xSemaphoreTake(count_lock, 20U);
  if (rc != pdTRUE) return 0;
  count++;
  rc = xSemaphoreGive(count_lock);
  if (rc != pdTRUE) Error_Handler();
  return 1;
}

typedef struct {
  uint32_t ok, failed;
} Stats;
static Stats stats[2];
static void Worker(void *arg) {
  Stats *s = (Stats *)arg;
  for (;;) {
    if (AddOne()) s->ok++;
    else s->failed++;
    vTaskDelay(1U);
  }
}

void StartCounterExample(void)
{
    InitCounter();
    if (xTaskCreate(Worker, "count_a", 256U, &stats[0], 1U, NULL)
        != pdPASS) Error_Handler();
    if (xTaskCreate(Worker, "count_b", 256U, &stats[1], 1U, NULL)
        != pdPASS) Error_Handler();
    vTaskStartScheduler();
    Error_Handler();
}
