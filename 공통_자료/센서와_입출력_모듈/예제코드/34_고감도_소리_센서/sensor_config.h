#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 34 고감도 소리 센서 / KY-037
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * DO: PF15 / GPIO_EXTI15 / Rising/Falling / No pull; 모듈 DO pull-up은 3.3 V 기준 / initial 해당 없음
 * Peripheral profile: EVENT
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 34U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 0U

#define USE_ADC      0
#define USE_PWM      0
#define USE_US       0
#define USE_CAPTURE  0
#define USE_ONEWIRE  0
#define USE_I2C      0
#define USE_EVENT    1
#define USE_OD       0

#if USE_CAPTURE && USE_EVENT
#error "Capture and EXTI need separate notification owners."
#endif
#if USE_ONEWIRE && (!USE_US || !USE_OD)
#error "1-Wire requires TIM5 and open-drain DATA."
#endif
#endif
