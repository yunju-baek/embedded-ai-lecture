/* 가스·불꽃·온도 → 위험 단계 경보: 상수·관찰 변수·진입 함수 */
#ifndef APP_GAS_H
#define APP_GAS_H
#include "FreeRTOS.h"
#include "task.h"

/* task 우선순위(숫자 클수록 우선): 규칙·사건 4 · 취득 3 · 출력 2 · 추론 1 */
#define RULE_PRIO         4      /* 규칙 경로 최상위: DO 비교 1회 */
#define BUTTON_PRIO       4      /* 사건: B1 → 해제 확인 */
#define SAMPLE_PRIO       3      /* 취득: 100 ms 측정 */
#define ALARM_PRIO        2      /* 출력: max(규칙, model)·릴레이·부저·LED 소유 */
#define INFER_PRIO        1      /* 추론: 가장 낮은 우선순위 */

/* task stack(words): 합 2,304 words = 9,216 B */
#define SAMPLE_STACK      512
#define RULE_STACK        256
#define BUTTON_STACK      256
#define INFER_STACK       1024
#define ALARM_STACK       256

/* 측정·집계·queue */
#define SAMPLE_PERIOD_MS  100    /* ADC 3채널·DO 2개 10 Hz */
#define AGG_SAMPLES       10     /* 1 s 집계 = 10 sample 평균 */
#define AGG_QUEUE_LEN     4
#define ALARM_QUEUE_LEN   4
#define BUTTON_IGNORE_MS  200

/* 규칙 경로 */
#define RULE_TIMEOUT_MS   300    /* rule_queue 300 ms 무수신 → 측정 정지 */
#define RULE_DETECT_MS    3000   /* DO 감지 3 s 연속 → 경보 */
#define RULE_CLEAR_MS     10000  /* DO 정상 10 s 지속 → 규칙 단계 0 */

/* model 경로와 대체 조건 */
#define MODEL_SCORE_Q     205    /* score 0.8 × 256 → q + 128 ≥ 205 */
#define MODEL_HITS        3      /* 지속 이상 3회 연속 → 주의 */
#define AGG_MAX_AGE_MS    3000   /* 집계 나이 3 s 초과 → 규칙 전용 */
#define WARMUP_MS         120000 /* MQ-2 예열 120 s(설계 값) → 규칙 전용 */
#define FEATURE_Z_MAX     4.0f   /* 정규화 feature 절댓값 4 초과 → 규칙 전용(비율 feature 3개 제외) */
#define BASELINE_DIV      128.0f /* 기준선 = 1 s 집계의 이동 평균(1/128씩 반영) */
#define BASELINE_RESET_N  (WARMUP_MS / 1000U - 1U) /* 예열 끝 집계(0부터 센 순번 119) → 기준선 다시 설정 */

/* ADC 채널(W10 ReadChannel 방식): A0 PA3 · A1 PC0 · A2 PC3 */
#define CH_MQ2            ADC_CHANNEL_3
#define CH_FLAME          ADC_CHANNEL_10
#define CH_TEMP           ADC_CHANNEL_13
/* DO 감지 극성: LM393 기판 대부분 감지 = LOW. 기판에서 확인 뒤 변경 */
#define DO_ACTIVE         GPIO_PIN_RESET

/* 위험 단계·class 번호 */
enum { LEVEL_NORMAL = 0, LEVEL_CAUTION = 1, LEVEL_ALARM = 2 };
enum { CLS_NORMAL = 0, CLS_TRANSIENT = 1, CLS_SUSTAINED = 2 };

/* 학습 data 수집(collect 모드): 1이면 raw sample·window 표시·feature를 USART3로 송신
 * 줄 형식 수집_자료_형식.md, PC 수집기 collector/W13_collector.html, 송신 helper collect_uart.c */
#ifndef APP_COLLECT
#define APP_COLLECT  0
#endif

/* debugger Expressions 확인용 변수. 정의 위치는 app_gas.c */
extern volatile int32_t app_status;        /* 1 model · −1 Model_Init 실패(규칙 전용) */
extern volatile uint32_t app_selftest;     /* 시험 vector 8개 중 PC 판정과 같은 수 */
extern volatile uint32_t app_rule_level;   /* 규칙 단계 0–2 */
extern volatile uint32_t app_model_level;  /* model 단계 0–1 */
extern volatile uint32_t app_out_level;    /* 출력 단계 = max(규칙, model, 경보 유지) */
extern volatile uint32_t app_model_valid;  /* 0 = 대체 조건 충족 → 규칙 전용 */
extern volatile uint32_t app_class;        /* 0 정상 · 1 일시 교란 · 2 지속 이상 */
extern volatile float app_score;           /* 판정 class 출력 비율 0–1 */
extern volatile float app_feature[12];     /* 최근 window feature */
extern volatile float app_zmax;            /* 정규화 연속값 feature 9개의 절댓값 최대 */
extern volatile uint32_t app_infer_count, app_infer_ticks;
extern volatile int32_t app_raw[3];        /* 최근 ADC raw(MQ-2 · 불꽃 · 서미스터) */
extern volatile uint32_t app_do[2];        /* 최근 DO 감지(가스 · 불꽃) */
extern volatile uint32_t app_agg_age_ms;   /* 최근 집계 나이 */
extern volatile uint32_t app_rule_stall;   /* rule_queue 300 ms 무수신 횟수 */
extern volatile uint32_t app_adc_invalid;  /* raw 0·4095·변환 실패 sample 수 */
extern volatile uint32_t app_release_count, app_release_reject;  /* B1 해제 수락·거절 */
extern volatile uint32_t app_queue_drop;   /* agg·alarm queue 포화 폐기 수 */

void App_CreateTasks(void);

#endif
