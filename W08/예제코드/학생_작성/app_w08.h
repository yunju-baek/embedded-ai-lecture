#ifndef APP_W08_H
#define APP_W08_H
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
extern volatile uint32_t app_counter, app_done[2], app_steps[2];
extern volatile uint32_t app_take_errors[2], app_give_errors[2];
extern volatile uint32_t app_activity_pass, app_print_count, app_log_failures;
extern SemaphoreHandle_t app_mutex;
void App_CreateTasks(void);
#endif
