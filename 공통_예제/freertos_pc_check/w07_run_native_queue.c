/* W07 PC check: run the course file native_queue_tutorial.c and report its
 * private counters. The POSIX port needs pthread-sized stacks, so only the
 * stack argument of xTaskCreate is replaced; the course code is unchanged. */
#include <stdio.h>
#include <stdlib.h>
#include "FreeRTOS.h"
#include "task.h"
#define xTaskCreate(f, n, s, p, pr, h) \
    xTaskCreate((f), (n), configMINIMAL_STACK_SIZE, (p), (pr), (h))
#include "native_queue_tutorial.c"

static void Reporter(void *argument)
{
    (void)argument;
    for (int i = 0; i < 4; ++i) {
        vTaskDelay(pdMS_TO_TICKS(250));
        printf("tick=%4lu  waiting=%lu  drops=%lu  last_age=%lu  last_value=%ld\n",
               (unsigned long)xTaskGetTickCount(),
               (unsigned long)uxQueueMessagesWaiting(sample_q),
               (unsigned long)drop_count, (unsigned long)last_age_ticks,
               (long)last_value);
    }
    exit(0);   /* StartExample() never returns, so stop the process here */
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    xTaskCreate(Reporter, "report", configMINIMAL_STACK_SIZE, NULL, 3, NULL);
    StartExample();   /* creates the queue and both tasks, starts the kernel */
    return 0;
}
