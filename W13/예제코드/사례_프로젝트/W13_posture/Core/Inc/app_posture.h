/* 거리·PIR·가속도 → 착석·자세 판정: 상수·관찰 변수·진입 함수 */
#ifndef APP_POSTURE_H
#define APP_POSTURE_H
#include "FreeRTOS.h"
#include "task.h"

/* task 우선순위(숫자 클수록 우선): 짧은 주기 취득 4 · 취득 3 · 결합·출력 2 · 추론 1
 * 사건 task가 없어 최상위 4는 주기가 가장 짧은 ImuTask(20 ms)에 배정 */
#define IMU_PRIO          4      /* 취득: 20 ms 가속도 → model B window */
#define DIST_PRIO         3      /* 취득: 100 ms 거리·PIR → model A window */
#define FUSION_PRIO       2      /* 결합: 상태 전환·posture_enable·RGB·부저 소유 */
#define SEAT_PRIO         1      /* 추론: model A(arena A) */
#define POSTURE_PRIO      1      /* 추론: model B(arena B) */

/* task stack(words): 합 3,328 words = 13,312 B → configTOTAL_HEAP_SIZE 24 KB */
#define DIST_STACK        512
#define IMU_STACK         512
#define SEAT_STACK        1024
#define POSTURE_STACK     1024
#define FUSION_STACK      256

/* 측정·window·queue */
#define DIST_PERIOD_MS    100    /* 거리·PIR 10 Hz */
#define SEAT_HOP          10     /* model A: 6 s window를 1 s(10 sample)마다 송신 */
#define IMU_PERIOD_MS     20     /* 가속도 50 Hz(sensor_config.h MPU_RATE_DIV 19) */
#define RESULT_QUEUE_LEN  4      /* item {model 번호, class, score, tick} */
#define IMU_FAULT_COUNT   10     /* I2C 오류 10회 연속 → app_imu_fault 1 */
#define IMU_RETRY_MS      1000   /* 고장 중 MpuInit 재시도 간격 */
#define PIR_WARMUP_MS     60000  /* PIR HW-416 시작 대기 60 s: 상태 전환 보류 */

/* 판정·출력 정책 */
#define VALID_MIN         0.5f   /* 거리 유효 비율 50% 미만 → 착석 미확정 */
#define CONFIRM_COUNT     2      /* 같은 결과 2회 연속 → 상태 전환 */
#define FORWARD_WARN_MS   30000  /* 앞으로 숙임 30 s 이상 → 비프 1회·황색 */
#define ABSENT_OFF_MS     60000  /* 부재 60 s → 착석 표시 녹색 소등 */
#define BEEP_MS           200    /* 경고 비프 길이 */
#define FUSION_TICK_MS    50     /* FusionTask 시간 확인 간격 */
#define BUTTON_IGNORE_MS  200

/* model A 실패 시 착석 규칙: 거리 평균 0.8 m 이하 = 착석, PIR HIGH 비율 0.5 이상 = 움직임 */
#define RULE_SEAT_M       0.8f
#define RULE_MOVE_PIR     0.5f
/* model B 실패 시 각도 규칙: 기울기 약 45° 초과가 3 s(150 sample) 유지 → 기울임 */
#define RULE_TILT_SAMPLES 150

/* class 번호(model 출력 순서) · 미확정 */
enum { SEAT_ABSENT = 0, SEAT_STILL = 1, SEAT_MOVING = 2 };
enum { POSE_UPRIGHT = 0, POSE_FORWARD = 1, POSE_SIDE = 2 };
#define CLS_UNKNOWN       3      /* 미확정: 유효 비율 부족·IMU 실패·판정 전 */

/* 학습 data 수집(collect 모드): 1이면 raw sample·window 표시·feature를 USART3로 송신
 * 줄 형식 수집_자료_형식.md, PC 수집기 collector/W13_collector.html, 송신 helper collect_uart.c */
#ifndef APP_COLLECT
#define APP_COLLECT  0
#endif

/* 착석 판정 → model B 실행 조건. 쓰기 FusionTask 1개 · 읽기 ImuTask, 32 bit 1개 → mutex 0개 */
extern volatile uint32_t posture_enable;

/* debugger Expressions 확인용 변수. 정의 위치는 app_posture.c */
extern volatile int32_t app_status_a;      /* 1 model A · −1 초기화 실패(PIR·거리 규칙) */
extern volatile int32_t app_status_b;      /* 1 model B · −1 초기화 실패(각도 규칙) */
extern volatile uint32_t app_selftest_a, app_selftest_b;  /* 시험 vector 8개 중 일치 수 */
extern volatile uint32_t app_class_a;      /* 최근 model A 결과 0 부재 · 1 정지 · 2 움직임 · 3 미확정 */
extern volatile uint32_t app_class_b;      /* 최근 model B 결과 0 바름 · 1 앞 숙임 · 2 옆 기울임 · 3 미확정 */
extern volatile float app_score_a, app_score_b;
extern volatile float app_valid_ratio;     /* 최근 model A window의 거리 유효 비율 */
extern volatile float app_feature_a[7], app_feature_b[6];
extern volatile uint32_t app_seat;         /* 확정 착석 상태(2회 연속) */
extern volatile uint32_t app_posture;      /* 확정 자세 상태(2회 연속) */
extern volatile uint32_t app_infer_a, app_infer_b;    /* 추론 횟수 */
extern volatile uint32_t app_ticks_a, app_ticks_b;    /* window 1개 처리 tick 수 */
extern volatile uint32_t app_dist_mm, app_pir;        /* 최근 거리(0 = 실패) · PIR */
extern volatile uint32_t app_imu_err, app_imu_fault;  /* MpuRead 실패 누계 · 연속 실패 고장 */
extern volatile uint32_t app_warn, app_warn_count;    /* 앞 숙임 경고 중 · 경고 횟수 */
extern volatile uint32_t app_result_drop;  /* result_queue 포화 폐기 수 */

void App_CreateTasks(void);

#endif
