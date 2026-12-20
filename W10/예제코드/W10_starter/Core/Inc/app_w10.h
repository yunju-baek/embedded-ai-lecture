#ifndef APP_W10_H
#define APP_W10_H
#include "FreeRTOS.h"
#include "task.h"

/* 분배 방향: module 라벨 값. 1 = NTC가 GND 쪽(가열 시 raw 감소), 0 = NTC가 3.3 V 쪽(가열 시 raw 증가) */
#define NTC_GND_SIDE  1

/* debugger Expressions 확인용 변수. 정의 위치는 각 폴더의 app_w10.c(폴더마다 일부만 정의) */
extern volatile uint32_t app_sample_count;   /* SampleTask 측정 횟수 */
extern volatile uint32_t app_ntc_raw;        /* 온도 module raw(0–4095) */
extern volatile uint32_t app_ntc_mv;         /* PA3 입력 전압(mV) */
extern volatile uint32_t app_ntc_ohm;        /* NTC 저항(Ω) */
extern volatile int32_t app_temp_c10;        /* 온도(0.1 °C 단위) */
extern volatile uint32_t app_queue_full;     /* queue 포화로 폐기한 item 수 */
extern volatile int32_t app_base_c10;        /* 실습 3: 기준 온도(0.1 °C 단위) */
extern volatile uint32_t app_alarm;          /* 실습 3: 경보 상태(1 = LD3 점등) */
extern volatile uint32_t app_x_raw;          /* 도전 과제: 조이스틱 X raw(0–4095) */
extern volatile uint32_t app_y_raw;          /* 도전 과제: 조이스틱 Y raw(0–4095) */

void App_CreateTasks(void);   /* main.c에서 scheduler 시작 전 1회 호출 */

#endif
