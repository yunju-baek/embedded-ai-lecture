#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 39 ADXL345 가속도 센서 / ADXL345 / SZH-EK054
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * SCL: PB8 / I2C1_SCL / AF4 Open Drain / No pull; 외부 4.7 kΩ → 3.3 V / initial 해당 없음
 * SDA: PB9 / I2C1_SDA / AF4 Open Drain / No pull; 외부 4.7 kΩ → 3.3 V / initial 해당 없음
 * Peripheral profile: I2C
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 39U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 20U

#define USE_ADC      0
#define USE_PWM      0
#define USE_US       0
#define USE_CAPTURE  0
#define USE_ONEWIRE  0
#define USE_I2C      1
#define USE_EVENT    0
#define USE_OD       0

#if USE_CAPTURE && USE_EVENT
#error "Capture and EXTI need separate notification owners."
#endif
#if USE_ONEWIRE && (!USE_US || !USE_OD)
#error "1-Wire requires TIM5 and open-drain DATA."
#endif
#endif
