#ifndef APP_W08_H
#define APP_W08_H
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
extern volatile uint32_t app_counter, app_done[2], app_activity_pass;
extern volatile TickType_t app_elapsed_ticks;
extern SemaphoreHandle_t app_mutex;
void App_CreateTasks(void);
#endif
