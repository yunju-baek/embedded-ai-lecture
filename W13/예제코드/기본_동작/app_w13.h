/* W13 통합 참조 예제: 상수·관찰 변수·진입 함수 */
#ifndef APP_W13_H
#define APP_W13_H
#include "FreeRTOS.h"
#include "task.h"

/* task 우선순위(숫자 클수록 우선 실행) */
#define BUTTON_PRIO       4      /* 사건: B1 입력 */
#define SAMPLE_PRIO       3      /* 취득: 5 ms 주기 측정 */
#define OUTPUT_PRIO       2      /* 출력: 경보·LED */
#define INFER_PRIO        1      /* 추론: 가장 낮은 우선순위 */

/* task stack 크기(words, 1 word = 4 B) */
#define BUTTON_STACK      256
#define SAMPLE_STACK      512
#define INFER_STACK       1024   /* 4 KB: TFLM 호출 깊이 대비 */
#define OUTPUT_STACK      256

/* 측정 주기·window·queue·추론 반복 */
#define SAMPLE_PERIOD_MS  5      /* sample 간격(ms) */
#define WINDOW_LEN        128    /* window 1개 = 128 sample */
#define QUEUE_LEN         2      /* feature_queue item 수 */
#define BUTTON_IGNORE_MS  200    /* B1 재입력 무시 시간(ms) */
#define INFER_REPEAT      1      /* window당 추론 반복 수(측정용) */

/* sensor 환산: (raw - 2048) / 1024 → model 신호 단위 */
#define SENSOR_CENTER     2048   /* 12 bit 중앙값 */
#define SENSOR_SCALE      1024.0f

/* 두 임계값 경보(out[1] 기준, W12 두 임계값 경보와 같은 값) */
#define ALARM_ON_Q        64     /* 이상 비율 0.75 → 경보 */
#define ALARM_OFF_Q       (-64)  /* 이상 비율 0.25 → 해제 */

/* debugger Expressions 확인용 변수. 정의 위치는 app_w13.c */
extern volatile int32_t app_status;       /* 실행 상태(음수 = 오류) */
extern volatile uint32_t app_source;      /* 원천: 0 재생·1 sensor */
extern volatile uint32_t app_infer_count; /* 추론 횟수 */
extern volatile uint32_t app_correct;     /* 재생 label 일치 횟수 */
extern volatile uint32_t app_class;       /* class: 0 정상·1 이상 */
extern volatile int32_t app_out[2];       /* model 출력(INT8 값) */
extern volatile uint32_t app_alarm;       /* 경보: 0 해제·1 경보 */
extern volatile uint32_t app_alarm_changes; /* 경보 전환 횟수 */
extern volatile uint32_t app_queue_full;  /* queue 포화 폐기 수 */
extern volatile uint32_t app_sample_late_max; /* 최대 지연(tick) */
extern volatile uint32_t app_period_miss; /* 예정 시각 경과 수 */
extern volatile uint32_t app_infer_ticks; /* window당 추론 tick 수 */

void App_CreateTasks(void);   /* main.c에서 scheduler 시작 전 1회 */

#endif
