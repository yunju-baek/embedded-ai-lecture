#include "app_case.h"
#include "case_board.h"
#include "case_logic.h"
volatile CaseView g_case;
static void RotorTask(void *argument)
{
    (void)argument;
    RotorState state = {0};
    CaseHallEnable();
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        uint32_t edges, last_edge, now;
        CaseHallSnapshot(&edges, &last_edge, &now);
        RotorMode previous = state.mode;
        RotorStep(&state, now, CaseButtonPressed(), edges, last_edge);
        if (previous != ROTOR_FAULT && state.mode == ROTOR_FAULT) ++g_case.errors;
        bool running = state.mode == ROTOR_RUNNING;
        CaseMotor(running);
        CaseLed(running);
        g_case.mode = state.mode; g_case.output_on = running;
        g_case.hall_edges = edges; g_case.last_edge_ms = last_edge;
        g_case.valid = running && edges != state.start_edges
                    && (uint32_t)(now - last_edge) < 700U;
        g_case.age_ms = edges != 0U ? now - last_edge : UINT32_MAX;
        ++g_case.iterations;
        (void)xTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}
void App_CreateTasks(void)
{
    configASSERT(configTICK_RATE_HZ == 1000U);
    CaseBoardStart();
    if (xTaskCreate(RotorTask, "rotor", 512, NULL, 3, NULL) != pdPASS) Error_Handler();
}
