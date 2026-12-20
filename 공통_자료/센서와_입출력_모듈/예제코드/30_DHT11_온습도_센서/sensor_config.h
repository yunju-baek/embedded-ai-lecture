#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* 30 DHT11 온습도 센서 / DHT11 / KY-015
 * CubeMX: keep the W05 clock, SysTick and TIM6 settings.
 * DATA 구동/해제: PF15 / GPIO_Output / Output Open Drain / No pull; 외부 4.7 kΩ → 3.3 V / initial HIGH, 선로 해제
 * 같은 DATA 선의 에지 입력: PA0 / TIM2_CH1 Input Capture / AF1 / No pull / initial 해당 없음
 * Peripheral profile: DHT
 * Detailed wiring and CubeMX values: sensor example connection guide.
 */

/* Selected module; keep one sensor_config.h in Core/Inc. */
#define SENSOR_MODULE_ID 30U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 2000U

#define USE_ADC      0
#define USE_PWM      0
#define USE_US       0
#define USE_CAPTURE  1
#define USE_ONEWIRE  0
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
