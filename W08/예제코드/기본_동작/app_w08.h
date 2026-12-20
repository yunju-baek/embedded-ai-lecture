#ifndef APP_W08_H
#define APP_W08_H
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
extern volatile uint32_t app_counter, app_done[2];
extern SemaphoreHandle_t app_mutex;
void App_CreateTasks(void);
#endif
