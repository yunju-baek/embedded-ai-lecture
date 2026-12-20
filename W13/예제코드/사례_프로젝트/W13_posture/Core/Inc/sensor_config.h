#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

/* W13 사례 4: 거리·PIR·가속도 → 착석·자세 판정
 * 36 HC-SR04: Trig PF13 출력 · Echo PA0 TIM2_CH1 capture(DMA1 Stream5), 분압 뒤 연결
 * 37 PIR HW-416: PF15 입력(No pull), 시작 대기 60 s
 * 38 MPU6050: PB8 I2C1_SCL · PB9 I2C1_SDA (목걸이형: y 위쪽 · z 앞쪽 · x 옆쪽)
 * 02 RGB LED: PE9 R · PF12 G · PF14 B (PF13은 Trig) / 09 능동 부저: PE11
 * USE_EVENT 0: B1(PC13) EXTI는 app_posture.c의 HAL_GPIO_EXTI_Callback이 처리 */

/* 사례 전용 설정: Core/Inc에 sensor_config.h 1개만 둔다. */
#define SENSOR_MODULE_ID 36U
#define SENSOR_INITIAL_WAIT_MS 2000U
#define SENSOR_PERIOD_MS 100U

#define USE_ADC      0
#define USE_PWM      0
#define USE_US       1
#define USE_CAPTURE  1
#define USE_ONEWIRE  0
#define USE_I2C      1
#define USE_EVENT    0
#define USE_OD       0

/* MPU6050 출력 50 Hz = 1 kHz / (1 + 19), ImuTask 20 ms 주기와 같음 */
#define MPU_RATE_DIV 0x13

#if USE_CAPTURE && USE_EVENT
#error "Capture and EXTI need separate notification owners."
#endif
#if USE_ONEWIRE && (!USE_US || !USE_OD)
#error "1-Wire requires TIM5 and open-drain DATA."
#endif
#endif
