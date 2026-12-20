#ifndef APP_CASE_H
#define APP_CASE_H
#include <stdint.h>
/* Debugger view; task code owns the complete record. Read after Suspend. */
typedef struct {
    uint32_t iterations, attempts, errors, valid, age_ms, last_good_ms;
    int32_t temperature_centi_c, humidity_centi_pct;
    uint32_t distance_mm;
    int32_t accel_mg[3];
    uint32_t mode, output_on, window_open, hall_edges, last_edge_ms;
} CaseView;
extern volatile CaseView g_case;
void App_CreateTasks(void);
#endif
