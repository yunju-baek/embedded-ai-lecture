#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 36 초음파 거리 센서 / HC-SR04
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * Trigger: PF13 / GPIO_Output / Output Push Pull / No pull / initial LOW
 * Echo, 10 kΩ+10 kΩ 분압 후: PA0 / TIM2_CH1 Input Capture / AF1 / No pull / initial 해당 없음
 * Peripheral profile: ULTRASONIC
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 36U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 100U

#define USE_ADC      0
#define USE_PWM      0
#define USE_US       1
#define USE_CAPTURE  1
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
