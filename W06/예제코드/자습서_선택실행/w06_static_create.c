#include "FreeRTOS.h"
#include "task.h"
#include "main.h"

/* native API: the application provides the TCB and the stack */
#define WORKER_STACK_WORDS 256U
static StackType_t worker_stack[WORKER_STACK_WORDS];   /* 1024 bytes */
static StaticTask_t worker_tcb;
static TaskHandle_t worker;

static void Worker(void *arg)
{
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void CreateStaticWorker(void)
{
    worker = xTaskCreateStatic(Worker, "worker", WORKER_STACK_WORDS,
                               NULL, 2, worker_stack, &worker_tcb);
    if (worker == NULL) Error_Handler();
}

