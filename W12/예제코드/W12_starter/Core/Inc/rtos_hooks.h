#ifndef RTOS_HOOKS_H
#define RTOS_HOOKS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern volatile uint32_t g_lab_error;
extern volatile uint32_t g_lab_assert_line;
extern const char * volatile g_lab_assert_file;

void Lab_Assert(const char *file, unsigned line);
void RTOS_SysTickHandler(void);

#ifdef __cplusplus
}
#endif

#endif
