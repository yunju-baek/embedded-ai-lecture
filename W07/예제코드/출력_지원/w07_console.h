#ifndef W07_CONSOLE_H
#define W07_CONSOLE_H

#include <stddef.h>
#include <stdint.h>

/* Set to 0 only when syscalls.c already supplies a strong _write.
 * In that case its body must call W07_ConsoleWrite(buffer, length).
 */
#ifndef W07_DEFINE_WRITE
#define W07_DEFINE_WRITE 1
#endif

extern volatile uint32_t app_console_timeouts;
void W07_ConsoleInit(void);
int W07_ConsoleWrite(const char *data, size_t length);

#endif
