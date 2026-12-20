#include "rtos_hooks.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

volatile uint32_t g_lab_error;
volatile uint32_t g_lab_assert_line;
const char * volatile g_lab_assert_file;

void Lab_Assert(const char *file, unsigned line)
{
    __disable_irq();
    g_lab_assert_file = file;
    g_lab_assert_line = line;
    g_lab_error = 2U;
    for (;;) {
        __NOP();
    }
}

void RTOS_SysTickHandler(void)
{
    extern void xPortSysTickHandler(void);

    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED) {
        xPortSysTickHandler();
    }
}

void vApplicationMallocFailedHook(void)
{
    Lab_Assert(__FILE__, __LINE__);
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    Lab_Assert(__FILE__, __LINE__);
}
