#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 17 매직컵 라이트 모듈 / KY-027
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * S: PF15 / GPIO_Input / Pull-up, 3.3 V 기준 / initial 해당 없음
 * L: PF13 / GPIO_Output / Output Push Pull / No pull / initial LOW
 * Peripheral profile: GPIO_IN
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 17U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 20U

#define USE_ADC      0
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
