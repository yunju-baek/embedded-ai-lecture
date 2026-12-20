/* 진동 → 모터 상태 분류: 상수·관찰 변수·진입 함수 */
#ifndef APP_VIBRATION_H
#define APP_VIBRATION_H
#include "FreeRTOS.h"
#include "task.h"

/* task 우선순위(숫자 클수록 우선): 사건 4 · 취득 3 · 출력 2 · 추론 1 */
#define BUTTON_PRIO       4      /* 사건: B1 → duty 단계 명령 */
#define IMU_PRIO          3      /* 취득: 5 ms 측정·원형 buffer */
#define CONTROL_PRIO      2      /* 출력: 경보 정책·모터·LED·부저 소유 */
#define INFER_PRIO        1      /* 추론: 가장 낮은 우선순위 */

/* task stack(words, 1 word = 4 B): 합 2,048 words = 8,192 B */
#define BUTTON_STACK      256
#define IMU_STACK         512
#define INFER_STACK       1024   /* 4 KB: TFLM 호출 깊이 대비 */
#define CONTROL_STACK     256

/* 측정·window·queue */
#define IMU_PERIOD_MS     5      /* 200 Hz */
#define WIN_HOP           64     /* 64 sample(320 ms)마다 window 복사 */
#define WINDOW_QUEUE_LEN  2      /* item 128 × 3 × 2 B = 768 B */
#define CONTROL_QUEUE_LEN 4      /* item {출처, 값, score, 규칙} 4 B */
#define IMU_FAULT_COUNT   10     /* I2C 오류 10회 연속 → app_imu_fault 1 */
#define IMU_RETRY_MS      1000   /* 고장 중 MpuInit 재시도 간격 */
#define WINDOW_WAIT_MS    1000   /* window 대기 1 s 초과 → 취득 정지 기록 */
#define BUTTON_IGNORE_MS  200    /* B1 재입력 무시 시간(ms) */

/* 판정·출력 정책 */
#define HISTORY_LEN       4      /* 최근 window 4개 */
#define ALARM_HITS        3      /* 같은 이상 class 3회 → 경보 */
#define CLEAR_RUN         3      /* 이상 외 판정 3회 연속 → 해제 */
#define FRICTION_STOP_MS  5000   /* 마찰 부하 경보 5 s 지속 → 모터 정지 */
#define CONTROL_TICK_MS   50     /* ControlTask 시간 확인 간격 */
#define BEEP_HALF_MS      250    /* 부저 단속 반주기 */

/* DC 모터: PWM 1 kHz(주기 1,000 µs), B1마다 단계 0 → 1 → 2 → 3 → 0 */
#define MOTOR_PERIOD_US   1000
#define MOTOR_STEPS       4
#define MOTOR_DUTY_US     {0, 500, 750, 1000}   /* 0 · 50 · 75 · 100% */

/* class 번호(model 출력 순서) */
enum { CLS_STOP = 0, CLS_NORMAL = 1, CLS_UNBALANCE = 2, CLS_FRICTION = 3 };

/* RMS 규칙(Model_Init 실패 시): 축별 진동 rms = 평균을 뺀 rms(std, g) */
#define RULE_STOP_G       0.02f  /* 3축 모두 미만 → 정지 */
#define RULE_NORMAL_G     0.10f  /* 3축 모두 이하 → 정상 회전, 초과 → 이상 */

/* 학습 data 수집(collect 모드): 1이면 raw sample·window 표시·feature를 USART3로 송신
 * 줄 형식 수집_자료_형식.md, PC 수집기 collector/W13_collector.html, 송신 helper collect_uart.c */
#ifndef APP_COLLECT
#define APP_COLLECT  0
#endif

/* debugger Expressions 확인용 변수. 정의 위치는 app_vibration.c */
extern volatile int32_t app_status;       /* 1 model · −1 Model_Init 실패(규칙) · −2 Model_Run 실패 */
extern volatile uint32_t app_selftest;    /* 시험 vector 8개 중 PC 판정과 같은 수 */
extern volatile uint32_t app_class;       /* 0 정지 · 1 정상 · 2 불균형 · 3 마찰 */
extern volatile float app_score;          /* 판정 class 출력 비율 0–1 */
extern volatile float app_feature[12];    /* 최근 window feature */
extern volatile uint32_t app_infer_count; /* 추론(판정) 횟수 */
extern volatile uint32_t app_infer_ticks; /* window 1개 처리 tick 수 */
extern volatile uint32_t app_imu_err;     /* MpuRead 실패 누계 */
extern volatile uint32_t app_imu_fault;   /* 1 = I2C 오류 10회 연속 */
extern volatile uint32_t app_imu_stall;   /* window 대기 1 s 초과 횟수 */
extern volatile uint32_t app_queue_full;  /* window_queue 포화 폐기 수 */
extern volatile uint32_t app_ctrl_drop;   /* control_queue 포화 폐기 수 */
extern volatile uint32_t app_period_miss; /* 5 ms 예정 시각 경과 수 */
extern volatile uint32_t app_motor_step;  /* duty 단계 0–3 */
extern volatile uint32_t app_motor_duty;  /* PWM high 시간(µs) */
extern volatile uint32_t app_alarm;       /* 0 해제 · 1 경보 */
extern volatile uint32_t app_alarm_class; /* 경보 원인 class */
extern volatile uint32_t app_motor_trip;  /* 마찰 부하 5 s 정지 횟수 */

void App_CreateTasks(void);   /* main.c에서 scheduler 시작 전 1회 */

#endif
