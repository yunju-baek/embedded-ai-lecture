#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* W13 사례 3: 가스·불꽃·온도 → 위험 단계 경보
 * 35 MQ-2: AO PA3 ADC1_IN3 · DO PF15 입력 / 26 불꽃: AO PC0 ADC1_IN10 · DO PE13 입력
 * 28 서미스터: PC3 ADC1_IN13 / 43 릴레이: PE9 출력
 * 02 RGB LED: PF13 R · PF12 G · PF14 B / 09 능동 부저: PE11
 * USE_EVENT 0: B1(PC13) EXTI는 app_gas.c의 HAL_GPIO_EXTI_Callback이 처리 */

/* 사례 전용 설정: Core/Inc에 sensor_config.h 1개만 둔다. */
#define SENSOR_MODULE_ID 35U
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
