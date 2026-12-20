/* 충격 → 사건 분류·경보: 상수·관찰 변수·진입 함수 */
#ifndef APP_SHOCK_H
#define APP_SHOCK_H
#include "FreeRTOS.h"
#include "task.h"

/* task 우선순위(숫자 클수록 우선): 사건 4 · 취득 3 · 출력 2 · 추론 1 */
#define CAPTURE_PRIO      4      /* 사건: 충격 통지 → 구간 복사 */
#define BUTTON_PRIO       4      /* 사건: B1 → 해제 명령 */
#define IMU_PRIO          3      /* 취득: 10 ms 측정·원형 buffer */
#define LOCK_PRIO         2      /* 출력: 잠금 상태·서보·부저·LED 소유 */
#define INFER_PRIO        1      /* 추론: 가장 낮은 우선순위 */

/* task stack(words): 합 2,560 words = 10,240 B */
#define CAPTURE_STACK     512
#define BUTTON_STACK      256
#define IMU_STACK         512
#define LOCK_STACK        256
#define INFER_STACK       1024

/* 측정·사건 구간·queue */
#define IMU_PERIOD_MS     10     /* 100 Hz(공통 MpuInit 출력과 같음) */
#define RING_LEN          128    /* 원형 buffer = 복사 100 + 여유 28 sample */
#define CAPTURE_WAIT_MS   700    /* 사건 뒤 70 sample × 10 ms */
#define EVENT_QUEUE_LEN   2      /* item 100 × 3 × 2 B = 600 B */
#define LOCK_QUEUE_LEN    4      /* item {출처, class, score} */
#define IMU_FAULT_COUNT   10     /* I2C 오류 10회 연속 → app_imu_fault 1 */
#define IMU_RETRY_MS      1000   /* 고장 중 MpuInit 재시도 간격 */
#define BUTTON_IGNORE_MS  200

/* 판정·출력 정책 */
#define SCORE_MIN_Q       154    /* score 0.6 × 256 → q + 128 ≥ 154면 확정 */
#define LIFT_COUNT        2      /* 들어 올림 2회 */
#define LIFT_WINDOW_MS    10000  /* … 10 s 안 → 경보 */
#define RULE_SHOCKS       3      /* IMU·model 실패 시 충격 3회 */
#define RULE_WINDOW_MS    5000   /* … 5 s 안 → 경보 */
#define ALARM_BUZZ_MS     5000   /* 경보 부저 5 s */
#define KNOCK_BEEP_MS     100    /* 노크: 짧은 비프 2회(100 ms 켬·100 ms 끔) */
#define UNSURE_LED_MS     1000   /* 미확정: 황색 1 s */
#define LOCK_TICK_MS      20     /* LockTask 시간 확인 간격 */

/* 서보 걸쇠(MG90S): 주기 20 ms, 잠금 1,000 µs · 열림 2,000 µs */
#define SERVO_PERIOD_US   20000
#define SERVO_LOCK_US     1000
#define SERVO_OPEN_US     2000

/* class 번호(model 출력 순서) */
enum { CLS_KNOCK = 0, CLS_LIFT = 1, CLS_STRIKE = 2, CLS_VIBE = 3 };

/* 학습 data 수집(collect 모드): 1이면 raw sample·window 표시·feature를 USART3로 송신
 * 줄 형식 수집_자료_형식.md, PC 수집기 collector/W13_collector.html, 송신 helper collect_uart.c */
#ifndef APP_COLLECT
#define APP_COLLECT  0
#endif

/* debugger Expressions 확인용 변수. 정의 위치는 app_shock.c */
extern volatile int32_t app_status;        /* 1 model · −1 Model_Init 실패(횟수 규칙) */
extern volatile uint32_t app_selftest;     /* 시험 vector 8개 중 PC 판정과 같은 수 */
extern volatile uint32_t app_class;        /* 0 노크 · 1 들어 올림 · 2 강한 타격 · 3 단순 진동 */
extern volatile float app_score;           /* 판정 class 출력 비율 0–1 */
extern volatile float app_feature[13];     /* 최근 사건 feature */
extern volatile uint32_t app_infer_count;  /* 사건 추론 횟수 */
extern volatile uint32_t app_infer_ticks;  /* 사건 1개 처리 tick 수 */
extern volatile uint32_t app_merged_events, app_drop_events;  /* 합산 사건 · 폐기 사건 */
extern volatile uint32_t app_imu_err;      /* MpuRead 실패 누계 */
extern volatile uint32_t app_imu_fault;    /* 1 = I2C 오류 10회 연속 */
extern volatile uint32_t app_locked;       /* 1 잠금 · 0 열림 */
extern volatile uint32_t app_alarm;        /* 1 경보(B1로 해제) */
extern volatile uint32_t app_alarm_count;  /* 경보 시작 횟수 */
extern volatile uint32_t app_knock_count, app_vibe_count, app_unsure_count;
extern volatile uint32_t app_lock_drop;    /* lock_queue 포화 폐기 수 */

void App_CreateTasks(void);

#endif
