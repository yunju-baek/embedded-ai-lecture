#ifndef SENSOR_SUPPORT_H
#define SENSOR_SUPPORT_H
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include <stdint.h>
#include "sensor_config.h"
/* One SensorTask owns these helpers. CAPTURE and EVENT use notification index 0. */
extern volatile int32_t g_value[8];
extern volatile uint32_t g_count, g_error;
void App_CreateTasks(void);
void SupportInit(void);
void Out(unsigned channel, int high);
int In(void);
int DebouncedIn(void);
int32_t EncoderStep(void);
#if USE_ADC
int Adc(uint32_t channel);
/* Valid input: 1..4094. Invalid input returns INT32_MIN without counting an error. */
int32_t NtcCentiC(int raw);
#endif
#if USE_PWM
void Pwm(uint32_t period_us, uint32_t high_us);
#endif
#if USE_US
void DelayUs(uint32_t us);
#endif
#if USE_CAPTURE
extern uint32_t g_edges[128];
/* Normal window timeout returns a partial count (including 0).
 * This helper counts its own error once; protocol readers return 0 on failure
 * and leave output arguments unchanged. Their caller counts the error. */
int CaptureWindow(uint32_t ms);
#if USE_US
int UltrasonicRead(uint32_t *us);
#endif
#if USE_OD
int DhtRead(uint8_t data[5]);
#endif
#endif
#if USE_ONEWIRE
int Ds18Read(int16_t *raw);
#endif
#if USE_I2C
int MpuInit(void);
int MpuRead(volatile int32_t *out);
int AdxlInit(void);
int AdxlRead(volatile int32_t *out);
#endif
#endif
