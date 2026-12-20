#ifndef APP_W07_H
#define APP_W07_H
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

typedef struct {
    uint32_t source;
    uint32_t sequence;
    uint32_t value;
} AppMessage;

extern volatile uint32_t app_tx_count[2], app_rx_count[2];
extern volatile uint32_t app_source_after[2];
extern volatile uint32_t app_rx_total, app_sequence_errors, app_value_errors;
extern volatile uint32_t app_probe_peek, app_probe_count;
extern volatile uint32_t app_probe_fifo[3], app_probe_pass;
extern volatile int32_t app_probe_full_rc, app_probe_empty_rc;
extern volatile uint32_t app_done, app_pass, app_timeouts, app_log_failures;
void App_CreateTasks(void);
#endif
