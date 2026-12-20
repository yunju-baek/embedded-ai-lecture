#ifndef APP_W07_H
#define APP_W07_H
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

extern volatile uint32_t app_received, app_local_after;
extern volatile uint32_t app_tx_count, app_rx_count, app_drops;
extern volatile uint32_t app_print_count, app_log_failures;
extern QueueHandle_t app_queue;
void App_CreateTasks(void);
extern volatile uint32_t app_activity_pass;

#endif
