#ifndef APP_W06_H
#define APP_W06_H
#include "FreeRTOS.h"
#include "task.h"
extern volatile uint32_t app_fast_count, app_slow_count;
extern TaskHandle_t app_fast_id, app_slow_id;
void App_CreateTasks(void);
#endif
