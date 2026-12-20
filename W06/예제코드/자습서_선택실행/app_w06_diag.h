#ifndef APP_W06_DIAG_H
#define APP_W06_DIAG_H
#include "FreeRTOS.h"
#include "task.h"
extern volatile uint32_t app_fast_count, app_slow_count;
extern volatile uint32_t app_fast_stack_free, app_slow_stack_free;
extern volatile uint32_t app_heap_free, app_heap_min;
extern TaskHandle_t app_fast_id, app_slow_id;
void App_CreateTasks(void);
#endif
