#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 29 DS18B20 온도 센서 / DS18B20 / KY-001
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * DQ: PF15 / GPIO_Output / Output Open Drain / No pull; 외부 4.7 kΩ → 3.3 V / initial HIGH, 선로 해제
 * Peripheral profile: ONEWIRE
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 29U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 1000U

#define USE_ADC      0
#define USE_PWM      0
#define USE_US       1
#define USE_CAPTURE  0
#define USE_ONEWIRE  1
#define USE_I2C      0
#define USE_EVENT    0
#define USE_OD       1

#if USE_CAPTURE && USE_EVENT
#error "Capture and EXTI need separate notification owners."
#endif
#if USE_ONEWIRE && (!USE_US || !USE_OD)
#error "1-Wire requires TIM5 and open-drain DATA."
#endif
#endif
