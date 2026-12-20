#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 21 리니어 홀 센서 / KY-024 / AH49E + LM393
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * AO, 필요 시 2:1 분압 후: PA3 / Analog / ADC1_IN3 / No pull / initial 해당 없음
 * DO, 3.3 V 논리로 연결: PF15 / GPIO_Input / No pull / initial 해당 없음
 * Peripheral profile: ADC
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 21U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 100U

#define USE_ADC      1
#define USE_PWM      0
#define USE_US       0
#define USE_CAPTURE  0
#define USE_ONEWIRE  0
#define USE_I2C      0
#define USE_EVENT    0
#define USE_OD       0

#if USE_CAPTURE && USE_EVENT
#error "Capture and EXTI need separate notification owners."
#endif
#if USE_ONEWIRE && (!USE_US || !USE_OD)
#error "1-Wire requires TIM5 and open-drain DATA."
#endif
#endif
