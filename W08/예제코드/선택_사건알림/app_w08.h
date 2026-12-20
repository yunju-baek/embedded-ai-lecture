#ifndef APP_W08_H
#define APP_W08_H
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
extern volatile uint32_t app_binary_received, app_counting_received;
extern volatile uint32_t app_binary_rejected, app_counting_rejected;
extern volatile uint32_t app_event_done, app_event_pass;
void App_CreateTasks(void);
#endif
