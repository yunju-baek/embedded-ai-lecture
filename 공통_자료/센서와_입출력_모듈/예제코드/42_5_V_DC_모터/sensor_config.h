#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 42 5 V DC 모터 / SZH-MT001 / 130형 DC 모터
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * DRV8833 AIN1: PD14 / TIM4_CH3 PWM / AF2 / No pull / initial Pulse=0, LOW
 * DRV8833 AIN2: PF12 / GPIO_Output / Output Push Pull / No pull / initial LOW
 * Peripheral profile: PWM
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 42U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 1000U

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
