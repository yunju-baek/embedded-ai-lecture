#include "w08_console.h"
#include <stdio.h>

volatile uint32_t app_console_timeouts;

#ifdef W08_CONSOLE_HOST
/* The PC verification uses the host's real stdout. */
void W08_ConsoleInit(void) { (void)setvbuf(stdout, NULL, _IONBF, 0U); }
int W08_ConsoleWrite(const char *data, size_t length)
{
    return (int)fwrite(data, 1U, length, stdout);
}
#else
#include "main.h"
#include <errno.h>

/* NUCLEO-F439ZI (MB1137): USART3 TX=PD8, RX=PD9, AF7.
 * ST-LINK/V2-1 Virtual COM port, 115200 baud, 8-N-1, no flow control.
 * This helper owns USART3. It does not require the HAL UART module.
 */
void W08_ConsoleInit(void)
{
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_USART3_CLK_ENABLE();
    GPIO_InitTypeDef pins = {0};
    pins.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    pins.Mode = GPIO_MODE_AF_PP;
    pins.Pull = GPIO_NOPULL;
    pins.Speed = GPIO_SPEED_FREQ_HIGH;
    pins.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOD, &pins);

    USART3->CR1 = 0U;
    USART3->CR2 = 0U;
    USART3->CR3 = 0U;
    /* OVER8=0: BRR is the rounded APB1-clock/baud divider. */
    USART3->BRR = (HAL_RCC_GetPCLK1Freq() + 57600U) / 115200U;
    USART3->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
    (void)setvbuf(stdout, NULL, _IONBF, 0U);
}

int W08_ConsoleWrite(const char *data, size_t length)
{
    size_t written = 0U;
    for (; written < length; ++written) {
        uint32_t start = HAL_GetTick();
        uint32_t spins = 200000U;
        while ((USART3->SR & USART_SR_TXE) == 0U) {
            if ((HAL_GetTick() - start >= 20U) || (--spins == 0U)) {
                ++app_console_timeouts;
                errno = EIO;
                return written == 0U ? -1 : (int)written;
            }
        }
        USART3->DR = (uint8_t)data[written];
    }
    return (int)written;
}

/* STM32CubeIDE's generated weak _write is overridden by this definition.
 * An existing non-weak _write must be connected as described in the PDF.
 */
#if W08_DEFINE_WRITE
int _write(int file, char *data, int length)
{
    if ((file != 1 && file != 2) || length < 0) {
        errno = EINVAL;
        return -1;
    }
    return W08_ConsoleWrite(data, (size_t)length);
}
#endif

#endif
