#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 06 적외선 발광 모듈 / KY-005
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * 외부 구동 회로/모듈 PWM 입력: PD14 / TIM4_CH3 PWM / AF2 / No pull / initial Pulse=0, LOW
 * Peripheral profile: PWM
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 6U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 200U

#define USE_ADC      0
#define USE_PWM      1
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
