#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* W13 사례 1: 진동 → 모터 상태 분류
 * 38 MPU6050: PB8 I2C1_SCL · PB9 I2C1_SDA (AF4 Open Drain, 외부 4.7 kΩ pull-up)
 * 42 5 V DC 모터: PD14 TIM4_CH3 PWM(AIN1) · PF12 GPIO 출력(AIN2)
 * 02 RGB LED: PF13 R · PE9 G · PF14 B / 09 능동 부저: PE11
 * USE_EVENT 0: B1(PC13) EXTI는 app_vibration.c의 HAL_GPIO_EXTI_Callback이 처리 */

/* 사례 전용 설정: Core/Inc에 sensor_config.h 1개만 둔다. */
#define SENSOR_MODULE_ID 38U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 5U

#define USE_ADC      0
#define USE_PWM      1
#define USE_US       0
#define USE_CAPTURE  0
#define USE_ONEWIRE  0
#define USE_I2C      1
#define USE_EVENT    0
#define USE_OD       0

/* MPU6050 출력 200 Hz = 1 kHz / (1 + 4), ImuTask 5 ms 주기와 같음 */
#define MPU_RATE_DIV 0x04

#if USE_CAPTURE && USE_EVENT
#error "Capture and EXTI need separate notification owners."
#endif
#if USE_ONEWIRE && (!USE_US || !USE_OD)
#error "1-Wire requires TIM5 and open-drain DATA."
#endif
#endif
