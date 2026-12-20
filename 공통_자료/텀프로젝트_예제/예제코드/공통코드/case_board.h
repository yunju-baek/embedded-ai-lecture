#ifndef CASE_BOARD_H
#define CASE_BOARD_H
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "case_config.h"
#include <stdbool.h>
#include <stdint.h>
void CaseBoardStart(void);
void CaseLed(bool on);
bool CaseButtonPressed(void); /* debounced press edge, one caller at 20 ms */
#if EXAMPLE_CASE == 1
/* One persistent acquisition task owns DATA, TIM2 and notification index 0. */
bool CaseReadDht11(int32_t *temperature_centi_c, int32_t *humidity_centi_pct);
bool CaseWindowOpen(void); /* 3.3 V pull-up, reed to GND; open = HIGH */
#endif
#if EXAMPLE_CASE == 2
/* One persistent acquisition task owns TIM2 and notification index 0. */
bool CaseReadDistance(uint32_t *distance_mm);
void CaseServo(bool open); /* 1000 us open, 1500 us closed, 20 ms period */
#endif
#if EXAMPLE_CASE == 3
bool CaseMpuInit(void);
bool CaseMpuRead(int32_t accel_mg[3]);
#endif
#if EXAMPLE_CASE == 1 || EXAMPLE_CASE == 4
void CaseMotor(bool on);
#endif
#if EXAMPLE_CASE == 4
void CaseHallEnable(void);
/* Capture time and both ISR fields atomically to avoid a boundary-time race. */
void CaseHallSnapshot(uint32_t *count, uint32_t *last_ms, uint32_t *now_ms);
#endif
#endif
