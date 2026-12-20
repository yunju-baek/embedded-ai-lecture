#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* W13 사례 2: 충격 → 사건 분류·경보
 * 14 충격 센서: PF15 GPIO_EXTI15 (Rising/Falling, Pull-up)
 * 38 MPU6050: PB8 I2C1_SCL · PB9 I2C1_SDA / 40 서보: PD14 TIM4_CH3 PWM
 * 02 RGB LED: PF13 R · PF12 G · PF14 B / 09 능동 부저: PE11
 * USE_EVENT 0: PF15·B1 EXTI는 app_shock.c의 HAL_GPIO_EXTI_Callback이 처리 */

/* 사례 전용 설정: Core/Inc에 sensor_config.h 1개만 둔다. */
#define SENSOR_MODULE_ID 14U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 10U

#define USE_ADC      0
#define USE_PWM      1
#define USE_US       0
#define USE_CAPTURE  0
#define USE_ONEWIRE  0
#define USE_I2C      1
#define USE_EVENT    0
#define USE_OD       0

/* MPU6050 출력 100 Hz = 1 kHz / (1 + 9), ImuTask 10 ms 주기와 같음 */
#define MPU_RATE_DIV 0x09

#if USE_CAPTURE && USE_EVENT
#error "Capture and EXTI need separate notification owners."
#endif
#if USE_ONEWIRE && (!USE_US || !USE_OD)
#error "1-Wire requires TIM5 and open-drain DATA."
#endif
#endif
